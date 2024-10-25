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

int TCP_Client::check_file_exists(const std::string& filename) {
    // Send a special command "CHECK" to the server to check if the file exists
    std::string check_request = "CHECK " + filename;
    send(sockfd, check_request.c_str(), check_request.size(), 0);

    // Receive response from the server
    char response[1024] = {0};
    read(sockfd, response, 1024);

    std::string response_str(response);
    if (response_str == "EXISTS") {
        return 0;  // File exists on the server
    }
    return -1;  // File does not exist
}

int TCP_Client::send_file(const std::string& localfilename, const std::string& HyDFSfilename) {
    // Open the file and send its content
    std::ifstream file(localfilename, std::ios::binary);
    if (!file.is_open()) {
        std::cout << "Can not open file: " << localfilename << std::endl;
        return -1;
    }

    // Send the file name first
    std::string file_request = "FILENAME " + HyDFSfilename + "\n";
    if (send(sockfd, file_request.c_str(), file_request.size(), 0) < 0) {
        perror("Failed to send file name");
        return -1;
    }
    std::cout << "Sent file name: " << HyDFSfilename << std::endl;

    char buffer[1024];
    while (file.read(buffer, sizeof(buffer))) {
        if (send(sockfd, buffer, sizeof(buffer), 0) < 0) {
            perror("Failed to send file content");
            file.close();
            return -1;
        }
    }

    // Handle any remaining bytes
    if (file.gcount() > 0) {
        if (send(sockfd, buffer, file.gcount(), 0) < 0) {
            perror("Failed to send remaining file content");
            file.close();
            return -1;
        }
    }

    std::cout << "File transfer complete." << std::endl;
    file.close();
    return 0;
}
