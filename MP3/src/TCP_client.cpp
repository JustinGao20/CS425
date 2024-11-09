#include "TCP_client.h"
#include "addr_util.h"

TCP_Client::TCP_Client(const std::string& hostname, int port, std::ofstream& log_file)
    : _log_file(log_file), connected(false) {
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        _log_file << "Socket creation failed" << std::endl;
        return;
    }

    std::string ip = get_addr(hostname);  // Use helper function to resolve hostname
    if (ip.empty()) {
        _log_file << "Failed to resolve hostname: " << hostname << std::endl;
        return;
    }

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    inet_pton(AF_INET, ip.c_str(), &server_addr.sin_addr);

    // Attempt to connect to the server
    if (connect(sockfd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        _log_file << "Connection failed: " << strerror(errno) << std::endl;
        close(sockfd);  // Clean up the socket on failure
        return;
    }

    // Set the connection flag to true if successful
    connected = true;
}

TCP_Client::~TCP_Client() {
    close_connection();
}

bool TCP_Client::is_connected() const {
    return connected;
}

int TCP_Client::check_file_exists(const std::string& filename) {
    // Send a special command "CHECK" to the server to check if the file exists
    std::string check_request = "CHECK " + filename + "\n";
    send(sockfd, check_request.c_str(), check_request.size(), 0);

    // Receive response from the server
    char response[1024] = {0};
    read(sockfd, response, 1024);

    std::string response_str(response);
    if (response_str == "EXISTS") {
        return -1;  // File exists on the server
    }
    return 0;  // File does not exist
}

int TCP_Client::send_file(const std::string& localfilename, const std::string& HyDFSfilename) {
    // Open the file in binary mode
    std::ifstream file(localfilename, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "Cannot open file: " << localfilename << std::endl;
        return -1;
    }

    // Calculate file size
    file.seekg(0, std::ios::end);
    std::streamsize filesize = file.tellg();
    file.seekg(0, std::ios::beg);

    // Prepare and send the file name and size
    std::string file_request = "FILENAME " + HyDFSfilename + " SIZE " + std::to_string(filesize) + "\n";
    if (send(sockfd, file_request.c_str(), file_request.size(), 0) < 0) {
        perror("Failed to send file name and size");
        file.close();
        return -1;
    }
    _log_file << "Sent file name and size: " << HyDFSfilename << " (" << filesize << " bytes)" << std::endl;

    // Buffer for file data
    char buffer[1024];
    ssize_t bytes_sent, bytes_left;
    while (file.read(buffer, sizeof(buffer)) || file.gcount() > 0) {
        bytes_left = file.gcount();
        char* buffer_ptr = buffer;

        // Ensure entire buffer is sent
        while (bytes_left > 0) {
            bytes_sent = send(sockfd, buffer_ptr, bytes_left, 0);
            if (bytes_sent < 0) {
                perror("Failed to send file content");
                file.close();
                return -1;
            }
            buffer_ptr += bytes_sent;
            bytes_left -= bytes_sent;
        }
    }

    // _log_file << "File transfer complete." << std::endl;
    file.close();
    return 0;
}

int TCP_Client::get_file(const std::string& HyDFSfilename, const std::string& localfilename) {
    std::string request = "GET " + HyDFSfilename + "\n";
    if (send(sockfd, request.c_str(), request.size(), 0) < 0) {
        perror("Failed to send file request");
        return -1;
    }

    char buffer[1024];
    std::string accumulated_data;
    int bytes_received = 0;

    while ((bytes_received = read(sockfd, buffer, sizeof(buffer) - 1)) > 0) {
        buffer[bytes_received] = '\0';
        accumulated_data += buffer;

        size_t header_end = accumulated_data.find('\n');
        if (header_end != std::string::npos) {
            std::string response = accumulated_data.substr(0, header_end);
            accumulated_data.erase(0, header_end + 1);

            if (response == "NOT_FOUND") {
                std::cerr << "File " << HyDFSfilename << " not found on server." << std::endl;
                return -1;
            } else if (response.find("SIZE") == 0) {
                std::string size_str = response.substr(5);
                std::streamsize filesize = std::stoi(size_str);

                std::ofstream output_file(localfilename, std::ios::binary);
                if (!output_file.is_open()) {
                    std::cerr << "Cannot open local file for writing" << std::endl;
                    return -1;
                }
                std::streamsize total_bytes_received = 0;
                while (total_bytes_received < filesize) {
                    if (!accumulated_data.empty()) {
                        std::streamsize bytes_to_write = std::min(filesize - total_bytes_received, static_cast<std::streamsize>(accumulated_data.size()));
                        output_file.write(accumulated_data.c_str(), bytes_to_write);
                        total_bytes_received += bytes_to_write;
                        accumulated_data.erase(0, bytes_to_write);
                    }
                    bytes_received = read(sockfd, buffer, sizeof(buffer));
                    if (bytes_received <= 0) break;
                    accumulated_data.append(buffer, bytes_received);
                }
                output_file.close();
                _log_file << "File retrieved and saved to " << localfilename << std::endl;
                return 0;
            }
        }
    }
    return -1;
}

