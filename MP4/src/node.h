#ifndef NODE_H
#define NODE_H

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
#include <thread>
#include <mutex>
#include <queue>
#include <condition_variable>
#include <algorithm>
#include <random>
#include <atomic>

#include "UDP_sender.h"
#include "file_system.h"
#include "leader_server.h"
#include "rainstorm_server.h"

#define PORT 8080

// Structure to hold each membership entry
struct MembershipListEntry {
    int node_id;          // Node's identifier
    long timestamp;       // Timestamp when the node was added or marked failed
    std::string hostname; // Node's hostname
    std::string port;     // Node's port number

    // Constructor for MembershipListEntry
    MembershipListEntry(int id, long time, const std::string& host, const std::string& p)
        : node_id(id), timestamp(time), hostname(host), port(p) {}
};

class Node {
public:
    // Constructor to initialize the node with its ID and port
    Node(int node_id, int port, std::ofstream& log_file, file_system* fs);

    // Membership list containing live nodes
    std::vector<MembershipListEntry> live_nodes;


    // setter for _fs
    void set_file_system(file_system* fs);

    void add_leader_server(LeaderServer* leader_server);

    // Method to join the membership list
    int join();

    // Method to leave the group and notify other nodes
    void leave();

    // Main listen loop to receive messages (runs in a separate thread)
    int listen();

    // Main ping-ack loop for periodic pinging and failure detection
    int ping_ack_loop();

    // List the current membership list
    void list_mem();

    // List the node's own ID
    void list_self();

    // Enable suspicion mechanism
    void enable_sus();

    // Disable suspicion mechanism
    void disable_sus();

    // Display the current status of the suspicion mechanism
    void status_sus();

    // List suspected nodes (optional command)
    void list_sus();

    // CLI loop to accept and process user commands
    void command_loop();

    std::string read_quoted(std::istringstream &iss);

private:
    std::vector<std::string> message_queue;  // queue for storing received messages
    std::mutex queue_mutex;                 // Mutex to protect access to the message queue
    std::atomic<bool> stop_thread{false};
    std::thread ping_ack_thread;

    // Node information
    int _node_id;                 // Node's ID
    std::string _port;            // Node's port
    std::ofstream& _log_file;
    file_system* _fs;
    std::vector<LeaderServer*> _leader_servers;
    std::chrono::time_point<std::chrono::system_clock> start_time;  // Start time of the node

    // Full list of VMs (node IDs mapped to hostnames)
    std::unordered_map<int, std::string> full_membership_list = {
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

    // Suspicion status and suspected nodes list
    bool suspicion_enabled = true;
    std::unordered_map<int, long> suspected_nodes;

    // Communication helper methods
    int send_ping(std::string hostname);
    int send_ping_req(int target_node_id, int intermediary_node_id);
    int send_ack(std::string hostname);
    int send_leave(std::string hostname);
    void enter_suspicion(int node_id);

    // Utility functions
    void wait_for_indirect_acks(const std::vector<int>& nodes_ping_req_sent);
    void handle_no_ack(const std::vector<int>& nodes_without_ack);
    void add_node_to_live_nodes(int node_id, const std::string& hostname);
    void mark_node_failed(int failed_node_id);
    bool is_node_alive(int node_id);
    long get_current_timestamp();
    int select_random_node(int target_node_id);
};

#endif // NODE_H