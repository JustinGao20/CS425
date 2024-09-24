#ifndef PING_ACK_NODE_H
#define PING_ACK_NODE_H

#include <cstring>
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sstream>
#include <vector>
#include <thread>
#include <map>
#include <fstream>
#include <sys/time.h>
#include <unordered_map>
#include "UDP_sender.h"

using namespace std;

// Structure to hold each membership entry
struct MembershipListEntry {
    int node_id;          // Node's identifier
    long timestamp;       // Timestamp when the node was added or marked failed
    string hostname;      // Node's hostname
    string port;          // Node's port number

    // Constructor for MembershipListEntry
    MembershipListEntry(int id, long time, const string& host, const string& p)
        : node_id(id), timestamp(time), hostname(host), port(p) {}
};

class Node {
public:
    // Constructor to initialize node with id and port
    Node(int node_id, int port);

    // Method to join the membership list
    int join();

    // Main listen loop to receive messages
    int listen();

private:
    // Current node information
    int _node_id;
    string _port;

    // Current node's membership list
    vector<MembershipListEntry> live_nodes;
    vector<MembershipListEntry> failed_nodes;
    
    // Full VM list (hostname lookup by node id)
    unordered_map<int, string> full_membership_list = {
        {1, "fa24-cs425-4701.cs.illinois.edu"},
        {2, "fa24-cs425-4702.cs.illinois.edu"},
        {3, "fa24-cs425-4703.cs.illinois.edu"},
        {4, "fa24-cs425-4704.cs.illinois.edu"},
        {5, "fa24-cs425-4705.cs.illinois.edu"},
        {6, "fa24-cs425-4706.cs.illinois.edu"},
        {7, "fa24-cs425-4707.cs.illinois.edu"},
        {8, "fa24-cs425-4708.cs.illinois.edu"},
        {9, "fa24-cs425-4709.cs.illinois.edu"},
        {10, "fa24-cs425-4710.cs.illinois.edu"}
    };

    // Get the current timestamp in microseconds
    long get_current_timestamp();
};

#endif // PING_ACK_NODE_H
