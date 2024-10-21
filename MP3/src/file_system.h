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

using namespace std;

class file_system {
public:
    file_system();

    // Add a server to the ring
    void add_server(string host_name);

    // delete a server from the ring
    void delete_server(string host_name);

    // // Replace the hash_function in Server class
    int hash_function(const string& key);

private:
    //
    unordered_map<int, string> servers; // Map of hash values to servers
    unsigned int RING_SIZE = 1 << 10; // Example ring size (0 to 65535)
    const int REPLICATION_FACTOR = 3; // Number of replicas
};

#endif // FILE_SYSTEM_H