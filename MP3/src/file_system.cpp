#include "file_system.h"
#include "node.h"

using namespace std;

file_system::file_system(Node* node, int node_id, std::ofstream& log_file) : 
    _node(node), 
    _node_id(node_id),
    _log_file(log_file) {
    int port = 8080 + _node_id;
    server = new TCP_Server(port, _log_file, this);
    std::thread server_thread(&TCP_Server::start, server);
    server_thread.detach();
}

file_system::~file_system() {
    _log_file << "Shutting down file system for node " << _node_id << std::endl;
    if (server) {
        delete server;
        server = nullptr;
    }
}

// Add a server to the ring
void file_system::add_server(string host_name, int node_id) {
    int new_hash = hash_function(host_name);
    servers[new_hash] = std::make_pair(host_name, node_id);
    _log_file << "Server " << servers[new_hash].second << " added with hash: " << new_hash << std::endl;
}

// Remove a server from the ring
void file_system::delete_server(string failed_server_host_name) {
    int failed_server_hash = hash_function(failed_server_host_name);

    _log_file << "Deleting server with hostname: " << failed_server_host_name << " and hash: " << failed_server_hash << endl;

    // Check if the server exists before deleting
    auto failed_server_it = servers.find(failed_server_hash);
    if (failed_server_it == servers.end()) {
        _log_file << "Server with hostname " << failed_server_host_name << " not found in the ring." << endl;
        return;
    }

    int failed_server_node_id = failed_server_it->second.second;
    // Identify files that need re-replication
    std::vector<std::string> files_to_replicate;

    for (const auto& entry : std::filesystem::directory_iterator(directory)) {
        if (!entry.is_regular_file()) {
            continue;
        }

        std::string filename = entry.path().filename().string();
        int file_hash = hash_function(filename);
        std::vector<int> successors = get_successor_servers(file_hash);

        // Check if the failed server was a replica for this file
        for (const int& server_hash : successors) {
            if (server_hash == failed_server_hash) {
                files_to_replicate.push_back(filename);
                break; // No need to check further successors for this file
            }
        }
    }

    // Remove the server from the ring
    servers.erase(failed_server_it);
    _log_file << "Server " << failed_server_node_id << " deleted from the ring." << endl;

    // Re-replicate files
    for (const auto& filename : files_to_replicate) {
        int file_hash = hash_function(filename);
        std::vector<int> successors = get_successor_servers(file_hash);
        
        // Identify new set of replicas after deletion
        std::vector<std::pair<std::string, int>> current_replicas;
        for (const int& server_hash : successors) {
            auto server_it = servers.find(server_hash);
            if (server_it != servers.end()) {
                std::string hostname = server_it->second.first;
                int node_id = server_it->second.second;
                // Check if this server already holds the file
                if (node_id == _node_id && std::filesystem::exists(directory + "/" + filename)) {
                    current_replicas.emplace_back(hostname, node_id);
                } else {
                    int port = 8080 + node_id;
                    TCP_Client client(hostname, port, _log_file);
                    if (client.check_file_exists(filename) < 0) {
                        current_replicas.emplace_back(hostname, node_id);
                    }
                }

                if (current_replicas.size() >= static_cast<std::size_t>(REPLICATION_FACTOR)) {
                    break; // Stop if we already have enough replicas
                }
            }
        }

        // Re-replicate the file if not enough replicas are found
        if (current_replicas.size() < static_cast<std::size_t>(REPLICATION_FACTOR)) {
            for (const int& server_hash : successors) {
                auto server_it = servers.find(server_hash);
                if (server_it == servers.end()) continue;

                std::string target_hostname = server_it->second.first;
                int target_node_id = server_it->second.second;

                // Skip if this server already has the file
                if (std::find_if(current_replicas.begin(), current_replicas.end(),
                                 [target_node_id](const auto& pair) { return pair.second == target_node_id; }) != current_replicas.end()) {
                    continue;
                }

                // Perform re-replication
                _log_file << "Re-replicating file " << filename << " to server " << target_hostname << std::endl;

                if (!current_replicas.empty()) {
                    for (auto source_replica : current_replicas) {
                        if (source_replica.second == _node_id) {
                            // Local to remote re-replication
                            TCP_Client* client = new TCP_Client(target_hostname, 8080 + target_node_id, _log_file);
                            if (client->send_file(directory + "/" + filename, filename) < 0) {
                                _log_file << "Re-replication of file " << filename << " to " << target_hostname << " failed." << std::endl;
                            } else {
                                _log_file << "Re-replication of file " << filename << " to " << target_hostname << " completed." << std::endl;
                            }
                            delete client;
                        } 
                    }
                }
            }
        }
    }
}

