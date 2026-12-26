# MP4 — RainStorm

Fault-tolerant stream processing on top of HyDFS (MP3) and the membership layer (MP2). See the [top-level README](../README.md#mp4--rainstorm-fault-tolerant-stream-processing) for the design and the [report](CS425_MP4_Report_.pdf) for measurements.

## Build and run

Requires OpenSSL (`-lssl -lcrypto`).

```bash
make
./node <node_id>      # 1..10, one per VM; then type `join`
```

## Submitting a job

All MP2 and MP3 commands still work. A job is submitted from any node, which becomes its leader:

```
rainstorm <op1> <op2> <src_file> <dest_file> <num_tasks> "X1" "X2"
```

| Application | `op1` → `op2` | Parameters |
|---|---|---|
| Filter and project | `filter.exe` → `extract.exe` | `X1` = pattern to match |
| Filter and count by category | `match.exe` → `count.exe` | `X1` = `Sign_Post` type to keep; counts are per `Category` |

Results are written under `Log/`. `dataset/Traffic_Signs*.txt` are the full traffic-signs dataset and 1,000 / 5,000 / 10,000-line samples of it.
