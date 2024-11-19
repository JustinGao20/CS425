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
    
    int getfromreplica(int VMid, const std::string& HyDFSfilename, const std::string& localfilename);

    int append_file(const string& localfilename, const string& HyDFSfilename);

    int store();

    int ls(const std::string& HyDFSfilename);
    
    int list_mem_ids();

    int multiappend(const std::string& HyDFSfilename, const std::vector<int>& vm_ids, const std::vector<std::string>& localfilenames);

    int merge(const std::string& HyDFSfilename);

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
};

#endif // FILE_SYSTEM_H