int file_system::hash_function(const string& key) {
    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256(reinterpret_cast<const unsigned char*>(key.c_str()), key.size(), hash);

    // Convert first 4 bytes of hash to uint
    int hash_value = 0;
    memcpy(&hash_value, hash, sizeof(int));

    return hash_value % RING_SIZE;
}

// Find the successor servers for a given hash ID
vector<int> file_system::get_successor_servers(int hash_value) const {
    vector<int> successors;

    // Check if the servers map is empty
    if (servers.empty()) {
        return successors;
    }

    // Find the first server whose hash_value is greater than or equal to the given hash_value
    auto it = servers.lower_bound(hash_value);

    // Wrap around if necessary
    if (it == servers.end()) {
        it = servers.begin();
    }

    // Determine the number of replicas to collect
    int replicas_to_collect = std::min(REPLICATION_FACTOR, static_cast<int>(servers.size()));

    // Collect the required number of successor servers' hashed IDs
    for (int i = 0; i < replicas_to_collect; ++i) {
        successors.push_back(it->first);
        ++it;

        // If the iterator reaches the end, wrap around to the beginning
        if (it == servers.end()) {
            it = servers.begin();
        }
    }

    return successors;
}


// File creation on HyDFS with TCP
int file_system::create_file(const string& localfilename, const string& HyDFSfilename) {
    int hash_value = hash_function(HyDFSfilename);
    vector<int> successors = get_successor_servers(hash_value);

    // Check if the file already exists on any successor server
    for (const int& server_hash : successors) {
        string hostname = servers[server_hash].first;
        int node_id = servers[server_hash].second;

        // Local server
        if (node_id == _node_id) {
            std::string local_file_path = directory + "/" + HyDFSfilename;
            if (std::filesystem::exists(local_file_path)) {
                _log_file << "File " << HyDFSfilename << " already exists locally on this server." << std::endl;
                return -1;
            } else {
                _log_file << "Creating file " << HyDFSfilename << " locally on this server." << std::endl;
                // Copy content from localfilename to the new file
                std::ifstream src(localfilename, std::ios::binary);
                std::ofstream dest(local_file_path, std::ios::binary);
                if (!src.is_open()) {
                    _log_file << "Failed to open source file " << localfilename << " for reading." << std::endl;
                    return -1;
                }
                if (!dest.is_open()) {
                    _log_file << "Failed to create destination file " << HyDFSfilename << " locally." << std::endl;
                    return -1;
                }
                dest << src.rdbuf();
                src.close();
                dest.close();
                _log_file << "File " << HyDFSfilename << " created locally and copied content from " << localfilename << "." << std::endl;
                continue;
            }
        }

        // Remote server
        int port = 8080 + node_id;
        TCP_Client* client = new TCP_Client(hostname, port, _log_file);
        if (client->check_file_exists(HyDFSfilename) < 0) {
            // File already exists
            _log_file << "File " << HyDFSfilename << " already exists on server: " << server_hash << endl;
            delete client;
            return -1;
        }
        delete client;
    }
    for (const int& server_hash : successors) {
        string hostname = servers[server_hash].first;
        int node_id = servers[server_hash].second;

        // Local server
        if (node_id == _node_id) {
            continue;
        }
            
        // Remote server
        int port = 8080 + node_id;
        TCP_Client* client = new TCP_Client(hostname, port, _log_file);
        // Send the file to each successor server
        if (client->send_file(localfilename, HyDFSfilename) < 0) {
            _log_file << "Failed to send file " << HyDFSfilename << " to server: " << server_hash << endl;
            delete client;
            return -1;
        } else {
            _log_file << "File " << HyDFSfilename << " successfully sent to server: " << server_hash << endl;
            delete client;
        }
    }
    return 0;
}

