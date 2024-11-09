#include "TCP_server.h"
#include <unistd.h>
#include <fstream>
#include <cstring>
#include "file_system.h"

TCP_Server::TCP_Server(int port, std::ofstream& log_file, file_system* fs)
    : _log_file(log_file), _file_system(fs) {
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

TCP_Server::~TCP_Server() {
    // Log the server shutdown
    _log_file << "Shutting down TCP server." << std::endl;

    // Stop accepting new connections and close the server socket
    stop();
}

void TCP_Server::start() {
    _log_file << "TCP Server started, waiting for connections..." << std::endl;

    // Main loop to accept incoming connections
    while (running) {
        new_socket = accept(server_fd, (struct sockaddr *)&address, (socklen_t*)&addrlen);
        if (new_socket < 0) {
            if (!running) {
                _log_file << "Server is shutting down." << std::endl;
                break;
            }
            perror("Accept failed");
            continue;
        }
        
        // _log_file << "New client connected." << std::endl;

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
            std::cerr << "Client disconnected prematurely" << std::endl;
            if (output_file.is_open()) output_file.close();
            close(client_socket);
            return -1;
        }

        accumulated_data.append(buffer, bytes_read);

        // Parse the header only if not yet parsed
        if (!header_parsed) {
            size_t header_end = accumulated_data.find('\n');
            if (header_end != std::string::npos) {
                std::string header = accumulated_data.substr(0, header_end);
                accumulated_data.erase(0, header_end + 1);

                if (header.find("CHECK") == 0) {
                    filename = header.substr(6);
                    std::string full_path = directory + "/" + filename;
                    std::string response = file_exists(full_path) ? "EXISTS" : "NOT_FOUND";
                    send(client_socket, response.c_str(), response.size(), 0);
                    close(client_socket);
                    return 0;
                }

                // Handle Create
                else if (header.find("FILENAME") == 0) {
                    filename = header.substr(9, header.find(" SIZE") - 9);
                    std::string size_str = header.substr(header.find("SIZE") + 5);
                    filesize = std::stoi(size_str);

                    std::string full_path = directory + "/" + filename;
                    output_file.open(full_path, std::ios::binary);
                    if (!output_file.is_open()) {
                        std::cerr << "Error opening file for writing" << std::endl;
                        close(client_socket);
                        return -1;
                    }
                    header_parsed = true;
                    file_transfer = true;
                }

                else if (header.find("GET_CONTENT") == 0) {
                    filename = header.substr(12);  // Extract filename from request
                    std::string full_path = directory + "/" + filename;

                    std::ifstream file(full_path, std::ios::binary);
                    if (!file.is_open()) {
                        std::string response = "NOT_FOUND";
                        send(client_socket, response.c_str(), response.size(), 0);
                        close(client_socket);
                        return 0;
                    }

                    // Read and send file content
                    char buffer[4096];
                    while (file) {
                        file.read(buffer, sizeof(buffer));
                        int bytes_read = file.gcount();
                        if (send(client_socket, buffer, bytes_read, 0) < 0) {
                            _log_file << "Failed to send file content." << std::endl;
                            file.close();
                            close(client_socket);
                            return -1;
                        }
                    }

                    file.close();
                    close(client_socket);
                    _log_file << "Sent file content of " << filename << " successfully." << std::endl;
                    return 0;
                }

                // Handle GET
                else if (header.find("GET") == 0) {
                    filename = header.substr(4);
                    std::string full_path = directory + "/" + filename;

                    if (!file_exists(full_path)) {
                        std::string response = "NOT_FOUND";
                        send(client_socket, response.c_str(), response.size(), 0);
                        close(client_socket);
                        return 0;
                    }

                    std::ifstream input_file(full_path, std::ios::binary | std::ios::ate);
                    if (!input_file.is_open()) {
                        std::cerr << "Error opening file for reading" << std::endl;
                        close(client_socket);
                        return -1;
                    }

                    filesize = input_file.tellg();
                    input_file.seekg(0, std::ios::beg);
                    std::string response = "SIZE " + std::to_string(filesize) + "\n";
                    send(client_socket, response.c_str(), response.size(), 0);

                    while (input_file) {
                        input_file.read(buffer, sizeof(buffer));
                        ssize_t bytes_to_send = input_file.gcount();
                        ssize_t bytes_sent = send(client_socket, buffer, bytes_to_send, 0);
                        if (bytes_sent < 0) {
                            perror("Error sending file content");
                            input_file.close();
                            close(client_socket);
                            return -1;
                        }
                    }
                    input_file.close();
                    close(client_socket);
                    return 0;

                }

                // Handle Multi Append
                // else if (header.find("MULTIAPP") == 0) {
                //     filename = header.substr(9, header.find(" ORDER") - 9);
                //     std::string order_str = header.substr(header.find("ORDER") + 6, header.find(" SIZE") - header.find("ORDER") - 6);
                //     std::string size_str = header.substr(header.find("SIZE") + 5);
                //     int order = std::stoi(order_str);
                //     std::streamsize filesize = std::stoll(size_str);

                //     std::string full_path = directory + "/" + filename;

                //     if (!file_exists(full_path)) {
                //         std::string response = "NOT_FOUND";
                //         send(client_socket, response.c_str(), response.size(), 0);
                //         close(client_socket);
                //         return 0;  // End the connection after responding
                //     }

                //     // Confirm server is ready to receive content
                //     std::string response = "APPEND_READY";
                //     send(client_socket, response.c_str(), response.size(), 0);

                //     // Lock the file for APPEND operation
                //     std::unique_lock<std::shared_mutex> lock(file_mutexes[filename]);
                //     std::ofstream output_file(full_path, std::ios::binary | std::ios::app);
                //     if (!output_file.is_open()) {
                //         std::cerr << "Error opening file for appending: " << full_path << std::endl;
                //         close(client_socket);
                //         return -1;
                //     }

                //     // Receive and append content
                //     char buffer[1024];
                //     std::string content;
                //     std::streamsize total_bytes_received = 0;
                //     while (total_bytes_received < filesize) {
                //         int bytes_read = recv(client_socket, buffer, sizeof(buffer), 0);
                //         if (bytes_read <= 0) {
                //             std::cerr << "Error reading append content from client" << std::endl;
                //             output_file.close();
                //             close(client_socket);
                //             return -1;
                //         }
                //         output_file.write(buffer, bytes_read);
                //         content.append(buffer, bytes_read);
                //         total_bytes_received += bytes_read;
                //     }

                //     output_file.close();

                //     // Store the content in ordered structure with the order
                //     ordered_file_portions[filename].emplace_back(order, content);
                //     _log_file << "Appended content to file " << filename << " (" << total_bytes_received << " bytes received) with order " << order << "." << std::endl;
                //     close(client_socket);
                //     return 0;
                // }
                else if (header.find("MULTIAPP") == 0) {
                    // Extract HyDFSfilename, localfilename, and order
                    filename = header.substr(9, header.find(" LOCALFILE") - 9);
                    std::string localfilename = header.substr(header.find("LOCALFILE") + 10, header.find(" ORDER") - header.find("LOCALFILE") - 10);
                    std::string order_str = header.substr(header.find("ORDER") + 6);
                    int order = std::stoi(order_str);

                    std::cout << "Received MULTIAPP request for file: " << filename << " with local file: " << localfilename << " and order: " << order << std::endl;

                    // Call _fs_append to handle the appending operation
                    if (_file_system->append_file(localfilename, filename) < 0) {
                        std::string response = "APPEND_FAILED";
                        send(client_socket, response.c_str(), response.size(), 0);
                        _log_file << "Failed to append local file " << localfilename << " to HyDFS file " << filename << std::endl;
                    } else {
                        std::string response = "APPEND_COMPLETED";
                        send(client_socket, response.c_str(), response.size(), 0);
                        _log_file << "Appended local file " << localfilename << " to HyDFS file " << filename << " with order " << order << std::endl;
                    }
                    close(client_socket);
                    return 0;
                }

                // Handle APPEND
                else if (header.find("APPEND") == 0) {
                    filename = header.substr(7, header.find(" SIZE") - 7);
                    std::string size_str = header.substr(header.find("SIZE") + 5);
                    filesize = std::stoi(size_str);

                    std::string full_path = directory + "/" + filename;

                    if (!file_exists(full_path)) {
                        std::string response = "NOT_FOUND";
                        send(client_socket, response.c_str(), response.size(), 0);
                        close(client_socket);
                        return 0;  // End the connection after responding
                    }

                    {
                        // Lock the file for APPEND operation
                        std::unique_lock<std::shared_mutex> lock(file_mutexes[filename]);
                        // Open file in append mode
                        std::ofstream output_file(full_path, std::ios::binary | std::ios::app);
                        if (!output_file.is_open()) {
                            std::cerr << "Error opening file for appending: " << full_path << std::endl;
                            close(client_socket);
                            return -1;
                        }

                        // Confirm file exists and ready for append
                        std::string response = "APPEND_READY";
                        send(client_socket, response.c_str(), response.size(), 0);

                        // Receive and append content
                        std::streamsize total_bytes_received = 0;
                        while (total_bytes_received < filesize) {
                            int bytes_read = read(client_socket, buffer, sizeof(buffer));
                            if (bytes_read < 0) {
                                std::cerr << "Error reading append content from client" << std::endl;
                                output_file.close();
                                close(client_socket);
                                return -1;
                            }
                            output_file.write(buffer, bytes_read);
                            total_bytes_received += bytes_read;
                        }

                        output_file.close();
                        _log_file << "Appended content to file " << filename << " (" << total_bytes_received << " bytes received)." << std::endl;
                    }
                    close(client_socket);
                    return 0;  // End the connection after appending
                }

                // Handle Merge
                else if (header.find("MERGE", 0) == 0) {
                    filename = header.substr(6);  // Extract filename from request
                    std::string response;

                    _log_file << "Received MERGE request for filename: '" << filename << "'" << std::endl;

                    // Retrieve ordered portions for the filename
                    auto it = ordered_file_portions.find(filename);
                    if (it != ordered_file_portions.end()) {
                        _log_file << "Found ordered portions for filename: '" << filename << "'" << std::endl;
                        for (const auto& [order, content] : it->second) {
                            response += std::to_string(order) + " " + content + "\n";
                            _log_file << "Adding portion with order " << order << " to response." << std::endl;
                        }
                    } else {
                        response = "NOT_FOUND";
                        _log_file << "No ordered portions found for filename: '" << filename << "'" << std::endl;
                    }

                    // Send the response in chunks to handle large data if needed
                    size_t total_sent = 0;
                    while (total_sent < response.size()) {
                        ssize_t bytes_sent = send(client_socket, response.c_str() + total_sent, response.size() - total_sent, 0);
                        if (bytes_sent < 0) {
                            _log_file << "Failed to send ordered portions for " << filename << std::endl;
                            close(client_socket);
                            return -1;
                        }
                        total_sent += bytes_sent;
                    }

                    _log_file << "Sent ordered portions for " << filename << " to client." << std::endl;
                    close(client_socket);
                    return 0;
                }

                else if (header.find("SEND_MERGE") == 0) {
                    filename = header.substr(11, header.find(" SIZE") - 11);
                    std::string size_str = header.substr(header.find("SIZE") + 5);
                    std::streamsize filesize = std::stoll(size_str);

                    std::string full_path = directory + "/" + filename;

                    // Confirm server readiness
                    std::string response = "MERGE_READY";
                    send(client_socket, response.c_str(), response.size(), 0);

                    // Open the file in overwrite mode
                    std::ofstream output_file(full_path, std::ios::binary | std::ios::trunc);
                    if (!output_file.is_open()) {
                        std::cerr << "Failed to open file for overwriting: " << full_path << std::endl;
                        close(client_socket);
                        return -1;
                    }

                    // Receive and write the merged content
                    char buffer[4096];
                    std::streamsize total_bytes_received = 0;
                    while (total_bytes_received < filesize) {
                        int bytes_read = recv(client_socket, buffer, sizeof(buffer), 0);
                        if (bytes_read <= 0) {
                            std::cerr << "Error reading merged content from client" << std::endl;
                            output_file.close();
                            close(client_socket);
                            return -1;
                        }
                        output_file.write(buffer, bytes_read);
                        total_bytes_received += bytes_read;
                    }

                    output_file.close();
                    _log_file << "Merged content overwritten for file " << filename << " (" << total_bytes_received << " bytes received)." << std::endl;
                    close(client_socket);
                    return 0;
                }
                else {
                    std::cerr << "Invalid header format" << std::endl;
                    close(client_socket);
                    return -1;
                }
            } else {
                continue;
            }
        }

        if (file_transfer && !accumulated_data.empty()) {
            std::streamsize bytes_to_write = std::min(filesize - total_bytes_received, static_cast<std::streamsize>(accumulated_data.size()));
            output_file.write(accumulated_data.c_str(), bytes_to_write);
            total_bytes_received += bytes_to_write;
            accumulated_data.erase(0, bytes_to_write);

            if (total_bytes_received >= filesize) {
                _log_file << "File transfer complete" << std::endl;
                break;
            }
        }
    }
    if (output_file.is_open()) output_file.close();
    close(client_socket);
    return 0;
}

bool TCP_Server::file_exists(const std::string& filename) {
    std::ifstream file(filename);
    return file.good();
}

std::vector<std::pair<int, std::string>> TCP_Server::get_ordered_file_portions(const std::string& filename) {
    if (ordered_file_portions.find(filename) != ordered_file_portions.end()) {
        return ordered_file_portions[filename];
    }
    return {};
}

void TCP_Server::clear_ordered_portions(const std::string& filename) {
    ordered_file_portions.erase(filename);
}

void TCP_Server::stop() {
    running = false;
    close(server_fd);
    _log_file << "Server stopped." << std::endl;
}