int TCP_Client::append_file(const std::string& append_content, const std::string& HyDFSfilename) {
    // Send APPEND request with the filename and content size
    std::string request = "APPEND " + HyDFSfilename + " SIZE " + std::to_string(append_content.size()) + "\n";
    if (send(sockfd, request.c_str(), request.size(), 0) < 0) {
        perror("Failed to send append request");
        return -1;
    }

    // Buffer to receive the server's response
    char buffer[1024];
    int bytes_received = read(sockfd, buffer, sizeof(buffer) - 1);
    if (bytes_received <= 0) {
        std::cerr << "Failed to receive server response for append" << std::endl;
        return -1;
    }
    buffer[bytes_received] = '\0';

    // Check if the server responded with "NOT_FOUND"
    std::string response(buffer);
    if (response.find("NOT_FOUND") == 0) {
        _log_file << "File " << HyDFSfilename << " not found on server." << std::endl;
        return -1;
    }

    // Server accepted the append request, now send the data
    ssize_t bytes_left = append_content.size();
    const char* content_ptr = append_content.c_str();

    while (bytes_left > 0) {
        ssize_t bytes_sent = send(sockfd, content_ptr, bytes_left, 0);
        if (bytes_sent < 0) {
            perror("Error sending append content");
            return -1;
        }
        content_ptr += bytes_sent;
        bytes_left -= bytes_sent;
    }

    _log_file << "Appended content to file " << HyDFSfilename << " on server." << std::endl;
    return 0;
}

// int TCP_Client::multi_append(const std::string& localfilename, const std::string& HyDFSfilename, int order) {
//     // Open the local file for reading
//     std::ifstream file(localfilename, std::ios::binary);
//     if (!file.is_open()) {
//         _log_file << "Failed to open local file: " << localfilename << std::endl;
//         return -1;
//     }

//     // Read the content of the file
//     std::stringstream buffer;
//     buffer << file.rdbuf();
//     std::string append_content = buffer.str();
//     file.close();

//     // Prepare the MULTIAPP request with order metadata
//     std::string request = "MULTIAPP " + HyDFSfilename + " ORDER " + std::to_string(order) + " SIZE " + std::to_string(append_content.size()) + "\n";
//     if (send(sockfd, request.c_str(), request.size(), 0) < 0) {
//         _log_file << "Failed to send MULTIAPP request." << std::endl;
//         return -1;
//     }

//     // Wait for server response to proceed with appending
//     char response[1024];
//     int bytes_received = recv(sockfd, response, sizeof(response), 0);
//     if (bytes_received <= 0) {
//         _log_file << "No response from server during multiappend." << std::endl;
//         return -1;
//     }

//     std::string response_str(response, bytes_received);
//     if (response_str != "APPEND_READY") {
//         _log_file << "Server not ready for multiappend." << std::endl;
//         return -1;
//     }

//     // Send the file content to the server
//     if (send(sockfd, append_content.c_str(), append_content.size(), 0) < 0) {
//         _log_file << "Failed to send multiappend content." << std::endl;
//         return -1;
//     }

//     return 0;
// }

