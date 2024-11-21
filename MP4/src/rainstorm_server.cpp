#include "rainstorm_server.h"
#include <unistd.h>
#include <cstring>
#include <sys/stat.h>
#include <sys/types.h>

RainStormServer::RainStormServer(int port, const std::string& directory, std::ofstream& log_file)
    : port(port), _log_file(log_file), directory(directory) {
    // Check if the directory exists
    struct stat st;
    if (stat(directory.c_str(), &st) != 0) {
        // Directory does not exist; create it
        if (mkdir(directory.c_str(), 0777) != 0) {
            perror("Failed to create directory");
            exit(EXIT_FAILURE);
        }
        _log_file << "Directory created: " << directory << std::endl;
    } else if (!S_ISDIR(st.st_mode)) {
        // Path exists but is not a directory
        _log_file << "Error: Path exists and is not a directory: " << directory << std::endl;
        exit(EXIT_FAILURE);
    }

    // Set up the server
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("Socket creation failed");
        exit(EXIT_FAILURE);
    }

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(port);

    if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
        perror("Bind failed");
        exit(EXIT_FAILURE);
    }

    if (listen(server_fd, 5) < 0) {
        perror("Listen failed");
        exit(EXIT_FAILURE);
    }
}

RainStormServer::~RainStormServer() {
    close(server_fd);
}

void RainStormServer::start() {
    _log_file << "RainStorm Server started." << std::endl;

    while (true) {
        int client_socket = accept(server_fd, (struct sockaddr*)&address, (socklen_t*)&addrlen);
        if (client_socket < 0) {
            perror("Accept failed");
            continue;
        }

        std::thread(&RainStormServer::handle_client, this, client_socket).detach();
    }
}

void RainStormServer::handle_client(int client_socket) {
    char buffer[1024];
    int bytes_read = read(client_socket, buffer, sizeof(buffer) - 1);
    if (bytes_read <= 0) {
        close(client_socket);
        return;
    }
    buffer[bytes_read] = '\0';

    std::string command(buffer);
    _log_file << "Received command: " << command << std::endl;

    if (command.rfind("RAINSTORM_FILE", 0) == 0) {
        size_t filename_pos = command.find(' ') + 1;
        size_t size_pos = command.find("SIZE ") + 5;
        std::string filename = command.substr(filename_pos, size_pos - filename_pos - 6);
        size_t filesize = std::stoul(command.substr(size_pos));
        receive_file(client_socket, directory + "/" + filename, filesize);
    } else {
        _log_file << "Unknown command received." << std::endl;
    }

    close(client_socket);
}

void RainStormServer::receive_file(int client_socket, const std::string& filename, size_t filesize) {
    std::ofstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        _log_file << "Failed to open file for writing: " << filename << std::endl;
        send_ack(client_socket, "ERROR");
        return;
    }

    char buffer[4096];
    size_t total_received = 0;

    while (total_received < filesize) {
        int bytes_received = read(client_socket, buffer, sizeof(buffer));
        if (bytes_received <= 0) {
            _log_file << "Error receiving file content." << std::endl;
            file.close();
            send_ack(client_socket, "ERROR");
            return;
        }

        file.write(buffer, bytes_received);
        total_received += bytes_received;
    }

    file.close();
    send_ack(client_socket, "FILE_RECEIVED");
    _log_file << "File received and saved: " << filename << std::endl;
}

void RainStormServer::send_ack(int client_socket, const std::string& message) {
    send(client_socket, message.c_str(), message.size(), 0);
}
