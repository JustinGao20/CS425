<div align="center">

# CS 425 · Distributed Systems

**University of Illinois Urbana-Champaign · Fall 2024 · Group 47**

Four machine problems that stack into one system: a log querier, a failure detector,<br/>
a replicated file system, and a fault-tolerant stream-processing engine — all running on a 10-VM cluster.

![C++](https://img.shields.io/badge/language-C%2B%2B-00599c)
![Sockets](https://img.shields.io/badge/network-TCP%20%2B%20UDP%20sockets-555)
![Cluster](https://img.shields.io/badge/cluster-10%20VMs-222)
![Term](https://img.shields.io/badge/term-Fall%202024-e84a27)

</div>

---

## Contents

| | Project | What it is | Builds on |
|---|---|---|---|
| [`MP1/`](MP1) | **Distributed Log Querier** | Run `grep` across every machine in the cluster from any one of them | — |
| [`MP2/`](MP2) | **Group Membership & Failure Detection** | SWIM-style ping/ack over UDP, with an optional suspicion mechanism | MP1 |
| [`MP3/`](MP3) | **HyDFS — Hybrid Distributed File System** | Consistent-hashing ring, 3-way replication, concurrent appends and merge | MP2 |
| [`MP4/`](MP4) | **RainStorm — Stream Processing** | Leader/worker pipeline with exactly-once output and state recovery | MP3 |

Each folder contains the source, a short README on how to run it, and the report we submitted (design + measurements).

```mermaid
flowchart LR
    mp1["MP1<br/>Distributed grep"] --> mp2["MP2<br/>Membership &<br/>failure detection"]
    mp2 --> mp3["MP3<br/>HyDFS<br/>replicated storage"]
    mp3 --> mp4["MP4<br/>RainStorm<br/>stream processing"]
    mp1 -. "debugging: grep the logs of all nodes" .-> mp3
    mp2 -. "membership list and failure events" .-> mp4
```

---

## MP1 — Distributed log querier

> [`MP1/`](MP1) · [report](MP1/CS425_MP1_Report_.pdf)

Query the logs of all ten machines with a single `grep` from any of them.

- **Server** ([`host.cpp`](MP1/host.cpp)) — one per VM, listens on TCP port 8080, runs the requested `grep` on its local log, and returns the matching lines followed by the match count.
- **Client** ([`client_multithread.cpp`](MP1/client_multithread.cpp)) — opens one connection per server, **one thread each**, so a slow or dead machine does not hold up the others. Each VM's output is saved to `VM<n>.output` and the per-machine and total counts are printed.
- **Unit test** ([`unit_test.py`](MP1/unit_test.py)) — compares the distributed result against a local `grep` over a copy of all logs.

Measured latency grows with the size of the result set, from roughly 0.1 s for rare patterns to about 1.3 s when over a million lines match.

---

## MP2 — Group membership and failure detection

> [`MP2/src/node.cpp`](MP2/src/node.cpp) · [report](MP2/_CS425_MP2_Report__Submission.pdf)

Every node keeps a list of which machines are alive, and the cluster notices within seconds when one crashes.

- **Join** — node 1 is the introducer. Others send it a join ping and retry until acknowledged.
- **Failure detection** — a ping/ack loop over UDP. A node that misses its ack is not declared dead right away: a random live peer is asked to probe it with an indirect `PING-REQ`.
- **Suspicion (PingAck+S)** — can be switched on and off at runtime. When on, an unresponsive node is first marked *suspected* and only removed after a further timeout, trading detection speed for fewer false positives.
- **Threads** — a listener for incoming UDP messages, the ping/ack loop, and an interactive command loop.

| Message | Meaning |
|---|---|
| `PING<id>` / `ACK<id>` | Direct liveness probe and reply; also used for joining |
| `PING-REQ-<from>-<target>` | Ask a peer to probe `target` on our behalf |
| `LEAVE<id>` | Voluntary departure |

| Command | |
|---|---|
| `join` · `leave` | Enter or leave the group |
| `list_mem` · `list_self` | Show the membership list or this node's id |
| `enable_sus` · `disable_sus` · `status_sus` · `list_sus` | Control and inspect the suspicion mechanism |

**What we measured** — suspicion lowers the false-positive rate under message loss at every loss rate we tried, and costs more bandwidth and slower detection in return.

---

## MP3 — HyDFS, a hybrid distributed file system

> [`MP3/src/`](MP3/src) · [report](MP3/CS425_MP3_Report_.pdf)

A file store that survives two simultaneous machine failures, combining ideas from HDFS and Cassandra.

- **Placement** — nodes and file names are hashed with SHA-256 onto a ring ([`file_system.cpp`](MP3/src/file_system.cpp)). A file lives on the first node at or after its hash and on the next two successors, so every file has **3 replicas**.
- **Two channels** — membership and failure detection keep using MP2's UDP protocol; file data moves over TCP ([`TCP_server.cpp`](MP3/src/TCP_server.cpp), [`TCP_client.cpp`](MP3/src/TCP_client.cpp)).
- **Re-replication** — when the failure detector removes a node, surviving replicas find the files that node held and copy them to the new successor, restoring three copies.
- **Concurrent appends** — `multiappend` launches appends from several machines at once. Each replica records the appends in the order it received them.
- **Merge** — one replica's order is chosen as the template and pushed to the other two, after which all three replicas hold identical content.

| Command | |
|---|---|
| `create <local> <hydfs>` | Upload a file |
| `get <hydfs> <local>` · `getfromreplica <vm> <hydfs> <local>` | Download from any replica, or from a specific one |
| `append <local> <hydfs>` | Append a local file's contents |
| `multiappend <hydfs> <vm_i> <local_i> ...` | Concurrent appends from several VMs |
| `merge <hydfs>` | Make all replicas identical |
| `ls <hydfs>` · `store` · `list_mem_ids` | Where a file lives, what this node stores, the ring |

**What we measured**

| Experiment | Result |
|---|---|
| Re-replication after a failure | Grows near-linearly with file size, about 1.2 s for 1 MB up to about 6 s for 100 MB |
| Merge after 1000 concurrent appends | About 1 – 5 s for 4 KB appends and 2 – 6.5 s for 40 KB appends, as clients go from 1 to 10 |

---

## MP4 — RainStorm, fault-tolerant stream processing

> [`MP4/src/`](MP4/src) · [report](MP4/CS425_MP4_Report_.pdf)

A small stream-processing framework in the spirit of Storm and Spark Streaming: a job is a two-stage pipeline of operators applied to a file stored in HyDFS.

```
rainstorm <op1> <op2> <src_file> <dest_file> <num_tasks> "X1" "X2"
```

- **Leader** ([`leader_server.cpp`](MP4/src/leader_server.cpp)) — the node that receives the command. It splits the source into `num_tasks` partitions and hands them to workers round-robin, one thread per assignment.
- **Workers** ([`rainstorm_server.cpp`](MP4/src/rainstorm_server.cpp)) — every node runs a RainStorm server on port `8090 + node_id`, applies both operators to its partition and streams results back to the leader, which prints them as they arrive.
- **Failure handling** — the leader is told by the membership layer when a worker dies. It reassigns that worker's partition to an idle worker, discards the partial output and counts attributed to the failed worker, and removes duplicates from the final result, so each record is reflected **exactly once**.

**The two applications** ([`process.cpp`](MP4/src/process.cpp)), run on the City of Champaign traffic-signs dataset:

| | Stage 1 | Stage 2 | Kind |
|---|---|---|---|
| **App 1** | Keep lines containing pattern `X1` | Project `OBJECTID` and `Sign_Type` | Stateless: filter → transform |
| **App 2** | Keep signs whose `Sign_Post` equals `X1` | Count signs per `Category` | Stateful: filter → aggregate by key |

**What we measured** — execution time against Spark Streaming on the same cluster (from the report):

| Workload | RainStorm | Spark Streaming |
|---|---|---|
| Traffic signs, simple pipeline | 3.5 s | 3.1 s |
| AS-733 graph dataset, simple pipeline | 6.9 s | 7.3 s |
| AS-733 graph dataset, aggregation pipeline | 15.4 s | 12.7 s |

RainStorm is competitive on lightweight pipelines and falls behind on heavy aggregation, where Spark's shuffle is better optimised.

---

## Building and running

The code targets the course cluster of ten Linux VMs (`fa24-cs425-47xx`); the host names are hard-coded in the sources. It needs `g++` and, from MP3 on, OpenSSL for hashing.

```bash
# MP1
g++ MP1/host.cpp -o host && ./host                       # on every VM
g++ MP1/client_multithread.cpp -o client && ./client grep <pattern>

# MP2 – MP4 (each builds on the previous one)
cd MP4 && make
./node <node_id>          # node_id is 1..10; start node 1 first, it is the introducer
```

Then type `join` on each node, followed by any of the commands listed above.

---

## Repository layout

```
.
├── MP1/                  Distributed grep (client, server, unit test)
├── MP2/src/              Membership protocol and failure detector
├── MP3/src/              + HyDFS file system, TCP file transfer
├── MP4/src/              + RainStorm leader, workers and operators
│   ├── dataset/          Test files and the traffic-signs dataset
│   └── Log/              Job output directory
└── */CS425_MP*_Report*.pdf   Submitted reports
```

`MP2/src`, `MP3/src` and `MP4/src` are cumulative snapshots: each later folder contains the earlier layers plus its own.

---

## Team

**Group 47** — Jiaye Wang (`jiayew3`) and Junjie Gao (`junjieg2`). The full commit history of the original course repository is preserved.

## Academic integrity

This repository is an archive of our own coursework. CS 425 reuses its assignments, so please do not copy from or redistribute this code.