// File retrieval from HyDFS via TCP
int file_system::get_file(const std::string& HyDFSfilename, const std::string& localfilename) {
    int hash_value = hash_function(HyDFSfilename);
    vector<int> successors = get_successor_servers(hash_value);

    for (const int& server_hash : successors) {
        string hostname = servers[server_hash].first;
        int node_id = servers[server_hash].second;

        // Local server
        if (node_id == _node_id) {
            // Check if the file exists locally
            std::string local_file_path = directory + "/" + HyDFSfilename;
            if (std::filesystem::exists(local_file_path)) {
                _log_file << "File " << HyDFSfilename << " found locally. Copying to " << localfilename << std::endl;
                std::ifstream src(local_file_path, std::ios::binary);
                if (!src.is_open()) {
                    _log_file << "Failed to open local file " << HyDFSfilename << " for reading." << std::endl;
                    return -1;
                }
                std::ofstream dest(localfilename, std::ios::binary);
                if (!dest.is_open()) {
                    _log_file << "Failed to create destination file " << localfilename << " for writing." << std::endl;
                    src.close();
                    return -1;
                }
                dest << src.rdbuf();
                src.close();
                dest.close();
                std::cout << "File " << HyDFSfilename << " retrieved from server: " << node_id << std::endl;
                return 0;
            } else {
                std::cout << "File " << HyDFSfilename << " not found locally on this server." << std::endl;
            }
            continue;
        }

        // Remote server
        int port = 8080 + node_id;
        // Request the file from the successor node via TCP
        TCP_Client* client = new TCP_Client(hostname, port, _log_file);
        if (client->get_file(HyDFSfilename, localfilename) < 0) {
            delete client;
            continue;
        } else {
            std::cout << "File " << HyDFSfilename << " retrieved from server: " << node_id << std::endl;
            delete client;
            return 0;
        }
    }
    std::cout << "File " << HyDFSfilename << " not found on any replica servers." << std::endl;
    return -1;
}


int file_system::getfromreplica(int VMid, const std::string& HyDFSfilename, const std::string& localfilename) {
    // Standard port for communication
    int port = 8080 + VMid;  // or an appropriate port if VMaddress uses a specific node ID or standard port
    std::string VMaddress = full_membership_list[VMid];
    // Instantiate a client to connect to the specified VM
    TCP_Client client(VMaddress, port, _log_file);

    // Send a GET request for the specified file
    _log_file << "Requesting file " << HyDFSfilename << " from replica at " << VMaddress << std::endl;
    if (client.get_file(HyDFSfilename, localfilename) < 0) {
        _log_file << "Failed to retrieve file " << HyDFSfilename << " from replica " << VMaddress << std::endl;
        return -1;
    }

    _log_file << "File " << HyDFSfilename << " successfully retrieved from replica " << VMaddress << " and saved as " << localfilename << std::endl;
    return 0;
}

