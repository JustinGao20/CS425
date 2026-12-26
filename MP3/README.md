# MP3 — HyDFS

Replicated file system on a consistent-hashing ring, built on the MP2 membership layer. See the [top-level README](../README.md#mp3--hydfs-a-hybrid-distributed-file-system) for the design and the [report](CS425_MP3_Report_.pdf) for measurements.

## Build and run

Requires OpenSSL (`-lssl -lcrypto`).

```bash
make
./node <node_id>      # 1..10, one per VM; then type `join`
```

## Commands

All MP2 commands, plus:

| Command | |
|---|---|
| `create <local> <hydfs>` | Upload a file |
| `get <hydfs> <local>` | Download from any replica |
| `getfromreplica <vm> <hydfs> <local>` | Download from a specific replica |
| `append <local> <hydfs>` | Append a local file's contents |
| `multiappend <hydfs> <vm_i> <local_i> ...` | Concurrent appends from several VMs |
| `merge <hydfs>` | Make all replicas identical |
| `ls <hydfs>` · `store` · `list_mem_ids` | File location, local files, ring ids |

`dataset/` holds sample text files used for testing.
