#ifndef RAINSTORM_SERVER_H
#define RAINSTORM_SERVER_H

#include <iostream>
#include <fstream>
#include <map>
#include <netinet/in.h>
#include <string>
#include <vector>
#include <thread>
#include <mutex>

class RainStormServer {
public:
    RainStormServer(int port, const std::string& directory, std::ofstream& log_file, int node_id);
    ~RainStormServer();

    void start();

private:
    void handle_client(int client_socket);
    void receive_file(int client_socket, const std::string& filename, size_t filesize, const std::string& initial_data);
    void send_ack(int client_socket, const std::string& message);

    int server_fd;
    struct sockaddr_in address;
    int addrlen = sizeof(address);
    int port;
    std::ofstream& _log_file;  // This member should come before 'directory' in the declaration
    std::string directory;
    std::string node_id;
    std::mutex file_mutex;
};

#endif // RAINSTORM_SERVER_H
