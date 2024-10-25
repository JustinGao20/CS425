#include "TCP_server.h"
#include <unistd.h>
#include <fstream>
#include <cstring>

TCP_Server::TCP_Server(int port) {
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == 0) {
        perror("Socket failed");
        exit(EXIT_FAILURE);
    }

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;  // Bind to all available network interfaces
    address.sin_port = htons(port);  // Set port

    // Bind the server to the given port
    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("Bind failed");
        exit(EXIT_FAILURE);
    }

    // Start listening for incoming connections
    if (listen(server_fd, 3) < 0) {
        perror("Listen failed");
        exit(EXIT_FAILURE);
    }
}

void TCP_Server::start() {
    std::cout << "TCP Server started, waiting for connections..." << std::endl;

    // Main loop to accept incoming connections
    while (running) {
        new_socket = accept(server_fd, (struct sockaddr *)&address, (socklen_t*)&addrlen);
        if (new_socket < 0) {
            if (!running) {
                std::cout << "Server is shutting down." << std::endl;
                break;
            }
            perror("Accept failed");
            continue;
        }
        
        std::cout << "New client connected." << std::endl;

        // Handle each client in a separate thread
        std::thread client_thread(&TCP_Server::handle_client, this, new_socket);
        client_thread.detach();  // Detach thread to handle multiple clients
    }
}

int TCP_Server::handle_client(int client_socket) {
    char buffer[1024] = {0};

    // First, receive the file name (with "FILENAME" prefix)
    int bytes_read = read(client_socket, buffer, sizeof(buffer));
    if (bytes_read <= 0) {
        std::cerr << "Error reading from client socket" << std::endl;
        close(client_socket);
        return -1;
    }

    std::string request(buffer, bytes_read);
    
    if (request.find("CHECK") == 0) {
        // Handle file existence check
        std::string filename = request.substr(6);  // Extract the filename from the request
        if (file_exists(filename)) {
            std::string response = "EXISTS";
            send(client_socket, response.c_str(), response.size(), 0);
        } else {
            std::string response = "NOT_FOUND";
            send(client_socket, response.c_str(), response.size(), 0);
        }
    } else if (request.find("FILENAME") == 0) {
        // Extract the filename from the request
        std::string filename = request.substr(9);  // Extract the filename after "FILENAME "
        filename = filename.substr(0, filename.find('\n'));  // Trim any extra newlines
        std::cout << "Receiving file: " << filename << std::endl;

        // Open the file for writing
        std::ofstream output_file(filename, std::ios::binary);
        if (!output_file.is_open()) {
            std::cerr << "Error opening file for writing: " << filename << std::endl;
            close(client_socket);
            return -1;
        }

        // Now receive the file data from the client
        while ((bytes_read = read(client_socket, buffer, sizeof(buffer))) > 0) {
            output_file.write(buffer, bytes_read);  // Write data to the file
        }

        if (bytes_read < 0) {
            std::cerr << "Error reading file content from client socket" << std::endl;
            return -1;
        } else {
            std::cout << "File transfer complete: " << filename << std::endl;
        }

        output_file.close();  // Close the file after writing
    } else {
        std::cerr << "Unknown request received" << std::endl;
    }

    close(client_socket);  // Close the client connection
    return 0;
}

bool TCP_Server::file_exists(const std::string& filename) {
    std::ifstream file(filename);
    return file.good();
}

void TCP_Server::stop() {
    running = false;
    close(server_fd);  // Close the server socket
    std::cout << "Server stopped." << std::endl;
}
