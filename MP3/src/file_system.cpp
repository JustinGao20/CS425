#include "file_system.h"

using namespace std;

file_system::file_system() {
    cout << "File system initialized." << endl;
}

// Add a server to the ring
void file_system::add_server(string host_name) {
    // servers[hash_function(host_name)] = host_name;
        // Compute the hash value of the host name
    int new_hash = hash_function(host_name);
    servers[new_hash] = host_name;
    std::cout << "Server " << servers[new_hash] << new_hash << std::endl;
}

// Remove a server from the ring
void file_system::delete_server(string host_name) {
    // uint hash_value = Server::hash_function(server_id);
    // servers.erase(hash_value);
    cout << "delete server" << endl;
}

int file_system::hash_function(const string& key) {
    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256(reinterpret_cast<const unsigned char*>(key.c_str()), key.size(), hash);

    // Convert first 4 bytes of hash to uint
    int hash_value = 0;
    memcpy(&hash_value, hash, sizeof(int));

    return hash_value % RING_SIZE;
}

// Get the list of servers (for membership protocol)
// vector<Server> get_servers() const {
//     vector<Server> server_list;
//         for (const auto& entry : servers) {
//             server_list.push_back(entry.second);
//         }
//     return server_list;
// }

// // Find the successor servers for a given key (filename)
// vector<Server> get_successor_servers(const string& key) const {
//     vector<Server> successors;
//         if (servers.empty()) {
//             return successors;
//         }

//         uint hash_value = Server::hash_function(key);

//         // Find the first server whose hash_value is >= key's hash_value
//         auto it = servers.lower_bound(hash_value);

//         // Wrap around if necessary
//         if (it == servers.end()) {
//             it = servers.begin();
//         }

//         // Collect the next REPLICATION_FACTOR servers
//         for (uint i = 0; i < REPLICATION_FACTOR; ++i) {
//             successors.push_back(it->second);
//             ++it;
//             if (it == servers.end()) {
//                 it = servers.begin();
//             }
//     }

//     return successors;
// }

