# MP2 — Group Membership and Failure Detection

Ping/ack failure detector over UDP with an optional suspicion mechanism. See the [top-level README](../README.md#mp2--group-membership-and-failure-detection) for the design and the [report](_CS425_MP2_Report__Submission.pdf) for measurements.

## Build and run

```bash
make
./node <node_id>      # 1..10, one per VM; node 1 is the introducer
```

## Commands

| Command | |
|---|---|
| `join` · `leave` | Enter or leave the group |
| `list_mem` · `list_self` | Show the membership list or this node's id |
| `enable_sus` · `disable_sus` · `status_sus` · `list_sus` | Control and inspect suspicion |

`server` and `client` (also built by `make`) are the distributed-grep tools from MP1, kept for debugging the node logs.
