#include "rainstorm_server.h"
#include <unistd.h>
#include <sstream>
#include <cstring>
#include <sys/stat.h>
#include <sys/types.h>
#include "process.h"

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
    std::string command_line;
    char buffer[4096];
    bool command_received = false;

    // Read command line until newline
    // We'll store all data into command_buffer until we find newline.
    std::string command_buffer;
    while (!command_received) {
        int bytes_read = read(client_socket, buffer, sizeof(buffer));
        if (bytes_read <= 0) {
            close(client_socket);
            return;
        }
        command_buffer.append(buffer, bytes_read);

        size_t newline_pos = command_buffer.find('\n');
        if (newline_pos != std::string::npos) {
            command_line = command_buffer.substr(0, newline_pos);
            command_received = true;
        }
    }

    _log_file << "Received command: " << command_line << std::endl;

    // Parse the command
    // Format: RAINSTORM_FILE <filename> SIZE <filesize> PATTERN "<pattern>" SIGNPOST "<signPostType>"
    std::string filename, pattern, signPostType;
    size_t filesize = 0;

    {
        std::istringstream iss(command_line);
        std::string token;
        iss >> token;      // RAINSTORM_FILE
        iss >> filename;   // filename

        iss >> token; // SIZE
        iss >> filesize; // filesize

        iss >> token; // PATTERN
        std::getline(iss, pattern, '"'); // discard up to quote
        std::getline(iss, pattern, '"'); // pattern

        iss >> token; // SIGNPOST
        std::getline(iss, signPostType, '"'); // discard up to quote
        std::getline(iss, signPostType, '"'); // signPostType
    }

    // After extracting the command line, we might have additional data already read from the socket
    // after the newline. Extract that leftover initial_data (if any).
    size_t newline_pos = command_buffer.find('\n');
    std::string leftover_data;
    if (newline_pos != std::string::npos && (newline_pos + 1) < command_buffer.size()) {
        leftover_data = command_buffer.substr(newline_pos + 1);
    }

    _log_file << "Parsed file: " << filename << ", filesize: " << filesize
              << ", pattern: " << pattern << ", signPostType: " << signPostType << std::endl;

    // Now receive the file using the known filesize
    std::string full_path = directory + "/" + filename;
    receive_file(client_socket, full_path, filesize, leftover_data);

    // Process the file after successful reception
    auto filteredResults = writeFilteredResultsToFile(full_path, pattern);
    auto categoryCounts = countCategoriesForSignPostType(signPostType);

    // Print results to stdout
    std::cout << "Filtered Results (OBJECTID, Sign_Type) containing pattern \"" 
              << pattern << "\":\n";
    for (const auto &res : filteredResults) {
        std::cout << "OBJECTID: " << res.first << ", Sign_Type: " << res.second << "\n";
    }

    std::cout << "\nCategory counts for Sign_Post = \"" << signPostType << "\":\n";
    for (const auto &kv : categoryCounts) {
        std::cout << "Category: \"" << kv.first << "\" -> " << kv.second << "\n";
    }

    // Stream results back to the client
    send(client_socket, "FILTERED_RESULTS\n", 17, 0);
    for (const auto& pair : filteredResults) {
        std::string line = "OBJECTID: " + pair.first + ", Sign_Type: " + pair.second + "\n";
        send(client_socket, line.c_str(), line.size(), 0);
    }

    send(client_socket, "CATEGORY_COUNTS\n", 16, 0);
    for (const auto& kv : categoryCounts) {
        std::string line = "Category: \"" + kv.first + "\" -> " + std::to_string(kv.second) + "\n";
        send(client_socket, line.c_str(), line.size(), 0);
    }

    send(client_socket, "DONE\n", 5, 0);
    close(client_socket);
}

void RainStormServer::receive_file(int client_socket, const std::string& filename, size_t filesize, const std::string& initial_data) {
    std::ofstream file(filename, std::ios::binary);
    if (!file.is_open()) {
        _log_file << "Failed to open file for writing: " << filename << std::endl;
        send_ack(client_socket, "ERROR");
        return;
    }

    size_t total_received = 0;

    // If we have leftover data from the command reading phase, write it first
    if (!initial_data.empty()) {
        size_t to_write = std::min((size_t)initial_data.size(), filesize);
        file.write(initial_data.data(), to_write);
        total_received += to_write;

        // If leftover_data exceeds filesize, we've read more than needed
        // This is unusual but let's just ignore the extra
        if (total_received >= filesize) {
            file.close();
            send_ack(client_socket, "FILE_RECEIVED");
            _log_file << "File received and saved: " << filename << std::endl;
            return;
        }
    }

    char buffer[4096];

    while (total_received < filesize) {
        int bytes_received = read(client_socket, buffer, sizeof(buffer));
        if (bytes_received <= 0) {
            _log_file << "Error receiving file content. Expected more bytes." << std::endl;
            file.close();
            send_ack(client_socket, "ERROR");
            return;
        }

        size_t to_write = std::min((size_t)bytes_received, filesize - total_received);
        file.write(buffer, to_write);
        total_received += to_write;
    }

    file.close();
    send_ack(client_socket, "FILE_RECEIVED");
    _log_file << "File received and saved: " << filename << std::endl;
}

void RainStormServer::send_ack(int client_socket, const std::string& message) {
    send(client_socket, message.c_str(), message.size(), 0);
}
