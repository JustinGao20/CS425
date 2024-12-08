#ifndef RAINSTORM_CLIENT_H
#define RAINSTORM_CLIENT_H

#include <string>
#include <fstream>
#include <netinet/in.h> // For sockaddr_in
#include <iostream>
#include <unordered_map>

class RainStormClient {
private:
    int sockfd;
    struct sockaddr_in server_addr;
    std::ofstream& _log_file;

public:
    RainStormClient(const std::string& hostname, int port, std::ofstream& log_file);
    ~RainStormClient();

    void close_connection();
    int send_rainstorm_file(
        const std::string& hydfs_src_file,
        const std::string& hydfs_dest_filename,
        const std::string& op1, 
        const std::string& x1_param, 
        const std::string& op2, 
        const std::string& x2_param,
        std::unordered_map<std::string, std::unordered_map<std::string, int>>& globalCategoryCounts);
};

#endif // RAINSTORM_CLIENT_H