// Append to a file on HyDFS via TCP
int file_system::append_file(const std::string& localfilename, const std::string& HyDFSfilename) {
    int hash_value = hash_function(HyDFSfilename);
    vector<int> successors = get_successor_servers(hash_value);

    std::ifstream local_file(localfilename, std::ios::binary);
    if (!local_file.is_open()) {
        std::cerr << "Failed to open local file: " << localfilename << std::endl;
        return -1;
    }

    std::stringstream buffer;
    buffer << local_file.rdbuf();
    std::string append_content = buffer.str();
    local_file.close();

    bool all_appended = true;

    for (const int& server_hash : successors) {
        string hostname = servers[server_hash].first;
        int node_id = servers[server_hash].second;

        // Local server
        if (node_id == _node_id) {
            std::string local_file_path = directory + "/" + HyDFSfilename;

            // Check if the file exists locally
            if (!std::filesystem::exists(local_file_path)) {
                _log_file << "File " << HyDFSfilename << " not found locally for appending." << std::endl;
                all_appended = false;
                continue;
            }

            // Open the file in append mode
            std::ofstream dest_file(local_file_path, std::ios::binary | std::ios::app);
            if (!dest_file.is_open()) {
                _log_file << "Failed to open file " << HyDFSfilename << " for appending locally." << std::endl;
                all_appended = false;
                continue;
            }

            // Append the content from localfilename to the file in HyDFS
            dest_file << append_content;
            dest_file.close();

            _log_file << "Appended content to local file " << HyDFSfilename << " successfully." << std::endl;
            continue;
        }

        // Remote server
        int port = 8080 + node_id;
        // Append the file to the successor node via TCP
        TCP_Client* client = new TCP_Client(hostname, port, _log_file);
        if (client->append_file(append_content, HyDFSfilename) < 0) {
            std::cerr << "Failed to append to file " << HyDFSfilename << " on server: " << server_hash << std::endl;
            all_appended = false;  // Mark failure if any server fails
        } else {
            _log_file << "Appended to file " << HyDFSfilename << " on server: " << server_hash << std::endl;
        }
        delete client;
    }

    if (!all_appended) {
        std::cerr << "Failed to append to all replicas of file " << HyDFSfilename << "." << std::endl;
        return -1;
    }

    return 0;
}


// Function to list all machines where HyDFSfilename is stored
int file_system::ls(const std::string& HyDFSfilename) {
    int hash_value = hash_function(HyDFSfilename);
    std::vector<int> successors = get_successor_servers(hash_value);

    std::vector<std::pair<std::string, int>> storage_locations;  // To store VM addresses and IDs

    for (const int& server_hash : successors) {
        auto server_info = servers[server_hash];
        std::string hostname = server_info.first;
        int node_id = server_info.second;
        int port = 8080 + node_id;

        // Local server
        if (node_id == _node_id) {
            std::string local_file_path = directory + "/" + HyDFSfilename;
            if (std::filesystem::exists(local_file_path)) {
                _log_file << "File " << HyDFSfilename << " exists locally on this server." << std::endl;
                storage_locations.emplace_back(hostname, node_id);  // Add local machine details to the list
            } else {
                _log_file << "File " << HyDFSfilename << " not found locally on this server." << std::endl;
            }
            continue;
        }

        // Remote server
        TCP_Client* client = new TCP_Client(hostname, port, _log_file);
        if (client->check_file_exists(HyDFSfilename) < 0) {
            // If the file exists, add the server to the storage locations list
            storage_locations.emplace_back(hostname, node_id);
        }
        delete client;
    }

    // Output the results
    if (storage_locations.empty()) {
        std::cout << "File " << HyDFSfilename << " not found on any server." << std::endl;
        return -1;
    }

    std::cout << "File " << HyDFSfilename << " is stored on the following machines:" << std::endl;
    for (const auto& location : storage_locations) {
        std::cout << "VM Address: " << location.first << ", VM ID: " << location.second << std::endl;
    }

    return 0;
}

// Function to list all files on this machine along with their IDs
int file_system::store() {
    // Display the current VM's ID on the ring
    std::cout << "VM ID on ring: " << hash_function(std::to_string(_node_id)) << std::endl;
    std::cout << "Files currently stored on this machine:" << std::endl;

    // Check if the HyDFS directory exists
    if (!std::filesystem::exists(directory) || !std::filesystem::is_directory(directory)) {
        std::cerr << "Directory " << directory << " does not exist or is not accessible." << std::endl;
        return -1;
    }

    // Iterate through files in the HyDFS directory
    for (const auto& entry : std::filesystem::directory_iterator(directory)) {
        if (entry.is_regular_file()) {
            std::string filename = entry.path().filename().string();
            int file_id = hash_function(filename);

            // Print the file's name and its ID on the ring
            std::cout << "File: " << filename << ", ID on ring: " << file_id << std::endl;
        }
    }

    return 0;
}

