#ifndef TCP_SERVER_H
#define TCP_SERVER_H

#include <iostream>
#include <map>
#include <vector>
#include <unordered_map>
#include <thread>
#include <netinet/in.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <shared_mutex>
#include <mutex>

class file_system;

class TCP_Server {
public:
    TCP_Server(int port, std::ofstream& log_file, file_system* fs);

    ~TCP_Server();

    void start(); // Starts the server

    void stop();  // Stops the server

    std::vector<std::pair<int, std::string>> get_ordered_file_portions(const std::string& filename);

    void clear_ordered_portions(const std::string& filename);

private:
    std::ofstream& _log_file;
    file_system* _file_system;
    std::map<std::string, std::shared_mutex> file_mutexes;
    std::map<std::string, std::vector<std::pair<int, std::string>>> ordered_file_portions;
    const std::string directory = "HyDFS";
    int server_fd, new_socket;
    struct sockaddr_in address;
    int addrlen = sizeof(address);
    bool running = true;

    // Function to handle individual client connections
    int handle_client(int client_socket);
    bool file_exists(const std::string& filename);
};

#endif // TCP_SERVER_H
