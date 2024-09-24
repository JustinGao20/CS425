#include "node.h"
#include "UDP_sender.h"

using namespace std;

#define PORT 8080

// Initialize a node with node_id and port 
Node::Node(int node_id, int port) {
    this->_node_id = node_id;
    this->_port = to_string(port);
}

// Main listen loop
int Node::listen() {
    int sockfd;
    char buffer[1024];
    struct sockaddr_in server_addr;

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
    
    cout << "Node: " << _node_id << " listening on port " << PORT << "..." << endl;

    while (true) {
        int n = recvfrom(sockfd, buffer, sizeof(buffer) - 1, 0, nullptr, nullptr);
        if (n < 0) {
            cerr << "Node: " << _node_id << " Error receiving data." << endl;
            return -1;
        }
        buffer[n] = '\0';
        cout << "Node: " << _node_id << " Received data: " << buffer << endl;
    }

    close(sockfd);
    return 0;
}

// For a node to join the membership list
// If it is 1, since 1 is introducer, then by default, it is in the membership list
// If it is not 1, send a join request to Node 1
int Node::join() {
    if (_node_id == 1) {
        long time = get_current_timestamp();
        string hostname = full_membership_list[_node_id];  // Fix hostname access
        live_nodes.push_back(MembershipListEntry(_node_id, time, hostname, _port));
        cout << "Node: " << _node_id << " joined as introducer." << endl;
        return 0;
    } else {
        string message = "JOIN " + to_string(_node_id); 
        UDP_Sender UDP;
        UDP.UDP_send(message, "fa24-cs425-4701.cs.illinois.edu", to_string(PORT));  // Fixed semicolon and port handling
        cout << "Sent join request to Node 1." << endl;

        // Wait for acknowledgment from introducer
        listen();  // Listen for response
    }
    return 0;
}

long Node::get_current_timestamp() {
    using namespace std::chrono;
    auto now = system_clock::now();
    auto duration = now.time_since_epoch();
    return duration_cast<microseconds>(duration).count();
}

int main() {
    Node node(1, PORT);
    node.join();
    return 0;
}

//For a node to response, there are two types of acks
//The fist ask is for the introducer to send back the permission to join the memebership list 
//The second ask is used to response the ping from other nodes
// int ack() {

// }


// int leave() {
    
// }





// void PingAckNode::start() {
//     running = true;
//     listener_thread = thread(&PingAckNode::listen_loop, this);
//     pinger_thread = thread(&PingAckNode::ping_loop, this);
// }

// void PingAckNode::stop() {
//     running = false;
//     if (listener_thread.joinable()) listener_thread.join();
//     if (pinger_thread.joinable()) pinger_thread.join();
// }

// bool PingAckNode::is_node_failed(const string& node) {
//     lock_guard<mutex> lock(mtx);
//     return failed_nodes.find(node) != failed_nodes.end();
// }

// void PingAckNode::ping_loop() {
//     random_device rd;
//     mt19937 gen(rd());

//     while (running) {
//         this_thread::sleep_for(chrono::seconds(1));

//         string target;
//         {
//             lock_guard<mutex> lock(mtx);
//             if (alive_nodes.empty()) continue;

//             // Select a random target from alive nodes
//             vector<string> alive_vector(alive_nodes.begin(), alive_nodes.end());
//             uniform_int_distribution<> dis(0, alive_vector.size() - 1);
//             target = alive_vector[dis(gen)];
//         }

//         send_ping(target);
//     }
// }

// void PingAckNode::send_ping(const string& target) {
//     // Create socket
//     int sock = socket(AF_INET, SOCK_STREAM, 0);
//     if (sock < 0) {
//         cerr << "Node " << node_id << ": Error creating socket to " << target << endl;
//         return;
//     }

//     // Set up target address
//     struct sockaddr_in target_addr;
//     target_addr.sin_family = AF_INET;
//     target_addr.sin_port = htons(port);
//     if (inet_pton(AF_INET, target.c_str(), &target_addr.sin_addr) <= 0) {
//         cerr << "Node " << node_id << ": Invalid address for " << target << endl;
//         close(sock);
//         return;
//     }

