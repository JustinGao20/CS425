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
    std::string check_request = "CHECK " + filename;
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

// int TCP_Client::send_file(const std::string& localfilename, const std::string& HyDFSfilename) {
//     // Open the file in binary mode
//     std::ifstream file(localfilename, std::ios::binary);
//     if (!file.is_open()) {
//         std::cerr << "Cannot open file: " << localfilename << std::endl;
//         return -1;
//     }

//     // Prepare and send the file name
//     std::string file_request = "FILENAME " + HyDFSfilename + "\n";
//     if (send(sockfd, file_request.c_str(), file_request.size(), 0) < 0) {
//         perror("Failed to send file name");
//         file.close();
//         return -1;
//     }
//     std::cout << "Sent file name: " << HyDFSfilename << std::endl;
//     std::cout << "Sent file name and size: " << HyDFSfilename << " (" << filesize << " bytes)" << std::endl;
//     // Buffer for file data
//     char buffer[1024];
//     ssize_t bytes_sent, bytes_left;
//     while (file.read(buffer, sizeof(buffer)) || file.gcount() > 0) {
//         bytes_left = file.gcount();
//         char* buffer_ptr = buffer;

//         // Ensure entire buffer is sent
//         while (bytes_left > 0) {
//             bytes_sent = send(sockfd, buffer_ptr, bytes_left, 0);
//             if (bytes_sent < 0) {
//                 perror("Failed to send file content");
//                 file.close();
//                 return -1;
//             }
//             buffer_ptr += bytes_sent;
//             bytes_left -= bytes_sent;
//         }
//     }
//     // Send an EOF signal after the file is sent
//     std::string eof_signal = "EOF";
//     send(sockfd, eof_signal.c_str(), eof_signal.size(), 0);

//     std::cout << "File transfer complete." << std::endl;
//     file.close();
//     return 0;
// }

// Explicitly close the connection
void TCP_Client::close_connection() {
    if (sockfd >= 0) {
        close(sockfd);
        sockfd = -1;
        std::cout << "Connection closed." << std::endl;
    }
}
