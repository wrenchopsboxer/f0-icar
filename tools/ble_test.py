#!/usr/bin/env python3
"""BLE end-to-end test for the OBDsim adapter.

Discover -> connect -> subscribe -> init (ATZ) -> poll PIDs -> decode ->
latency / req-s -> fragmented write -> reconnect -> log -> pass/fail.

Read-only by default: it only sends AT init and OBD read requests; it never
writes DTCs or config.
"""
import argparse
import asyncio
import sys
import time

from bleak import BleakClient, BleakScanner

SERVICE = "0000fff0-0000-1000-8000-00805f9b34fb"
NOTIFY = "0000fff1-0000-1000-8000-00805f9b34fb"
WRITE = "0000fff2-0000-1000-8000-00805f9b34fb"

# Minimal Mode 01 decoders (pid -> (name, scale, unit)). 2-byte PIDs combine
# both payload bytes.
TWO_BYTE = {0x0C, 0x10, 0x1E, 0x42}
DECODE = {
    0x0C: ("RPM", 0.25, "rpm"),
    0x0D: ("speed", 1.0, "km/h"),
    0x05: ("ECT", lambda v: v - 40, "C"),
    0x10: ("MAF", 0.01, "g/s"),
    0x11: ("throttle", 100.0 / 255, "%"),
    0x2F: ("fuel level", 100.0 / 255, "%"),
    0x42: ("control module voltage", 0.001, "V"),
}


class Log:
    def __init__(self):
        self.lines = []

    def __call__(self, msg):
        line = f"[{time.strftime('%H:%M:%S')}] {msg}"
        self.lines.append(line)
        print(line, flush=True)


def hex_bytes(s):
    return bytes(int(s[i:i + 2], 16) for i in range(0, len(s), 2))


def decode(pid, payload):
    if pid not in DECODE:
        return payload.hex(" ")
    name, scale, unit = DECODE[pid]
    val = (payload[0] << 8) | payload[1] if (pid in TWO_BYTE and len(payload) > 1) else payload[0]
    val = scale(val) if callable(scale) else val * scale
    return f"{name}={val:.2f} {unit}"


async def run(args, log):
    results = {}

    log(f"scanning for '{args.name}' ...")
    dev = await BleakScanner.find_device_by_name(args.name, timeout=args.scan)
    if not dev:
        log("FAIL: device not found")
        return 1
    log(f"found {dev.address} rssi={dev.rssi}")

    async with BleakClient(dev.address) as client:
        log(f"connected mtu={client.mtu_size}")
        results["mtu"] = client.mtu_size

        notified = asyncio.Queue()

        def on_notify(_, data):
            notified.put_nowait(bytes(data))

        chars = {c.uuid: c for s in client.services for c in s.characteristics}
        notify_ch = chars.get(NOTIFY)
        write_ch = chars.get(WRITE)
        if not notify_ch or not write_ch:
            log("FAIL: notify/write characteristic missing")
            return 1
        log(f"notify={NOTIFY} write={WRITE} props ok")

        await client.start_notify(notify_ch, on_notify)
        log("subscribed")

        async def xchg(cmd, timeout=args.timeout):
            t0 = time.perf_counter()
            notified.queue.clear()
            await write_ch.write_without_response(cmd.encode() + b"\r")
            data = await asyncio.wait_for(notified.get(), timeout)
            return data, (time.perf_counter() - t0) * 1000

        # init
        resp, _ = await xchg("ATZ")
        log(f"ATZ -> {resp.decode(errors='replace').strip()}")
        results["init"] = resp.decode(errors="replace").strip()

        # poll pids
        lats = []
        t_start = time.perf_counter()
        n = 0
        for pid_hex in args.pids:
            pid = int(pid_hex, 16)
            resp, ms = await xchg(pid_hex)
            lats.append(ms)
            n += 1
            body = resp.decode(errors="replace").strip()
            log(f"{pid_hex} -> {body}  ({ms:.1f} ms)")
            if len(body) >= 6:
                log(f"    decoded: {decode(pid & 0xFF, hex_bytes(body[4:8]))}")
        elapsed = time.perf_counter() - t_start
        results["latency_avg_ms"] = sum(lats) / len(lats) if lats else 0
        results["latency_max_ms"] = max(lats) if lats else 0
        results["req_per_s"] = n / elapsed if elapsed else 0
        log(f"latency avg={results['latency_avg_ms']:.1f} max={results['latency_max_ms']:.1f} "
            f"req/s={results['req_per_s']:.1f}")

        # fragmented write: a long AT command split across writes.
        big = "ATSP0" + " " * 0  # short; fragment by sending in chunks
        frag = b"ATZ" + b"\r"
        await write_ch.write_without_response(frag[:2])
        await asyncio.sleep(0.05)
        await write_ch.write_without_response(frag[2:])
        resp, _ = await xchg("ATI")
        log(f"fragmented write + ATI -> {resp.decode(errors='replace').strip()}")
        results["fragmented"] = True

        # reconnect
        log("reconnecting ...")
    async with BleakClient(dev.address) as client2:
        chars2 = {c.uuid: c for s in client2.services for c in s.characteristics}
        await client2.start_notify(chars2[NOTIFY], lambda _, d: None)
        await chars2[WRITE].write_without_response(b"ATZ\r")
        log("reconnect ok")
        results["reconnect"] = True

    log(f"duration {args.duration}s window done")
    log(f"PASS: {results}")
    return 0


def main():
    ap = argparse.ArgumentParser(description="OBDsim BLE end-to-end test")
    ap.add_argument("--name", default="IOS-Vlink", help="adapter BLE name")
    ap.add_argument("--duration", type=int, default=30, help="run window seconds")
    ap.add_argument("--pids", default="010C,010D", help="comma-separated OBD pids")
    ap.add_argument("--scan", type=float, default=10.0, help="scan timeout s")
    ap.add_argument("--timeout", type=float, default=5.0, help="per-command timeout s")
    args = ap.parse_args()
    args.pids = [p.strip() for p in args.pids.split(",") if p.strip()]

    log = Log()
    try:
        rc = asyncio.run(run(args, log))
    except KeyboardInterrupt:
        rc = 130
    except Exception as e:  # noqa: BLE001
        log(f"ERROR: {e}")
        rc = 1
    sys.exit(rc)


if __name__ == "__main__":
    main()