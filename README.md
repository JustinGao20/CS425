# FA24-CS425-MP-G47

## Introduction

This is the MP repository for Fa24 CS425 MP Group Number:47

Group Member: Jiaye Wang (Jiayew3), Junjie Gao (Junjieg2)

## How to Compile and run MP1
```
1. Download the log datasets from the website and then place the cooresponding log files in each VM under the repo's root directory.

2. Compile the client code using: "g++ client_multithread.cpp -o client_multithread" (g++ (GCC) 11.4.1 20231218 (Red Hat 11.4.1-3))

3. Compile the host code using: "g++ host.cpp -o host" (g++ (GCC) 11.4.1 20231218 (Red Hat 11.4.1-3))

4. Open each VM and run the host executable "host" using: ./host

5. On any VM, run the client executable "client_multithread" using: ./client_multithread grep {pattern that you want to grep from}

6. The total matching lines will be print on the terminal, while each VM's output result will be stored in VM{number}.output
```
## How to Compile and run MP2
```
1. CD into the MP2 folder "MP2"

2. Compile the code using "Make"

3. Open each VM and run the node executable "node" using: ./node {node_id of the current VM}

4. Type the command and the output result will be print onto the terminal of each VM
```

