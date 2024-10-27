#include "TCP_server.h"
#include <unistd.h>
#include <fstream>
#include <cstring>

TCP_Server::TCP_Server(int port) {
    // Create the directory if it doesn't exist
    struct stat info;
    if (stat(directory.c_str(), &info) != 0) {
        mkdir(directory.c_str(), 0777);
    }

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
    std::string accumulated_data;
    bool header_parsed = false;
    std::string filename;
    std::streamsize filesize = 0;
    std::streamsize total_bytes_received = 0;

    // Flag for file transfer mode
    bool file_transfer = false;
    std::ofstream output_file;

    while (true) {
        int bytes_read = read(client_socket, buffer, sizeof(buffer));
        if (bytes_read < 0) {
            std::cerr << "Error reading from client socket" << std::endl;
            if (output_file.is_open()) output_file.close();
            close(client_socket);
            return -1;
        } else if (bytes_read == 0) {
            std::cerr << "Client disconnected before file transfer was complete" << std::endl;
            if (output_file.is_open()) output_file.close();
            close(client_socket);
            return -1;
        }

        // Accumulate data read from the socket
        accumulated_data.append(buffer, bytes_read);

        // Step 1: Parse the header if it hasn't been parsed yet
        if (!header_parsed) {
            size_t header_end = accumulated_data.find('\n');
            if (header_end != std::string::npos) {
                // Parse header
                std::string header = accumulated_data.substr(0, header_end);
                accumulated_data.erase(0, header_end + 1); // Remove header from buffer

                if (header.find("CHECK") == 0) {
                    // File existence check
                    filename = header.substr(6);  // Extract the filename from the request
                    std::string full_path = directory + "/" + filename;
                    
                    std::string response;
                    if (file_exists(full_path)) {
                        response = "EXISTS";
                    } else {
                        response = "NOT_FOUND";
                    }
                    send(client_socket, response.c_str(), response.size(), 0);
                    close(client_socket);
                    return 0;  // End the connection after responding
                }
                else if (header.find("FILENAME") == 0) {
                    filename = header.substr(9, header.find(" SIZE") - 9);
                    std::string size_str = header.substr(header.find("SIZE") + 5);
                    filesize = std::stoi(size_str);

                    // Open file for writing
                    std::string full_path = directory + "/" + filename;
                    output_file.open(full_path, std::ios::binary);
                    if (!output_file.is_open()) {
                        std::cerr << "Error opening file for writing: " << full_path << std::endl;
                        close(client_socket);
                        return -1;
                    }
                    header_parsed = true;
                    file_transfer = true;  // Set mode to file transfer
                }
                else if (header.find("GET") == 0) {
                    // Handle file download
                    filename = header.substr(4);  // Extract the filename from the request
                    std::string full_path = directory + "/" + filename;

                    if (!file_exists(full_path)) {
                        std::string response = "NOT_FOUND";
                        send(client_socket, response.c_str(), response.size(), 0);
                        close(client_socket);
                        return 0;  // End the connection after responding
                    }

                    // Open file for reading
                    std::ifstream input_file(full_path, std::ios::binary | std::ios::ate);
                    if (!input_file.is_open()) {
                        std::cerr << "Error opening file for reading: " << full_path << std::endl;
                        close(client_socket);
                        return -1;
                    }

                    // Get the file size
                    filesize = input_file.tellg();
                    input_file.seekg(0, std::ios::beg);

                    // Send file size to client
                    std::string response = "SIZE " + std::to_string(filesize) + "\n";
                    send(client_socket, response.c_str(), response.size(), 0);

                    // Send file content in chunks
                    while (input_file) {
                        input_file.read(buffer, sizeof(buffer));
                        ssize_t bytes_to_send = input_file.gcount();
                        ssize_t bytes_sent = 0;

                        while (bytes_to_send > 0) {
                            bytes_sent = send(client_socket, buffer, bytes_to_send, 0);
                            if (bytes_sent < 0) {
                                perror("Error sending file content");
                                input_file.close();
                                close(client_socket);
                                return -1;
                            }
                            bytes_to_send -= bytes_sent;
                        }
                    }

                    input_file.close();
                    std::cout << "File " << filename << " sent to client (" << filesize << " bytes)." << std::endl;
                    close(client_socket);
                    return 0;  // End the connection after file transfer
                }
                else {
                    std::cerr << "Invalid header format" << std::endl;
                    close(client_socket);
                    return -1;
                }
            } else {
                continue; // Wait until the full header is received
            }
        }

        // If in file transfer mode, write any remaining data (post-header) to the file
        if (file_transfer && !accumulated_data.empty()) {
            std::streamsize bytes_to_write = std::min(filesize - total_bytes_received, static_cast<std::streamsize>(accumulated_data.size()));
            output_file.write(accumulated_data.c_str(), bytes_to_write);
            total_bytes_received += bytes_to_write;
            accumulated_data.erase(0, bytes_to_write); // Remove written bytes from buffer

            if (total_bytes_received >= filesize) {
                std::cout << "File transfer complete: " << filename << " (" << total_bytes_received << " bytes received)" << std::endl;
                break; // File transfer complete
            }
        }
    }

    // Close the file if it was opened for writing
    if (output_file.is_open()) output_file.close();
    close(client_socket);
    return 0;
}

bool TCP_Server::file_exists(const std::string& filename) {
    std::ifstream file(filename);
    return file.good();
}

void TCP_Server::stop() {
    running = false;
    close(server_fd);
    std::cout << "Server stopped." << std::endl;
}