// List all nodes in the membership list with their ring IDs, sorted by ring ID
int file_system::list_mem_ids() {
    // Vector to store each node with its calculated ring ID
    vector<pair<int, pair<string, int>>> nodes;

    for (const auto& server : servers) {
        int ring_id = hash_function(server.second.first);  // Hash the host name for ring ID
        nodes.push_back({ring_id, server.second});  // Store ring ID and server info
    }

    // Sort nodes by ring ID
    sort(nodes.begin(), nodes.end(), [](const auto& a, const auto& b) {
        return a.first < b.first;
    });

    // Output the list of members with their ring IDs
    std::cout << "Membership list with ring IDs (sorted by ring ID):" << std::endl;
    for (const auto& node : nodes) {
        std::cout << "Host Name: " << node.second.first
                  << ", Node ID: " << node.second.second
                  << ", Ring ID: " << node.first << std::endl;
    }

    return 0;
}

int file_system::multiappend(const std::string& HyDFSfilename, const std::vector<int>& vm_ids, const std::vector<std::string>& localfilenames) {
    if (vm_ids.size() != localfilenames.size()) {
        std::cerr << "Mismatch in number of VMs and local files provided for multiappend." << std::endl;
        return -1;
    }

    int hash_value = hash_function(HyDFSfilename);
    vector<int> successors = get_successor_servers(hash_value);
    std::vector<std::thread> append_threads;

    // Launch append operations for each VM in parallel with an order identifier
    for (size_t i = 0; i < vm_ids.size(); ++i) {
        int vm_id = vm_ids[i];
        std::string localfilename = localfilenames[i];

        append_threads.emplace_back([=, order=i]() {
            std::string hostname = full_membership_list[vm_id];
            int port = 8080 + vm_id;
            TCP_Client* client = new TCP_Client(hostname, port, _log_file);
            
            // Append operation with order
            if (client->multi_append(localfilename, HyDFSfilename, order) < 0) {
                _log_file << "Failed to append " << localfilename << " to " << HyDFSfilename << " from VM " << vm_id << " with order " << order << std::endl;
            } else {
                _log_file << "Appended " << localfilename << " to " << HyDFSfilename << " from VM " << vm_id << " with order " << order << " successfully." << std::endl;
            }

            delete client;
        });
    }

    // Wait for all threads to complete
    for (auto& t : append_threads) {
        if (t.joinable()) {
            t.join();
        }
    }
    return 0;
}

// int file_system::merge(const std::string& HyDFSfilename) {
//     int hash_value = hash_function(HyDFSfilename);
//     std::vector<int> successors = get_successor_servers(hash_value);
//     std::string merged_file_path = directory + "/" + HyDFSfilename;

//     // Load base content by reading the file
//     std::ifstream input_file(merged_file_path, std::ios::binary);
//     if (!input_file.is_open()) {
//         std::cerr << "Failed to open file for reading: " << merged_file_path << std::endl;
//         return -1;
//     }
//     std::ostringstream base_content_stream;
//     base_content_stream << input_file.rdbuf();
//     std::string base_content = base_content_stream.str();
//     input_file.close();

//     // Collect local and remote ordered portions
//     std::vector<std::pair<int, std::string>> all_ordered_portions;
    
//     // Get local ordered portions from TCP_Server
//     if (server) {
//         auto local_portions = server->get_ordered_file_portions(HyDFSfilename);
//         all_ordered_portions.insert(all_ordered_portions.end(), local_portions.begin(), local_portions.end());

//         // Remove portions from base_content that match local ordered portions
//         for (const auto& [order, content] : local_portions) {
//             size_t pos = base_content.find(content);
//             if (pos != std::string::npos) {
//                 base_content.erase(pos, content.size());
//             }
//         }
//     }

//     // Get remote portions from replicas
//     for (const int& server_hash : successors) {

//         auto server_info = servers[server_hash];
//         std::string hostname = server_info.first;
//         int node_id = server_info.second;
//         int port = 8080 + node_id;

//         if (node_id == _node_id) continue;

//         TCP_Client client(hostname, port, _log_file);
//         auto remote_portions = client.get_ordered_file_portions(HyDFSfilename);
//         // Log retrieval from the node
//         _log_file << "Retrieved portions from node: " << node_id << std::endl;

