#include "file_system.h"
#include "TCP_server.h"
#include "TCP_client.h"
#include "node.h" 

using namespace std;

file_system::file_system(Node* node, int node_id, std::ofstream& log_file) : 
    _node(node), 
    _node_id(node_id),
    _log_file(log_file) {
    int port = 8080 + _node_id;
    auto server = new TCP_Server(port, _log_file);
    std::thread server_thread(&TCP_Server::start, server);
    server_thread.detach();
}

// Add a server to the ring
void file_system::add_server(string host_name, int node_id) {
    int new_hash = hash_function(host_name);
    servers[new_hash] = std::make_pair(host_name, node_id);
    _log_file << "Server " << servers[new_hash].second << " added with hash: " << new_hash << std::endl;
}

// Remove a server from the ring
void file_system::delete_server(string host_name) {
    int hash_value = hash_function(host_name);
    _log_file << "delete server: " << servers[hash_value].second << endl; 
    servers.erase(hash_value);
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
        if (node_id == _node_id) {
            // place holder

            ////////////////////////////////////////////////////////////////
            continue;
        }
        int port = 8080 + node_id;
        TCP_Client* client = new TCP_Client(hostname, port, _log_file);
        if (client->check_file_exists(HyDFSfilename) < 0) {
            // File already exists
            _log_file << "File " << HyDFSfilename << " already exists on server: " << server_hash << endl;
            delete client;
            return -1;
        }
    }
    for (const int& server_hash : successors) {
        string hostname = servers[server_hash].first;
        int node_id = servers[server_hash].second;
        if (node_id == _node_id) {
            // place holder

            ////////////////////////////////////////////////////////////////
            continue;
        }
        int port = 8080 + node_id;
        TCP_Client* client = new TCP_Client(hostname, port, _log_file);
        // Send the file to each successor server
        if (client->send_file(localfilename, HyDFSfilename) < 0) {
            _log_file << "Failed to send file " << HyDFSfilename << " to server: " << server_hash << endl;
        } else {
            _log_file << "File " << HyDFSfilename << " successfully sent to server: " << server_hash << endl;
        }
        delete client;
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
        if (node_id == _node_id) {
            // place holder

            ////////////////////////////////////////////////////////////////
            continue;
        }
        int port = 8080 + node_id;
        // Request the file from the successor node via TCP
        TCP_Client client(hostname, port, _log_file);
        if (client.get_file(HyDFSfilename, localfilename) == 0) {
            _log_file << "File " << HyDFSfilename << " retrieved from server: " << server_hash << std::endl;
            return 0;
        }
    }
    _log_file << "File " << HyDFSfilename << " not found on any replica servers." << std::endl;
    return -1;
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
        if (node_id == _node_id) {
            // place holder

            ////////////////////////////////////////////////////////////////
            continue;
        }
        int port = 8080 + node_id;
        // Append the file to the successor node via TCP
        TCP_Client client(hostname, port, _log_file);
        if (client.append_file(append_content, HyDFSfilename)) {
            _log_file << "Appended to file " << HyDFSfilename << " on server: " << server_hash << std::endl;
        } else {
            std::cerr << "Failed to append to file " << HyDFSfilename << " on server: " << server_hash << std::endl;
            all_appended = false;  // Mark failure if any server fails
        }
    }

    if (!all_appended) {
        std::cerr << "Failed to append to all replicas of file " << HyDFSfilename << "." << std::endl;
        return -1;
    }

    return 0;
}
