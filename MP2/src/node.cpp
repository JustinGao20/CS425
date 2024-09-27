#include "node.h"
#include "UDP_sender.h"

using namespace std;

#define PORT 8080
std::ofstream log_file;
std::queue<std::string> message_queue;
std::mutex queue_mutex;
std::mutex live_nodes_mutex;
std::condition_variable queue_cv;
std::atomic<bool> live_nodes_received(false);
std::string live_nodes_message;

// Initialize a node with node_id and port 
Node::Node(int node_id, int port) {
    this->_node_id = node_id;
    this->_port = to_string(port);
    start_time = std::chrono::system_clock::now();
}

// For a node to join the membership list
// If it is 1, since 1 is introducer, then by default, it is in the membership list
// If it is not 1, send a join request to Node 1
int Node::join() {
    int max_retries = 5;
    int retry_count = 0;
    bool joined = false;
    while (retry_count < max_retries && !joined) {
        if (_node_id == 1) {
            // If this node is the introducer (Node 1)
            long time = get_current_timestamp();
            string hostname = full_membership_list[_node_id];  // Access introducer's hostname
            std::lock_guard<std::mutex> lock(live_nodes_mutex);
            live_nodes.push_back(MembershipListEntry(_node_id, time, hostname, _port));
            std::lock_guard<std::mutex> unlock(live_nodes_mutex);
            log_file << "Node: " << _node_id << " joined as introducer." << endl;
            joined = true;
            return 0;
        } else {
            // Send join request (PING) to Node 1 (the introducer)
            string host = "fa24-cs425-4701.cs.illinois.edu";
            send_join(host);

            // Wait for join request response 
            int wait_time = 0;
            while (!live_nodes_received && wait_time < 3) {
                std::this_thread::sleep_for(std::chrono::seconds(1));
                wait_time++;
            }
            // while (received_ack) {
            //     string received_message = message_queue.front();
            //     message_queue.pop();
            //     log_file << "Node: " << _node_id << " Processing message: " << received_message << endl;

            //     // Check if this is the ACK from the introducer
            //     if (received_message.find("ACK1") != string::npos) {
            //         log_file << "Acknowledgment received from introducer." << endl;

            //         // Add Node 1 (introducer) to the live_nodes list
            //         long time = get_current_timestamp();
            //         string hostname = full_membership_list[1];
            //         live_nodes.push_back(MembershipListEntry(1, time, hostname, "8080"));
            //         // Add the current node (itself) to the live_nodes list
            //         live_nodes.push_back(MembershipListEntry(_node_id, time, full_membership_list[_node_id], _port));
            //         log_file << "Node: " << _node_id << " successfully joined and added itself to the live nodes list." << endl;
            //         joined = true;
            //         return 0;
            //     }
            // }
            if (live_nodes_received) {
                log_file << "Node: " << _node_id << " Processing received live_nodes message." << endl;
                
                // Process the live_nodes message

                std::istringstream iss(live_nodes_message.substr(10));
                string node_info;
                while (iss >> node_info) {
                    size_t first_colon = node_info.find(':');
                    size_t second_colon = node_info.find(':', first_colon + 1);
                    size_t third_colon = node_info.find(':', second_colon + 1);
                    int node_id = stoi(node_info.substr(0, first_colon));
                    string hostname = node_info.substr(first_colon + 1, second_colon - first_colon - 1);
                    string port = node_info.substr(second_colon + 1, third_colon - second_colon - 1);
                    long timestamp = stol(node_info.substr(third_colon + 1));
                    if (!is_node_alive(node_id)) {
                        log_file << "Node: " << _node_id << " Adding Node " << node_id << " to live_nodes from received list." << endl;
                        std::lock_guard<std::mutex> lock(live_nodes_mutex);
                        live_nodes.push_back(MembershipListEntry(node_id, timestamp, hostname, port));
                        std::lock_guard<std::mutex> unlock(live_nodes_mutex);
                    }
                }

                // Add the current node to the live_nodes list
                long time = get_current_timestamp();
                std::lock_guard<std::mutex> lock(live_nodes_mutex);
                live_nodes.push_back(MembershipListEntry(_node_id, time, full_membership_list[_node_id], _port));
                std::lock_guard<std::mutex> unlock(live_nodes_mutex);
                log_file << "Node: " << _node_id << " successfully joined and added itself to the live nodes list." << endl;
                joined = true;
                return 0;
            } else {
                // No response from the introducer
                log_file << "Node: " << _node_id << " No live_nodes received after waiting. Retrying." << endl;
                retry_count++;
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
        }
    }
    log_file << "Cannot join the membership list. No ACK from introducer." << endl;
    return -1;
}

// Listener Thread
int Node::listen() {
    int sockfd;
    struct sockaddr_in server_addr;
    char buffer[1024];

    // Create listener socket for UDP
    sockfd = socket(AF_INET, SOCK_DGRAM, 0);  // Use SOCK_DGRAM for UDP
    if (sockfd < 0) {
        log_file << "Node: " << _node_id << " Error creating listening socket." << endl;
        return -1;
    }

    // Set up listener address
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);

    if (bind(sockfd, (const struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        log_file << "Node: " << _node_id << " Bind failed." << endl;
        close(sockfd);
        return -1;
    }

    log_file << "Node: " << _node_id << " listening on port " << PORT << "..." << endl;

    while (true) {
        int n = recvfrom(sockfd, buffer, sizeof(buffer) - 1, 0, nullptr, nullptr);
        if (n < 0) {
            log_file << "Node: " << _node_id << " Error receiving data." << endl;
            return -1;
        }
        buffer[n] = '\0';
        string received_message(buffer);
        log_file << "Node: " << _node_id << " Received data: " << received_message << endl;

        // Handle JOIN response
        if (received_message.find("LIVE_NODES") == 0) { 
            log_file << "Node: " << _node_id << " Received live_nodes list from introducer." << endl;
            {
                live_nodes_message = received_message;
                live_nodes_received = true;
            }
            continue;
        }

        // If not joined, disregard other types of messages
        if (!is_node_alive(_node_id)) {
            log_file << "Haven't joined, discard Any request" << endl;
            continue;
        }

        // Handle JOIN messages
        if (received_message.find("JOIN") == 0) {
            int joining_node_id = stoi(received_message.substr(4));
            log_file << "Node: " << _node_id << " Received JOIN request from Node " << joining_node_id << endl;
            long time = get_current_timestamp();
            string joining_node_hostname = full_membership_list[joining_node_id];
            send_live_nodes(joining_node_hostname);
            add_node_to_live_nodes(joining_node_id, joining_node_hostname);
            continue;
        }

        // Handle PING-REQ messages
        else if (received_message.find("PING-REQ-") == 0) {
            size_t first_dash = received_message.find('-', 9);
            int requester_node_id = stoi(received_message.substr(9, first_dash - 9));
            int target_node_id = stoi(received_message.substr(first_dash + 1));

            log_file << "Node: " << _node_id << " Received PING-REQ from Node " << requester_node_id << " to ping Node " << target_node_id << endl;

            // If the current node is the target node
            if (target_node_id == _node_id) {
                log_file << "Node: " << _node_id << " is the target node of PING-REQ. Sending ACK back to Node " << requester_node_id << endl;
                string requester_hostname = full_membership_list[requester_node_id];
                send_ack(requester_hostname);
                continue;
            } else {
                // If the current node is the intermediary, forward message to target
                string target_hostname = full_membership_list[target_node_id];
                UDP_Sender UDP;
                if (UDP.UDP_send(received_message, target_hostname, to_string(PORT)) < 0) {
                    log_file << "Node: " << _node_id << " Failed to forward PING-REQ to target Node " << target_node_id << " for Node " << requester_node_id << endl;
                    continue;
                };
            }
            continue;
        }

        // Handle PING messages
        else if (received_message.find("PING") == 0) {
            int sender_node_id = stoi(received_message.substr(4));
            string ack_message = "ACK" + to_string(_node_id);
            string sender_hostname = full_membership_list[sender_node_id];
            if (!is_node_alive(sender_node_id)) {
                add_node_to_live_nodes(sender_node_id, sender_hostname);
                log_file << "Node: " << _node_id << " Added Node " << sender_node_id << " to live_nodes" << endl;
            }
            send_ack(sender_hostname);
            log_file << "Node: " << _node_id << " Sent ACK to Node " << sender_node_id << " (" << sender_hostname << ")" << endl;
            continue;
        }

        // Handle LEAVE messages
        else if (received_message.find("LEAVE") == 0) {
            int leaving_node_id = stoi(received_message.substr(5));
            {
                std::lock_guard<std::mutex> lock(live_nodes_mutex);
                live_nodes.erase(
                    std::remove_if(live_nodes.begin(), live_nodes.end(),
                        [leaving_node_id](const MembershipListEntry& entry) {
                            return entry.node_id == leaving_node_id;
                        }),
                    live_nodes.end()
                );
                std::lock_guard<std::mutex> unlock(live_nodes_mutex);
                suspected_nodes.erase(leaving_node_id);
            }
            continue;
        }

        // Handle ACK messages
        else if (received_message.find("ACK") == 0){
            std::lock_guard<std::mutex> lock(queue_mutex);
            message_queue.push(received_message);
            queue_cv.notify_all();
        }
        
        else {
            continue;
        }
    }
    close(sockfd);
    return 0;
}

// Main Ping-ack-loop
int Node::ping_ack_loop() {
    while (true) {
        if (!is_node_alive(_node_id)) {
            log_file << "Node: " << _node_id << " is not in the live nodes list, stop ping_ack_loop." << endl;
            break;
        }
        for (const auto& member : live_nodes) {
            int target_node_id = member.node_id;
            const std::string& target_hostname = member.hostname;

            if (target_node_id == _node_id) {
                continue;
            }

            // Send PING to the target node
            log_file << "Node: " << _node_id << " Sending PING to Node " << target_node_id << " (" << target_hostname << ")" << endl;
            if (send_ping(target_hostname) < 0) {
                log_file << "Node: " << _node_id << " Failed to send PING to Node " << target_node_id << endl;
                continue;
            }

            // Wait for an ACK from the target node (timeout 1 second)
            bool ack_received = false;
            {
                std::unique_lock<std::mutex> lock(queue_mutex);
                ack_received = queue_cv.wait_for(lock, std::chrono::seconds(1), [target_node_id, this]() {
                    while (!message_queue.empty()) {
                        string message = message_queue.front();
                        message_queue.pop();
                        if (message.find("ACK" + std::to_string(target_node_id)) != std::string::npos) {
                            return true;
                        }
                    }
                    return false;
                });
            }

            if (ack_received) {
                log_file << "Node: " << _node_id << " Received ACK from Node " << target_node_id << endl;
                if (!is_node_alive(target_node_id)) {
                    log_file << "Node " << target_node_id << " rejoined, adding it to live_nodes." << endl;
                    add_node_to_live_nodes(target_node_id, target_hostname);
                }
            } else {
                // No ACK received, send PING-REQ to random nodes
                log_file << "Node: " << _node_id << " No ACK received from Node " << target_node_id << ". Sending PING-REQ to other nodes." << endl;
                int random_node_id = select_random_node(target_node_id);
                if (random_node_id == -1) {
                    log_file << "No eligible nodes to send PING-REQ" << endl;
                    continue;
                }
                // Send PING-REQ to the selected random nodes
                log_file << "Node: " << _node_id << " Sending PING-REQ to Node " << random_node_id << " to ping Node " << target_node_id << endl;
                send_ping_req(target_node_id, random_node_id);

                // Wait for an ACK from the target node through one of the intermediaries
                bool indirect_ack_received = false;
                {
                    std::unique_lock<std::mutex> lock(queue_mutex);
                    indirect_ack_received = queue_cv.wait_for(lock, std::chrono::seconds(2), [target_node_id, this]() {
                        while (!message_queue.empty()) {
                            string message = message_queue.front();
                            message_queue.pop();
                            if (message.find("ACK" + std::to_string(target_node_id)) != std::string::npos) {
                                return true;
                            }
                        }
                        return false;
                    });
                }

                if (indirect_ack_received) {
                    log_file << "Node: " << _node_id << " Received indirect ACK from Node " << target_node_id << endl;
                    if (!is_node_alive(target_node_id)) {
                        log_file << "Node " << target_node_id << " rejoined, adding it to live_nodes." << endl;
                        add_node_to_live_nodes(target_node_id, target_hostname);
                    }
                } else {
                    log_file << "Node: " << _node_id << " No indirect ACK received from Node " << target_node_id << ". Marking Node " << target_node_id << " as failed." << endl;
                    mark_node_failed(target_node_id);
                }
            }
        }
        // std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    return 0;
}

//----------------------------------------------------------------//
//----------------------------------------------------------------//
//-----------------------------Helper-----------------------------//
//----------------------------------------------------------------//
//----------------------------------------------------------------//
int Node::send_join(string hostname) { 
    UDP_Sender UDP;
    string message = "JOIN" + to_string(_node_id);
    if (UDP.UDP_send(message, hostname, to_string(PORT)) < 0) {
        return -1;
    };
    log_file << "Sent JOIN to host: " << hostname << endl;
    return 0;
}

int Node::send_live_nodes(const string& hostname) {
    string message = "LIVE_NODES";
    for (const auto& entry : live_nodes) {
        message += " " + to_string(entry.node_id) + ":" + entry.hostname + ":" + entry.port + ":" + to_string(entry.timestamp);
    }

    UDP_Sender UDP;
    if (UDP.UDP_send(message, hostname, to_string(PORT)) < 0) {
        log_file << "Node: " << _node_id << " Failed to send live_nodes to Node at " << hostname << endl;
        return -1;
    } else {
        log_file << "Node: " << _node_id << " Sent live_nodes to Node at " << hostname << endl;
    }
    return 0;
}

int Node::send_ping(string hostname) { 
    UDP_Sender UDP;
    string message = "PING" + to_string(_node_id); 
    if (UDP.UDP_send(message, hostname, to_string(PORT)) < 0) {
        return -1;
    };
    log_file << "Sent PING to host:" << hostname << endl;
    return 0;
}

int Node::send_ping_req(int target_node_id, int intermediary_node_id) {
    string message = "PING-REQ-" + to_string(_node_id) + "-" + to_string(target_node_id);
    string intermediary_hostname = full_membership_list[intermediary_node_id];
    UDP_Sender UDP;
    if (UDP.UDP_send(message, intermediary_hostname, to_string(PORT)) < 0) {
        log_file << "Failed to send PING-REQ to intermediary Node " << intermediary_node_id << " for target Node " << target_node_id << endl;
        return -1;
    }
    log_file << "Sent PING-REQ to intermediary Node " << intermediary_node_id << " to ping target Node " << target_node_id << endl;
    return 0;
}

int Node::send_ack(string hostname) { 
    UDP_Sender UDP;
    string message = "ACK" + to_string(_node_id);
    if (UDP.UDP_send(message, hostname, to_string(PORT)) < 0) {
        return -1;
    };
    log_file << "Sent ACK to host: " << hostname << endl;
    return 0;
}

int Node::send_leave(string hostname) { 
    UDP_Sender UDP;
    string message = "LEAVE" + to_string(_node_id); 
    if (UDP.UDP_send(message, hostname, to_string(PORT)) < 0) {
        return -1;
    };
    log_file << "Sent LEAVE to host:" << hostname << endl;
    return 0;
}

bool Node::is_ack_received(int node_id) {
    std::lock_guard<std::mutex> lock(queue_mutex);
    while (!message_queue.empty()) {
        string message = message_queue.front();
        message_queue.pop();
        if (message.find("ACK" + std::to_string(node_id)) != string::npos) {
            return true;
        }
    }
    return false;
}

void Node::add_node_to_live_nodes(int node_id, const std::string& hostname) {
    long current_time = get_current_timestamp();
    std::lock_guard<std::mutex> lock(live_nodes_mutex);
    live_nodes.push_back(MembershipListEntry(node_id, current_time, hostname, _port));
    std::lock_guard<std::mutex> unlock(live_nodes_mutex);
    log_file << "Node " << node_id << " added to live_nodes at timestamp " << current_time << endl;
}

void Node::mark_node_failed(int failed_node_id) {
    std::lock_guard<std::mutex> lock(live_nodes_mutex);
    // Remove from live_nodes
    live_nodes.erase(
        std::remove_if(live_nodes.begin(), live_nodes.end(),
            [failed_node_id](const MembershipListEntry& entry) {
                return entry.node_id == failed_node_id;
            }),
        live_nodes.end()
    );
    std::lock_guard<std::mutex> unlock(live_nodes_mutex);
    // Remove from suspected_nodes
    suspected_nodes.erase(failed_node_id);
    log_file << "Node: " << _node_id << " marking Node " << failed_node_id << " as failed and removing it from membership lists." << endl;
}

bool Node::is_node_alive(int node_id) {
    for (const auto& node : live_nodes) {
        if (node.node_id == node_id) {
            return true;
        }
    }
    return false;
}

long Node::get_current_timestamp() {
    auto now = std::chrono::system_clock::now();
    auto duration = now - start_time;
    return std::chrono::duration_cast<std::chrono::milliseconds>(duration).count();
}

int Node::select_random_node(int target_node_id) {
    std::vector<int> eligible_nodes;
    for (const auto& member : live_nodes) {
        if (member.node_id != _node_id && member.node_id != target_node_id) {
            eligible_nodes.push_back(member.node_id);
        }
    }

    // If there are no eligible nodes, return an invalid node ID (-1)
    if (eligible_nodes.empty()) {
        return -1;
    }

    // Randomly select one node uniformly from the eligible nodes
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dist(0, eligible_nodes.size() - 1);

    int selected_node = eligible_nodes[dist(gen)];
    return selected_node;
}

//----------------------------------------------------------------//
//----------------------------------------------------------------//
//-------------------------Command Helper-------------------------//
//----------------------------------------------------------------//
//----------------------------------------------------------------//

void Node::list_mem() {
    cout << "Live nodes for Node " << _node_id << ":" << endl;

    if (live_nodes.empty()) {
        cout << "No live nodes in the membership list." << endl;
        return;
    }

    for (const auto& entry : live_nodes) {
        // Convert timestamp to a more readable format if needed (milliseconds)
        cout << "Node ID: " << entry.node_id 
             << ", Hostname: " << entry.hostname 
             << ", Port: " << entry.port 
             << ", Timestamp: " << entry.timestamp << " ms" << endl;
    }
}

void Node::list_self() {
    cout << "Self Node ID: " << _node_id << endl;
}

void Node::leave() {
    log_file << "Node: " << _node_id << " voluntarily leaving the group." << endl;
    // Send LEAVE message to all nodes in the membership list
    for (const auto& member : live_nodes) {
        int target_node_id = member.node_id;  // Access the node ID directly from MembershipListEntry
        const std::string& hostname = member.hostname;  // Access the hostname directly
        if (target_node_id != _node_id) {
            send_leave(hostname);
        }
    }
    std::lock_guard<std::mutex> lock(live_nodes_mutex);
    // Remove all nodes from the live_nodes list
    live_nodes.clear();
    std::lock_guard<std::mutex> unlock(live_nodes_mutex);
    log_file << "Node " << _node_id << " has cleared all live nodes and left the group." << endl;
}

void Node::enable_sus() {
    suspicion_enabled = true;
    cout << "Suspicion mechanism enabled." << endl;
}

void Node::disable_sus() {
    suspicion_enabled = false;
    cout << "Suspicion mechanism disabled." << endl;
}

void Node::status_sus() {
    if (suspicion_enabled) {
        cout << "Suspicion mechanism is ON." << endl;
    } else {
        cout << "Suspicion mechanism is OFF." << endl;
    }
}

void Node::list_sus() {
    if (suspected_nodes.empty()) {
        cout << "No suspected nodes." << endl;
    } else {
        cout << "Suspected nodes:" << endl;
        for (const auto& node : suspected_nodes) {
            cout << "Node ID: " << node.first << " (since " << node.second << " ms)" << endl;
        }
    }
}

void Node::enter_suspicion(int node_id) {
    cout << "Node " << node_id << " is suspected of failure!" << endl;
    suspected_nodes[node_id] = get_current_timestamp();
}

//----------------------------------------------------------------//
//----------------------------------------------------------------//
//-------------------------Main CLI Loop--------------------------//
//----------------------------------------------------------------//
//----------------------------------------------------------------//
void Node::command_loop() {
    string command;
    bool joined = false;

    while (true) {
        cout << "Enter command: ";
        getline(cin, command);

        if (command == "list_mem") {
            list_mem();
        } else if (command == "list_self") {
            list_self();
        } else if (command == "join") {
            if (!joined) {
                if (join() == 0) {
                    cout << "Successfully joined the group." << endl;
                    joined = true;
                    // Start the ping-ack loop in a separate thread after a successful join
                    std::thread ping_ack_thread(&Node::ping_ack_loop, this);
                    ping_ack_thread.detach();
                } else {
                    cout << "Failed to join the group." << endl;
                }
            } else {
                cout << "Already joined the group." << endl;
            }
        } else if (command == "leave") {
            leave();
            joined = false;
        } else if (command == "enable_sus") {
            enable_sus();
        } else if (command == "disable_sus") {
            disable_sus();
        } else if (command == "status_sus") {
            status_sus();
        } else if (command == "list_sus") {
            list_sus();
        } else if (command == "exit") {
            break;
        } else {
            cout << "Unknown command. Please try again." << endl;
        }
    }
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: ./node <node_id>" << std::endl;
        return -1;
    }

    int node_id = std::atoi(argv[1]);
    if (node_id < 1 || node_id > 10) {
        std::cerr << "Error: Node ID must be between 1 and 10." << std::endl;
        return -1;
    }

    log_file.open("node" + std::to_string(node_id) + ".log", std::ios::trunc);
    if (!log_file.is_open()) {
        std::cerr << "Error: Unable to open log file." << std::endl;
        return 1;
    }

    Node node(node_id, PORT);

    // Start the listener thread
    std::thread listener_thread(&Node::listen, &node);
    listener_thread.detach();

    // Start command loop to accept user commands
    node.command_loop();

    return 0;
}