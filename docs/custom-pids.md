# Custom / extended PIDs

OBDsim exposes extended data through Mode 22 (and UDS ReadDataByIdentifier)
using a config-driven table, so new PIDs can be added without recompiling.

## Config file

`storage/pids/subaru_extended.conf` is the seed. Each non-comment line:

```
id scale offset length ecu field synthetic
```

- `id` — 16-bit Mode 22 / UDS RID (decimal).
- `scale`, `offset` — `value = raw * scale + offset`.
- `length` — response data bytes (1..4).
- `ecu` — target ECU index.
- `field` — which vehicle signal: 0=rpm 1=speed 2=coolant 3=maf 4=throttle
  5=voltage 6=oil 7=fuel.
- `synthetic` — 1 when not confirmed against a real car.

Load with `obd_ext_load(path)`; read with `obd_ext_read(id, ...)`. Unknown ids
return false and the dispatcher answers `NO DATA`. Ids absent from the table
fall back to the raw request/response map in `obd_extended.c`.

The seed values are representative for a naturally aspirated 2.5 L petrol
vehicle, not authoritative Subaru specifications.