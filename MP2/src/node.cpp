#include "node.h"
#include "UDP_sender.h"

using namespace std;

#define PORT 8080

std::queue<std::string> message_queue;  // A queue for storing received messages
std::mutex queue_mutex;                 // Mutex to protect access to the message queue
std::condition_variable queue_cv;       // Condition variable to notify of new messages

// Initialize a node with node_id and port 
Node::Node(int node_id, int port) {
    this->_node_id = node_id;
    this->_port = to_string(port);
    start_time = std::chrono::system_clock::now();
}

int Node::listen() {
    int sockfd;
    struct sockaddr_in server_addr;
    char buffer[1024];

    // Create listener socket for UDP
    sockfd = socket(AF_INET, SOCK_DGRAM, 0);  // Use SOCK_DGRAM for UDP
    if (sockfd < 0) {
        cerr << "Node: " << _node_id << " Error creating listening socket." << endl;
        return -1;
    }

    // Set up listener address
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);

    if (bind(sockfd, (const struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        cerr << "Node: " << _node_id << " Bind failed." << endl;
        close(sockfd);
        return -1;
    }

    // cout << "Node: " << _node_id << " listening on port " << PORT << "..." << endl;

    while (true) {
        int n = recvfrom(sockfd, buffer, sizeof(buffer) - 1, 0, nullptr, nullptr);
        if (n < 0) {
            cerr << "Node: " << _node_id << " Error receiving data." << endl;
            return -1;
        }
        buffer[n] = '\0';
        string received_message(buffer);
        cout << "Node: " << _node_id << " Received data: " << received_message << endl;

        // Check if the node has joined the group
        if (!is_node_alive(_node_id)) {
            // If the node has not joined, skip PING and LEAVE message processing
            // cout << "Node: " << _node_id << " has not joined. Ignoring incoming messages." << endl;
            continue;
        }

        // If it's a PING message, respond with an ACK
        if (received_message.find("PIN") == 0) {
            int sender_node_id = stoi(received_message.substr(3));
            string ack_message = "ACK" + to_string(_node_id);
            string sender_hostname = full_membership_list[sender_node_id];
            send_ack(sender_hostname);
            cout << "Node: " << _node_id << " Sent ACK to Node " << sender_node_id << " (" << sender_hostname << ")" << endl;
            continue;
        }
        // If it's a LEAVE message, remove the node from both live_nodes and suspected_nodes
        else if (received_message.find("LEA") == 0) {
            int leaving_node_id = stoi(received_message.substr(3));  // Extract the node ID from "LEA2"
            {
                std::lock_guard<std::mutex> lock(queue_mutex);
                live_nodes.erase(
                    std::remove_if(live_nodes.begin(), live_nodes.end(),
                        [leaving_node_id](const MembershipListEntry& entry) {
                            return entry.node_id == leaving_node_id;
                        }),
                    live_nodes.end()
                );
                suspected_nodes.erase(leaving_node_id);
            }
            continue;
        }
        {
            std::lock_guard<std::mutex> lock(queue_mutex);
            message_queue.push(received_message);
        }
        queue_cv.notify_one();
    }
    close(sockfd);
    return 0;
}

// For a node to join the membership list
// If it is 1, since 1 is introducer, then by default, it is in the membership list
// If it is not 1, send a join request to Node 1
int Node::join() {
    if (_node_id == 1) {
        // If this node is the introducer (Node 1)
        long time = get_current_timestamp();
        string hostname = full_membership_list[_node_id];  // Access introducer's hostname
        live_nodes.push_back(MembershipListEntry(_node_id, time, hostname, _port));  // Add itself to live nodes
        cout << "Node: " << _node_id << " joined as introducer." << endl;
        return 0;
    } else {
        // If it's not Node 1, send join request (PING) to Node 1 (the introducer) in a loop
        int max_retries = 5;  // Maximum number of retries before giving up (optional)
        int retry_count = 0;
        bool joined = false;

        while (retry_count < max_retries && !joined) {
            // Send PING request to Node 1
            string host = "fa24-cs425-4701.cs.illinois.edu";
            send_ping(host);
            cout << "Node: " << _node_id << " Sending PING to Node 1. Attempt " << retry_count + 1 << endl;

            // Wait for the ACK message from the introducer (Node 1)
            std::unique_lock<std::mutex> lock(queue_mutex);
            if (queue_cv.wait_for(lock, std::chrono::seconds(1), [] { return !message_queue.empty(); })) {
                while (!message_queue.empty()) {
                    string received_message = message_queue.front();
                    message_queue.pop();
                    cout << "Node: " << _node_id << " Processing message: " << received_message << endl;

                    // Check if this is the ACK from the introducer
                    if (received_message.find("ACK1") != string::npos) {
                        cout << "Acknowledgment received from introducer." << endl;

                        // Add Node 1 (introducer) to the live_nodes list
                        long time = get_current_timestamp();
                        string hostname = full_membership_list[1];
                        live_nodes.push_back(MembershipListEntry(1, time, hostname, "8080"));
                        // Add the current node (itself) to the live_nodes list
                        live_nodes.push_back(MembershipListEntry(_node_id, time, full_membership_list[_node_id], _port));
                        cout << "Node: " << _node_id << " successfully joined and added itself to the live nodes list." << endl;

                        // Mark as joined and exit the loop
                        joined = true;
                        return 0;
                    }
                }
            } else {
                // No ACK received, retry
                cout << "Node: " << _node_id << " did not receive ACK from Node 1. Retrying..." << endl;
            }

            retry_count++;
            std::this_thread::sleep_for(std::chrono::seconds(1));  // Wait for 1 second before retrying
        }

        // If no ACK was received after max retries
        if (!joined) {
            cout << "Cannot join the membership list. No ACK from introducer after " << max_retries << " attempts." << endl;
            return -1;
        }
    }
    return -1;
}

// int Node::ping_ack_loop() {
//     //send ping to all vm in full_membership_list
//     for (const auto& member : full_membership_list) {
//         int node_id = member.first;
//         const std::string& hostname = member.second;
//         if (node_id == _node_id) {
//             continue;
//         }
//         cout << "Node: " << _node_id << " Sending PING to Node " << node_id << " (" << hostname << ")" << endl;
//         if (send_ping(hostname) < 0) {
//             cerr << "Node: " << _node_id << " Failed to send PING to Node " << node_id << " (" << hostname << ")" << endl;
//             continue;
//         }
//     }

//     // start the main ping-ack-loop
//     while (true) {
//         // cout << "main ping-ack loop" << endl;
//         cout << get_current_timestamp() << endl;
//     }
// }

int Node::ping_ack_loop() {
    while (true) {
        // Ping all nodes in the membership list
        for (const auto& member : full_membership_list) {
            int node_id = member.first;
            const std::string& hostname = member.second;

            if (node_id == _node_id) {
                continue;
            }

            // Send PING message
            // cout << "Node: " << _node_id << " Sending PING to Node " << node_id << " (" << hostname << ")" << endl;
            if (send_ping(hostname) < 0) {
                cerr << "Node: " << _node_id << " Failed to send PING to Node " << node_id << " (" << hostname << ")" << endl;
                continue;
            }

            // cout << "Waiting for ACK from Node " << node_id << endl;

            // Wait for the ACK or timeout (1 second timeout)
            bool ack_received = false;
            {
                std::unique_lock<std::mutex> lock(queue_mutex);
                ack_received = queue_cv.wait_for(lock, std::chrono::seconds(1), [node_id, this]() {
                    bool found_ack = false;
                    while (!message_queue.empty()) {
                        string message = message_queue.front();
                        message_queue.pop();
                        if (message.find("ACK" + std::to_string(node_id)) != string::npos) {
                            found_ack = true;  // ACK received
                            break;
                        }
                    }
                    return found_ack;
                });
            }

            if (ack_received) {
                // cout << "Node: " << _node_id << " Received ACK from Node " << node_id << endl;
                // If the node was previously removed (i.e., failed), add it back to live_nodes
                if (!is_node_alive(node_id)) {
                    cout << "Node: " << node_id << " rejoined, adding it to live_nodes." << endl;
                    add_node_to_live_nodes(node_id, hostname);
                }
            } else {
                // No ACK received, enter suspicion if enabled
                // cout << "Node: " << _node_id << " No ACK received from Node " << node_id << " within timeout." << endl;

                if (suspicion_enabled) {
                    // cout << "Suspicion enabled. Marking Node " << node_id << " as suspected." << endl;
                    enter_suspicion(node_id);

                    // Wait another round to confirm failure
                    std::this_thread::sleep_for(std::chrono::seconds(2));

                    // Check again if the node responded after suspicion (check for ACK again)
                    if (!is_ack_received(node_id)) {
                        // cout << "Node " << node_id << " confirmed as failed after suspicion." << endl;
                        mark_node_failed(node_id);
                    }
                } else {
                    // If suspicion is disabled, directly mark the node as failed
                    // cout << "Marking Node " << node_id << " as failed." << endl;
                    mark_node_failed(node_id);
                }
            }
        }
        // Sleep briefly before sending the next round of pings
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    return 0;
}

// Command: Print the current live nodes in the membership list
void Node::list_mem() {
    std::lock_guard<std::mutex> lock(queue_mutex);  // Ensure thread-safe access
    cout << "Live nodes for Node " << _node_id << ":" << endl;

    if (live_nodes.empty()) {
        cout << "No live nodes in the membership list." << endl;
        return;
    }

    for (const auto& entry : live_nodes) {
        cout << "Node ID: " << entry.node_id << ", Hostname: " << entry.hostname << ", Port: " << entry.port << endl;
    }
}

// Command: List self ID
void Node::list_self() {
    cout << "Self Node ID: " << _node_id << endl;
}

// Command: Leave the group voluntarily and notify others
void Node::leave() {
    cout << "Node: " << _node_id << " voluntarily leaving the group." << endl;
    
    // Send LEAVE message to all nodes in the membership list
    for (const auto& member : full_membership_list) {
        int target_node_id = member.first;
        const std::string& hostname = member.second;
        
        if (target_node_id != _node_id) {
            send_leave(hostname);  // Notify other nodes
        }
    }

    // Lock mutex to protect access to shared resources
    std::lock_guard<std::mutex> lock(queue_mutex);

    // Remove self from the live_nodes list
    live_nodes.erase(
        std::remove_if(live_nodes.begin(), live_nodes.end(), 
            [this](const MembershipListEntry& entry) { 
                return entry.node_id == _node_id; 
            }), 
        live_nodes.end()
    );
    cout << "Node " << _node_id << " has left the group." << endl;
}

// Command: Enable suspicion mechanism
void Node::enable_sus() {
    suspicion_enabled = true;
    cout << "Suspicion mechanism enabled." << endl;
}

// Command: Disable suspicion mechanism
void Node::disable_sus() {
    suspicion_enabled = false;
    cout << "Suspicion mechanism disabled." << endl;
}

// Command: Status of suspicion mechanism
void Node::status_sus() {
    if (suspicion_enabled) {
        cout << "Suspicion mechanism is ON." << endl;
    } else {
        cout << "Suspicion mechanism is OFF." << endl;
    }
}

// Command: List suspected nodes (optional)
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

// Display suspected node immediately to stdout (mandatory)
void Node::enter_suspicion(int node_id) {
    std::lock_guard<std::mutex> lock(queue_mutex);
    cout << "Node " << node_id << " is suspected of failure!" << endl;
    suspected_nodes[node_id] = get_current_timestamp();
}

// Main CLI Loop to Accept Commands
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

//--------------------------------------------//
//--------------------------------------------//
//-------------------Helper-------------------//
//--------------------------------------------//
//--------------------------------------------//
int Node::send_ping(string hostname) { 
    UDP_Sender UDP;
    string message = "PIN" + to_string(_node_id); 
    if (UDP.UDP_send(message, hostname, to_string(PORT)) < 0) {
        return -1;
    };
    cout << "Sent PING to host:" << hostname << endl;
    return 0;
}

int Node::send_ack(string hostname) { 
    UDP_Sender UDP;
    string message = "ACK" + to_string(_node_id);
    if (UDP.UDP_send(message, hostname, to_string(PORT)) < 0) {
        return -1;
    };
    cout << "Sent ACK to host: " << hostname << endl;
    return 0;
}

int Node::send_leave(string hostname) { 
    UDP_Sender UDP;
    string message = "LEA" + to_string(_node_id); 
    if (UDP.UDP_send(message, hostname, to_string(PORT)) < 0) {
        return -1;
    };
    cout << "Sent LEAVE to host:" << hostname << endl;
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
    std::lock_guard<std::mutex> lock(queue_mutex);
    long time = get_current_timestamp();
    live_nodes.push_back(MembershipListEntry(node_id, time, hostname, _port));
    cout << "Node " << node_id << " added to live_nodes." << endl;
}

void Node::mark_node_failed(int failed_node_id) {
    std::lock_guard<std::mutex> lock(queue_mutex);

    // Remove from live_nodes if present
    live_nodes.erase(
        std::remove_if(live_nodes.begin(), live_nodes.end(),
            [failed_node_id](const MembershipListEntry& entry) {
                return entry.node_id == failed_node_id;
            }),
        live_nodes.end()
    );

    // Remove from suspected_nodes if it was in there
    suspected_nodes.erase(failed_node_id);

    // Log the successful marking of failure
    cout << "Node: " << _node_id << " marking Node " << failed_node_id << " as failed and removing it from membership lists." << endl;
}

bool Node::is_node_alive(int node_id) {
    std::lock_guard<std::mutex> lock(queue_mutex);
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

// main function to launch the node and run commands
int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: ./node <node_id>" << std::endl;
        return 1;
    }

    int node_id = std::atoi(argv[1]);
    if (node_id < 1 || node_id > 10) {
        std::cerr << "Error: Node ID must be between 1 and 10." << std::endl;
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