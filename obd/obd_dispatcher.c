#include "obd_dispatcher.h"

#include <stdio.h>
#include <string.h>

#include "obd_dtc.h"
#include "obd_extended.h"
#include "obd_pids.h"

static const char HEX[] = "0123456789ABCDEF";

static ObdEcuConfig ecu_cfg = {
    .functional = 0x7DF,
    .physical = {0x7E0, 0x7E8, 0x7E1, 0x7E9, 0x7A3},
};

void obd_set_ecu_config(const ObdEcuConfig* cfg) {
    if(cfg) {
        ecu_cfg = *cfg;
    } else {
        ecu_cfg.functional = 0x7DF;
        ecu_cfg.physical[0] = 0x7E0;
        ecu_cfg.physical[1] = 0x7E8;
        ecu_cfg.physical[2] = 0x7E1;
        ecu_cfg.physical[3] = 0x7E9;
        ecu_cfg.physical[4] = 0x7A3;
    }
}

static size_t app(char* out, size_t len, size_t cap, const char* s) {
    size_t n = strlen(s);
    if(len + n >= cap) n = cap - 1 - len;
    memcpy(out + len, s, n);
    len += n;
    out[len] = 0;
    return n;
}

static size_t hex2(char* out, size_t len, size_t cap, uint8_t v) {
    if(len + 2 >= cap) {
        out[len] = 0;
        return 0;
    }
    out[len] = HEX[v >> 4];
    out[len + 1] = HEX[v & 15];
    len += 2;
    out[len] = 0;
    return 2;
}

static size_t hex3(char* out, size_t len, size_t cap, uint16_t v) {
    if(len + 3 >= cap) {
        out[len] = 0;
        return 0;
    }
    out[len] = HEX[(v >> 8) & 15];
    out[len + 1] = HEX[(v >> 4) & 15];
    out[len + 2] = HEX[v & 15];
    len += 3;
    out[len] = 0;
    return 3;
}

static size_t hexbytes(
    char* out, size_t len, size_t cap, const uint8_t* b, size_t n, bool spaces) {
    for(size_t i = 0; i < n; i++) {
        len += hex2(out, len, cap, b[i]);
        if(spaces && i + 1 < n) len += app(out, len, cap, " ");
    }
    return len;
}

bool obd_dispatch(const ObdRequest* req, const void* vstate, char* out, size_t cap) {
    if(cap == 0) return false;
    const Elm327Config* cfg = req->cfg;

    // 7A3 targets the simulated TCM. Its response is on 7AB.
    bool tcm = req->rx_id == 0x7A3 && !req->functional;
    if(tcm && cfg && cfg->rx_filter != 0x1FFFFFFFu && cfg->rx_filter != 0x7AB)
        return false;

    // ATCRA receive filter: drop requests whose id has bits outside the mask.
    if(!tcm && cfg && (req->rx_id & ~cfg->rx_filter) != 0) return false;

    // ECU addressing: only known functional or physical ids are answered.
    bool functional = req->functional || req->rx_id == ecu_cfg.functional;
    bool known = functional;
    for(int i = 0; i < 5; i++) {
        if(ecu_cfg.physical[i] && req->rx_id == ecu_cfg.physical[i]) known = true;
    }
    if(!known) return false;

    // Functional addressing only answers modes the adapter supports.
    if(functional && req->mode != 0x01) return false;

    size_t len = 0;
    out[0] = 0;

    // Ignition off / ECU unavailable.
    VehicleState* v = (VehicleState*)vstate;
    if(v && !v->ignition_on) {
        len += app(out, len, cap, "NO DATA");
        if(cfg && cfg->linefeed_crlf) len += app(out, len, cap, "\r\n");
        else len += app(out, len, cap, "\n");
        return true;
    }

    bool spaces = cfg && cfg->spaces;

    if(tcm) {
        if(!v || req->mode != 0x22 || req->rid != 0x10D2) return false;
        // Simulator stores C + 40. Tamagochi expects C + 50 for this DID.
        unsigned raw = (unsigned)v->cvt_temp_raw + 10;
        uint8_t payload[] = {0x62, 0x10, 0xD2, raw > 255 ? 255 : (uint8_t)raw};
        if(cfg && cfg->headers)
            len += app(out, len, cap, spaces ? "7AB 04 " : "7AB04");
        len = hexbytes(out, len, cap, payload, sizeof(payload), spaces);
    } else if(req->mode == 0x04) {
        if(v) obd_dtc_clear(v);
        len += app(out, len, cap, "44");
    } else if(req->mode == 0x03 || req->mode == 0x07 || req->mode == 0x0A) {
        uint8_t buf[20];
        size_t bn = v ? obd_dtc_build(v, req->mode, buf) : 0;
        len += hexbytes(out, len, cap, buf, bn, spaces);
    } else if(req->mode == 0x09) {
        if(req->pid == 0x02) {
            len += app(out, len, cap, "49 02 ");
            len += app(out, len, cap, obd_vin_get());
        } else if(req->pid == 0x00) {
            size_t rn;
            const ObdPidDef* regs = obd_pid_registry(&rn);
            uint8_t bmp[4];
            obd_pid_bitmap(bmp, regs, rn);
            len += app(out, len, cap, "49 00 ");
            len += hexbytes(out, len, cap, bmp, 4, spaces);
        } else {
            len += app(out, len, cap, "NO DATA");
        }
    } else if(req->mode == 0x01) {
        uint8_t data[8];
        uint8_t dlen = 0;
        bool ok = obd_pid_encode(req->pid, vstate, data, &dlen);

        if(cfg && cfg->headers) {
            len += hex3(out, len, cap, req->rx_id);
            len += app(out, len, cap, " ");
        }

        if(ok) {
            uint8_t resp[10];
            size_t rn = 0;
            resp[rn++] = 0x41;
            resp[rn++] = req->pid;
            for(uint8_t i = 0; i < dlen; i++) resp[rn++] = data[i];
            for(size_t i = 0; i < rn; i++) {
                len += hex2(out, len, cap, resp[i]);
                if(cfg && cfg->spaces && i + 1 < rn) len += app(out, len, cap, " ");
            }
        } else {
            len += app(out, len, cap, "NO DATA");
        }
    } else if(req->mode == 0x22) {
        uint8_t data[8];
        uint8_t dlen = 0;
        bool ok = obd_ext_read(req->rid, v, data, &dlen);
        if(!ok) ok = obd_ext_raw(req->rid, data, &dlen);

        if(cfg && cfg->headers) {
            len += hex3(out, len, cap, req->rx_id);
            len += app(out, len, cap, " ");
        }

        if(ok) {
            uint8_t resp[12];
            size_t rn = 0;
            resp[rn++] = 0x62;
            resp[rn++] = (uint8_t)(req->rid >> 8);
            resp[rn++] = (uint8_t)(req->rid & 0xFF);
            for(uint8_t i = 0; i < dlen && rn < sizeof(resp); i++) resp[rn++] = data[i];
            for(size_t i = 0; i < rn; i++) {
                len += hex2(out, len, cap, resp[i]);
                if(cfg && cfg->spaces && i + 1 < rn) len += app(out, len, cap, " ");
            }
        } else {
            len += app(out, len, cap, "NO DATA");
        }
    } else {
        len += app(out, len, cap, "NO DATA");
    }

    if(cfg && cfg->linefeed_crlf) {
        len += app(out, len, cap, "\r\n");
    } else {
        len += app(out, len, cap, "\n");
    }
    return true;
}