int TCP_Client::multi_append(const std::string& localfilename, const std::string& HyDFSfilename, int order) {
    // Prepare the MULTIAPP request with the filename, order, and local filename
    std::string request = "MULTIAPP " + HyDFSfilename + " LOCALFILE " + localfilename + " ORDER " + std::to_string(order) + "\n";
    if (send(sockfd, request.c_str(), request.size(), 0) < 0) {
        _log_file << "Failed to send MULTIAPP request." << std::endl;
        return -1;
    }

    // Wait for the server to acknowledge the request
    char response[1024];
    int bytes_received = recv(sockfd, response, sizeof(response), 0);
    if (bytes_received <= 0) {
        _log_file << "No response from server during multiappend." << std::endl;
        return -1;
    }

    std::string response_str(response, bytes_received);
    if (response_str != "APPEND_COMPLETED") {
        _log_file << "Server failed to complete multiappend for file: " << HyDFSfilename << std::endl;
        return -1;
    }

    _log_file << "Multiappend request completed for file: " << HyDFSfilename << std::endl;
    return 0;
}


std::vector<std::pair<int, std::string>> TCP_Client::get_ordered_file_portions(const std::string& filename) {
    std::vector<std::pair<int, std::string>> ordered_portions;

    // Send the GET_PORTIONS request
    std::string request = "MERGE " + filename + "\n";
    if (send(sockfd, request.c_str(), request.size(), 0) < 0) {
        _log_file << "Failed to send GET_PORTIONS request." << std::endl;
        return ordered_portions;
    }

    // Read response from server
    char buffer[4096];
    int bytes_received = recv(sockfd, buffer, sizeof(buffer) - 1, 0);
    if (bytes_received <= 0) {
        _log_file << "No response from server for GET_PORTIONS request." << std::endl;
        return ordered_portions;
    }

    buffer[bytes_received] = '\0';  // Ensure null-terminated string
    std::string full_response(buffer);

    _log_file << "Full received response: " << full_response << std::endl;

    // Find the first space in the response to separate order from content
    size_t space_pos = full_response.find(' ');
    if (space_pos != std::string::npos) {
        try {
            // Extract the order (text before the first space)
            int order = std::stoi(full_response.substr(0, space_pos));

            // Everything after the first space is the content
            std::string content = full_response.substr(space_pos + 1);

            ordered_portions.emplace_back(order, content);
            _log_file << "Parsed portion with order: " << order << " and content size: " << content.size() << std::endl;
        } catch (const std::invalid_argument& e) {
            _log_file << "Failed to parse order in response: " << full_response << " - invalid integer" << std::endl;
        }
    } else {
        _log_file << "Invalid response format: " << full_response << std::endl;
    }

    return ordered_portions;
}

int TCP_Client::send_file_content(const std::string& filename, const std::string& content) {
    // Prepare the SEND_MERGE request with file size
    std::string request = "SEND_MERGE " + filename + " SIZE " + std::to_string(content.size()) + "\n";
    if (send(sockfd, request.c_str(), request.size(), 0) < 0) {
        _log_file << "Failed to send SEND_MERGE request." << std::endl;
        return -1;
    }

    // Wait for server readiness
    char response[1024];
    int bytes_received = recv(sockfd, response, sizeof(response) - 1, 0);
    if (bytes_received <= 0 || std::string(response, bytes_received) != "MERGE_READY") {
        _log_file << "Server not ready for merge content." << std::endl;
        return -1;
    }

    // Send the content
    if (send(sockfd, content.c_str(), content.size(), 0) < 0) {
        _log_file << "Failed to send merged content." << std::endl;
        return -1;
    }

    _log_file << "Merged content sent for file: " << filename << std::endl;
    return 0;
}

int TCP_Client::get_file_content(const std::string& filename, std::string& content) {
    // Send request to get file content
    std::string request = "GET_CONTENT " + filename + "\n";
    if (send(sockfd, request.c_str(), request.size(), 0) < 0) {
        _log_file << "Failed to send GET_CONTENT request." << std::endl;
        return -1;
    }

    // Receive file content from server
    char buffer[4096];
    std::ostringstream content_stream;
    int bytes_received;
    while ((bytes_received = recv(sockfd, buffer, sizeof(buffer) - 1, 0)) > 0) {
        content_stream.write(buffer, bytes_received);
    }

    if (bytes_received < 0) {
        _log_file << "Error receiving file content." << std::endl;
        return -1;
    }

    content = content_stream.str();
    return 0;
}


// Explicitly close the connection
void TCP_Client::close_connection() {
    if (sockfd >= 0) {
        close(sockfd);
        sockfd = -1;
        // _log_file << "Connection closed." << std::endl;
    }
}
