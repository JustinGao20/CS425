#ifndef TCP_SERVER_H
#define TCP_SERVER_H

#include <iostream>
#include <map>
#include <thread>
#include <netinet/in.h>
#include <sys/stat.h>  // For creating directories
#include <sys/types.h> // For directory operations
#include <shared_mutex>
#include <mutex>

class TCP_Server {
public:
    TCP_Server(int port, std::ofstream& log_file);
    void start(); // Starts the server
    void stop();  // Stops the server

private:
    std::map<std::string, std::shared_mutex> file_mutexes;
    std::ofstream& _log_file;
    const std::string directory = "HyDFS"; // Directory where files will be stored
    int server_fd, new_socket;
    struct sockaddr_in address;
    int addrlen = sizeof(address);
    bool running = true;  // Control variable to gracefully stop the server

    // Function to handle individual client connections
    int handle_client(int client_socket);
    bool file_exists(const std::string& filename);
};

#endif // TCP_SERVER_H