//         // Log each portion's order and content size
//         for (const auto& [order, content] : remote_portions) {
//             _log_file << "Portion order: " << order << ", content size: " << content.size() << std::endl;
//             _log_file << "Content: " << content << std::endl;
//         }
//         all_ordered_portions.insert(all_ordered_portions.end(), remote_portions.begin(), remote_portions.end());
//     }

//     // Sort all portions by order
//     std::sort(all_ordered_portions.begin(), all_ordered_portions.end(),
//               [](const auto& a, const auto& b) { return a.first < b.first; });

//     // Rewrite the modified base content and ordered portions to the file
//     std::ofstream merged_file(merged_file_path, std::ios::binary | std::ios::trunc);
//     if (!merged_file.is_open()) {
//         std::cerr << "Failed to open file for writing: " << merged_file_path << std::endl;
//         return -1;
//     }

//     // Write base content without the multi-appended portions
//     merged_file.write(base_content.c_str(), base_content.size());

//     // Write all ordered portions in sequence
//     for (const auto& [order, content] : all_ordered_portions) {
//         merged_file.write(content.c_str(), content.size());
//     }
//     merged_file.close();

//     // Clear local ordered portions for this file
//     if (server) {
//         server->clear_ordered_portions(HyDFSfilename);
//     }

//     _log_file << "Merged file created successfully at " << merged_file_path << std::endl;

//     // Distribute merged file to successor nodes
//     std::ifstream merged_file_stream(merged_file_path, std::ios::binary);
//     if (!merged_file_stream.is_open()) {
//         std::cerr << "Failed to open merged file for reading: " << merged_file_path << std::endl;
//         return -1;
//     }

//     std::ostringstream merged_content_stream;
//     merged_content_stream << merged_file_stream.rdbuf();
//     std::string merged_content = merged_content_stream.str();
//     merged_file_stream.close();

//     for (const int& server_hash : successors) {
//         auto server_info = servers[server_hash];
//         std::string hostname = server_info.first;
//         int node_id = server_info.second;

//         if (node_id == _node_id) continue;

//         TCP_Client client(hostname, 8080 + node_id, _log_file);
//         _log_file << "Sending merged file to node: " << node_id << std::endl;

//         if (client.send_file_content(HyDFSfilename, merged_content) < 0) {
//             _log_file << "Failed to send merged file to node " << node_id << std::endl;
//         } else {
//             _log_file << "Merged file sent to node " << node_id << " successfully." << std::endl;
//         }
//     }
    
//     return 0;
// }

int file_system::merge(const std::string& HyDFSfilename) {
    int hash_value = hash_function(HyDFSfilename);
    std::vector<int> successors = get_successor_servers(hash_value);

    if (successors.empty()) {
        _log_file << "No successors found for the file. Cannot perform merge." << std::endl;
        return -1;
    }

    // Get the hostname and node ID of the first replica
    auto first_replica_info = servers[successors[0]];
    std::string first_replica_hostname = first_replica_info.first;
    int first_replica_node_id = first_replica_info.second;

    // Get the file content from the first replica
    std::string merged_content;
    TCP_Client first_replica_client(first_replica_hostname, 8080 + first_replica_node_id, _log_file);
    _log_file << "Retrieving merged file content from the first replica: " << first_replica_hostname << std::endl;

    if (first_replica_client.get_file_content(HyDFSfilename, merged_content) < 0) {
        _log_file << "Failed to retrieve merged file content from the first replica." << std::endl;
        return -1;
    }

    // Distribute merged content to other replicas
    for (size_t i = 1; i < successors.size(); ++i) {
        auto replica_info = servers[successors[i]];
        std::string replica_hostname = replica_info.first;
        int replica_node_id = replica_info.second;

        if (replica_node_id == _node_id) continue;  // Skip if this is the current node

        TCP_Client replica_client(replica_hostname, 8080 + replica_node_id, _log_file);
        _log_file << "Sending merged content to replica: " << replica_hostname << std::endl;

        if (replica_client.send_file_content(HyDFSfilename, merged_content) < 0) {
            _log_file << "Failed to send merged file content to node " << replica_node_id << std::endl;
        } else {
            _log_file << "Merged content sent to node " << replica_node_id << " successfully." << std::endl;
        }
    }

    return 0;
}