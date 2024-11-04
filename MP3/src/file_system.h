#ifndef FILE_SYSTEM_H
#define FILE_SYSTEM_H

#include <iostream>
#include <vector>
#include <unordered_map>
#include <string>
#include <map>
#include <openssl/sha.h>
#include <sstream>
#include <iomanip>
#include <openssl/sha.h>
#include <cstring>
#include <filesystem>
#include "TCP_server.h"
#include "TCP_client.h"

using namespace std;

class Node;

class file_system {
public:
    file_system(Node* node, int node_id, std::ofstream& log_file);

    ~file_system();

    // Add a server to the ring
    void add_server(string host_name, int node_id);

    // delete a server from the ring
    void delete_server(string failed_server_host_name);

    // File operations
    int create_file(const string& localfilename, const string& HyDFSfilename);

    int get_file(const string& HyDFSfilename, const string& localfilename);
    
    int append_file(const string& localfilename, const string& HyDFSfilename);

    int store();

    int ls(const std::string& HyDFSfilename);
    
    int list_mem_ids();

    int multiappend(const std::string& filename, const std::vector<int>& vm_ids, const std::vector<std::string>& localfilenames);
    
private:
    Node* _node;
    int _node_id;
    TCP_Server* server;
    std::ofstream& _log_file;

    //Used to keep track the locations of the servers
    map<int, pair<string, int>> servers; // Map of hash values to servers
    unsigned int RING_SIZE = (1 << 10) - 1; // ring size (0 to 1023)
    const int REPLICATION_FACTOR = 3; // Number of replicas
    const std::string directory = "HyDFS";  // Directory where files are stored

    // Consistent Hashing
    int hash_function(const string& key);

    //Find the successors for Replication
    vector<int> get_successor_servers(int hash_value) const;
};

#endif // FILE_SYSTEM_H