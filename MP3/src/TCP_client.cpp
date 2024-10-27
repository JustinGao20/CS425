#include "TCP_client.h"
#include "addr_util.h"

TCP_Client::TCP_Client(const std::string& hostname, int port) {
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        perror("Socket failed");
        exit(EXIT_FAILURE);
    }

    std::string ip = get_addr(hostname);  // Use helper function to resolve hostname
    if (ip.empty()) {
        std::cerr << "Failed to resolve hostname." << std::endl;
        exit(EXIT_FAILURE);
    }

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    inet_pton(AF_INET, ip.c_str(), &server_addr.sin_addr);

    // Connect to the server
    if (connect(sockfd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("Connection failed");
        exit(EXIT_FAILURE);
    }
}

TCP_Client::~TCP_Client() {
    close_connection();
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
    std::cout << "Sent file name and size: " << HyDFSfilename << " (" << filesize << " bytes)" << std::endl;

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

    std::cout << "File transfer complete." << std::endl;
    file.close();
    return 0;
}

int TCP_Client::get_file(const std::string& HyDFSfilename, const std::string& localfilename) {
    // Send GET request for the file
    std::string request = "GET " + HyDFSfilename + "\n";
    if (send(sockfd, request.c_str(), request.size(), 0) < 0) {
        perror("Failed to send file request");
        return -1;
    }

    // Buffer to receive file size or error message
    char buffer[1024];
    int bytes_received = read(sockfd, buffer, sizeof(buffer) - 1);
    if (bytes_received <= 0) {
        std::cerr << "Failed to receive server response" << std::endl;
        return -1;
    }
    buffer[bytes_received] = '\0';

    // Check for "NOT_FOUND" response
    std::string response(buffer);
    if (response.find("NOT_FOUND") == 0) {
        std::cout << "File " << HyDFSfilename << " not found on server." << std::endl;
        return -1;
    }

    // Parse the file size from the response
    std::string size_str = response.substr(response.find("SIZE") + 5);
    std::streamsize filesize = std::stoi(size_str);
    std::cout << "Receiving file " << HyDFSfilename << " (" << filesize << " bytes)" << std::endl;

    // Open the local file for writing
    std::ofstream output_file(localfilename, std::ios::binary);
    if (!output_file.is_open()) {
        std::cerr << "Cannot open local file for writing: " << localfilename << std::endl;
        return -1;
    }

    // Receive the file content in chunks
    std::streamsize total_bytes_received = 0;
    while (total_bytes_received < filesize) {
        bytes_received = read(sockfd, buffer, sizeof(buffer));
        if (bytes_received < 0) {
            std::cerr << "Error reading file content from server" << std::endl;
            output_file.close();
            return -1;
        }
        if (bytes_received == 0) {
            std::cerr << "Server closed connection unexpectedly" << std::endl;
            output_file.close();
            return -1;
        }
        output_file.write(buffer, bytes_received);
        total_bytes_received += bytes_received;
    }

    output_file.close();
    std::cout << "File " << HyDFSfilename << " retrieved and saved to " << localfilename << std::endl;
    return 0;
}

// Explicitly close the connection
void TCP_Client::close_connection() {
    if (sockfd >= 0) {
        close(sockfd);
        sockfd = -1;
        std::cout << "Connection closed." << std::endl;
    }
}
