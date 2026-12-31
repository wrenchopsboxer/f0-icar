# CSV replay format

`simulation/replay.c` streams a CSV trip recording and reconstructs vehicle
state without loading the whole file.

## Columns

```
t_ms,rpm,speed,coolant,throttle,maf,voltage,gear,engine
```

- `t_ms` — timestamp in milliseconds (required; a bad value skips the row).
- `rpm`, `speed`, `coolant`, `throttle`, `maf`, `voltage` — continuous; these
  interpolate linearly between rows.
- `gear`, `engine` — discrete; these hold the previous row's value.

Missing or non-numeric trailing columns take defaults (0 / false). Malformed
rows are skipped and counted.

## Playback

- `replay_step(r, dt_ms, out)` advances by `dt_ms * speed`, interpolates into
  `out`, and holds discrete fields.
- `replay_set_speed` scales playback; `replay_pause` freezes; `replay_set_loop`
  restarts the source at EOF (via a restart callback).
- `replay_progress` returns 0..100 against the last row timestamp.

Memory is bounded: the engine keeps only the current and next row regardless of
file size.

## Sample

`storage/recordings/example_drive.csv` is a short idle-to-cruise-to-idle trace.