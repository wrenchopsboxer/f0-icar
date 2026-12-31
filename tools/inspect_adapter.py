#!/usr/bin/env python3
"""Inspect a BLE adapter and dump its profile as JSON.

Reports name, advertising UUIDs, GATT services/characteristics (props +
descriptors) and MTU. With --interrogate it also sends read-only AT/OBD
queries; it never writes DTCs or config.
"""
import argparse
import asyncio
import json
import sys

from bleak import BleakClient, BleakScanner

SERVICE = "0000fff0-0000-1000-8000-00805f9b34fb"
WRITE = "0000fff2-0000-1000-8000-00805f9b34fb"


async def run(args):
    out = {"name": args.name, "address": None, "rssi": None, "mtu": None,
           "services": [], "interrogation": []}

    dev = await BleakScanner.find_device_by_name(args.name, timeout=args.scan)
    if not dev:
        out["error"] = "not found"
        return out
    out["address"] = dev.address
    out["rssi"] = dev.rssi
    adv = dev.advertising or {}
    out["adv"] = {"uuids": adv.get("uuids", []), "tx_power": adv.get("tx_power"),
                  "manufacturer_data": {str(k): v.hex() for k, v in
                                        (adv.get("manufacturer_data") or {}).items()}}

    async with BleakClient(dev.address) as client:
        out["mtu"] = client.mtu_size
        for s in client.services:
            sd = {"uuid": s.uuid, "characteristics": []}
            for c in s.characteristics:
                descs = []
                for d in c.descriptors:
                    try:
                        v = await d.read()
                        descs.append({"uuid": d.uuid, "value": v.decode(errors="replace")})
                    except Exception:
                        descs.append({"uuid": d.uuid, "value": None})
                sd["characteristics"].append({
                    "uuid": c.uuid,
                    "props": c.properties,
                    "handle": c.handle,
                    "descriptors": descs,
                })
            out["services"].append(sd)

        if args.interrogate:
            chars = {c.uuid: c for s in client.services for c in s.characteristics}
            wch = chars.get(WRITE)
            if wch:
                for q in args.queries:
                    try:
                        await wch.write_without_response(q.encode() + b"\r")
                        await asyncio.sleep(args.settle)
                        out["interrogation"].append({"cmd": q, "ok": True})
                    except Exception as e:  # noqa: BLE001
                        out["interrogation"].append({"cmd": q, "ok": False, "err": str(e)})

    return out


def main():
    ap = argparse.ArgumentParser(description="OBDsim BLE adapter inspector")
    ap.add_argument("--name", default="IOS-Vlink")
    ap.add_argument("--scan", type=float, default=10.0)
    ap.add_argument("--interrogate", action="store_true",
                    help="send read-only AT/OBD queries (never writes DTCs/config)")
    ap.add_argument("--queries", default="ATI,ATRV,010C",
                    help="comma-separated read-only queries")
    ap.add_argument("--settle", type=float, default=0.2)
    args = ap.parse_args()
    args.queries = [q.strip() for q in args.queries.split(",") if q.strip()]

    try:
        data = asyncio.run(run(args))
    except Exception as e:  # noqa: BLE001
        data = {"error": str(e)}
    print(json.dumps(data, indent=2))
    sys.exit(0 if "error" not in data else 1)


if __name__ == "__main__":
    main()