# ELM327 compatibility

OBDsim presents as `ELM327 v2.3` and speaks ISO 15765-4 CAN, 11-bit, 500 kbit/s.

## Implemented AT commands

| Command | Behaviour |
|---|---|
| ATZ | reset, returns `ELM327 v2.3` |
| ATI | identification string |
| ATE0/1 | echo off/on |
| ATL0/1 | linefeeds off/on |
| ATS0/1 | spaces on/off |
| ATH0/1 | headers off/on |
| ATD0/1 | DTR |
| ATCAF0/1 | auto format |
| ATSP n | protocol select (accepted) |
| ATTP n | protocol (accepted) |
| ATDP | protocol list |
| ATDPN | protocol number |
| ATAT n | adaptiveness |
| ATST n | timeout |
| ATSH n | header mask |
| ATCRA n | receive filter |
| ATCFC n | filter mask |
| ATAL n | recall |
| ATNL n | normal mode |
| ATRV | battery voltage |
| AT@1 | version scan |

Unknown commands return `?`.

## OBD services

| Mode | Support |
|---|---|
| 01 | supported PIDs 01..20 (see PID registry) |
| 03 | stored DTCs |
| 04 | clear DTCs |
| 07 | pending DTCs |
| 09 | PID 00 supported-PID bitmap, PID 02 VIN |
| 0A | permanent DTCs |
| 22 | extended/UDS RIDs via config table |

## Confirmed vs provisional

| Item | Status |
|---|---|
| `ELM327 v2.3` identity | provisional (matches Vgate string) |
| ISO 15765-4 11-bit 500k | provisional |
| AT command set | confirmed by native tests |
| Mode 01 encoders | confirmed by native tests |
| DTC/VIN/extended | confirmed by native tests |
| Real-adapter parity | pending (run `inspect_adapter.py` vs a real Vgate) |