//     // Set timeout for the socket
//     struct timeval timeout;
//     timeout.tv_sec = 2; // 2-second timeout
//     timeout.tv_usec = 0;
//     setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (char *)&timeout, sizeof(timeout));

//     // Attempt to connect
//     if (connect(sock, (struct sockaddr*)&target_addr, sizeof(target_addr)) < 0) {
//         cerr << "Node " << node_id << ": Cannot connect to " << target << ". Marking as failed." << endl;
//         mark_failed(target);
//         close(sock);
//         return;
//     }

//     // Send ping message
//     string message = "PING";
//     if (send(sock, message.c_str(), message.size(), 0) < 0) {
//         cerr << "Node " << node_id << ": Error sending PING to " << target << endl;
//         close(sock);
//         return;
//     }

//     // Wait for ACK
//     char buffer[1024];
//     int bytes_received = recv(sock, buffer, sizeof(buffer), 0);
//     if (bytes_received <= 0) {
//         cerr << "Node " << node_id << ": No ACK from " << target << ". Marking as failed." << endl;
//         mark_failed(target);
//     } else {
//         cout << "Node " << node_id << ": Received ACK from " << target << endl;
//     }

//     close(sock);
// }

// void PingAckNode::listen_loop() {
//     int server_sock = socket(AF_INET, SOCK_STREAM, 0);
//     if (server_sock < 0) {
//         cerr << "Node " << node_id << ": Error creating listening socket." << endl;
//         return;
//     }

//     int opt = 1;
//     setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

//     struct sockaddr_in my_addr;
//     my_addr.sin_family = AF_INET;
//     my_addr.sin_port = htons(port);
//     my_addr.sin_addr.s_addr = INADDR_ANY;

//     if (bind(server_sock, (struct sockaddr*)&my_addr, sizeof(my_addr)) < 0) {
//         cerr << "Node " << node_id << ": Error binding socket." << endl;
//         close(server_sock);
//         return;
//     }

//     if (listen(server_sock, 10) < 0) {
//         cerr << "Node " << node_id << ": Error listening on socket." << endl;
//         close(server_sock);
//         return;
//     }

//     while (running) {
//         int client_sock = accept(server_sock, NULL, NULL);
//         if (client_sock >= 0) {
//             thread(&PingAckNode::receive_ping, this, client_sock).detach();
//         }
//     }

//     close(server_sock);
// }

// void PingAckNode::receive_ping(int client_sock) {
//     char buffer[1024];
//     int bytes_received = recv(client_sock, buffer, sizeof(buffer), 0);
//     if (bytes_received > 0) {
//         buffer[bytes_received] = '\0';
//         string message(buffer);
//         if (message == "PING") {
//             // Send ACK
//             string ack = "ACK";
//             send(client_sock, ack.c_str(), ack.size(), 0);
//         }
//     }
//     close(client_sock);
// }

// void PingAckNode::mark_failed(const string& target) {
//     lock_guard<mutex> lock(mtx);
//     failed_nodes.insert(target);
//     alive_nodes.erase(target);
//     cout << "Node " << node_id << ": Node " << target << " marked as failed." << endl;
// }

// #include "PingAckNode.h"
// #include <iostream>
// #include <thread>
// #include <chrono>

// int main(int argc, char* argv[]) {
//     // Check for correct usage
//     if (argc < 3) {
//         cerr << "Usage: ./Node <node_id> <port> <node1> <node2> ..." << endl;
//         return 1;
//     }

//     // Parse command-line arguments
//     string node_id = argv[1];
//     int port = stoi(argv[2]);

//     vector<string> all_nodes;
//     for (int i = 1; i < argc; ++i) {
//         all_nodes.push_back(argv[i]);
//     }

//     // Create and start the PingAckNode
//     PingAckNode node(node_id, all_nodes, port);
//     node.start();

//     // Run indefinitely or for a specific duration
//     this_thread::sleep_for(chrono::minutes(10));

//     // Stop the node
//     node.stop();

//     return 0;
// }