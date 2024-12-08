#include "rainstorm_server.h"
#include <unistd.h>
#include <sstream>
#include <cstring>
#include <sys/stat.h>
#include <sys/types.h>
#include "process.h"

RainStormServer::RainStormServer(int port, const std::string& directory, std::ofstream& log_file, int node_id)
    : port(port), _log_file(log_file), directory(directory), node_id(std::to_string(node_id)) {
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
    // Format:
    // RAINSTORM_FILE <filename> SIZE <filesize>
    // OP1 "<op1>" X1 "<x1_param>"
    // OP2 "<op2>" X2 "<x2_param>"
    std::string filename, op1, x1_param, op2, x2_param;
    size_t filesize = 0;

    {
        std::istringstream iss(command_line);
        std::string token;
        iss >> token;       // RAINSTORM_FILE
        iss >> filename;    // filename

        iss >> token;       // SIZE
        iss >> filesize;    // filesize

        // Parse OP1 and X1
        iss >> token; // OP1
        std::getline(iss, op1, '"');  // discard up to quote
        std::getline(iss, op1, '"');  // actual op1 value

        iss >> token; // X1
        std::getline(iss, x1_param, '"');  // discard up to quote
        std::getline(iss, x1_param, '"');  // actual x1_param

        // Parse OP2 and X2
        iss >> token; // OP2
        std::getline(iss, op2, '"');  // discard up to quote
        std::getline(iss, op2, '"');  // actual op2 value

        iss >> token; // X2
        std::getline(iss, x2_param, '"');  // discard up to quote
        std::getline(iss, x2_param, '"');  // actual x2_param
    }

    // Extract leftover data after the newline (if any)
    size_t newline_pos = command_buffer.find('\n');
    std::string leftover_data;
    if (newline_pos != std::string::npos && (newline_pos + 1) < command_buffer.size()) {
        leftover_data = command_buffer.substr(newline_pos + 1);
    }

    _log_file << "Parsed file: " << filename << ", filesize: " << filesize << std::endl;
    _log_file << "OP1: " << op1 << ", X1: " << x1_param << std::endl;
    _log_file << "OP2: " << op2 << ", X2: " << x2_param << std::endl;

    // Now receive the file using the known filesize
    std::string full_path = directory + "/" + filename;
    receive_file(client_socket, full_path, filesize, leftover_data);
    
    //Application 1
    std::ifstream file(full_path);
    if (!file.is_open()) {
        std::cerr << "Error: cannot open file " << filename << "\n";
    }

    std::string line;
    while (std::getline(file, line)) {
        if (op1 == "filter.exe") {
            auto filteredResults = filterLinesContainingPattern(line, x1_param);
            // Stream results back to the client
            if (!filteredResults.empty()) {
                auto results_to_send = "WORKER: " + node_id + " FILTERED_RESULTS: " + filteredResults + "\n";
                send(client_socket, results_to_send.c_str(), results_to_send.size(), 0);
                if (op2 == "extract.exe") {
                    auto selectResults = extractObjectIDAndSignTypeFromLine(filteredResults);
                    if (selectResults.first.empty() && selectResults.second.empty()) {
                        continue;
                    }
                    auto results2_to_send = "WORKER: " + node_id + " SELECT_RESULTS: Object ID: " + selectResults.first + " Sign Type: " + selectResults.second + "\n";
                    send(client_socket, results2_to_send.c_str(), results2_to_send.size(), 0);
                } else {
                    send(client_socket, "INVALID\n", 8, 0);
                }
            }
        } else if (op1 == "match.exe"){
            auto matchedResults = filterTrafficSignBySignPostType(line, x1_param);
            // Stream results back to the client
            if (!matchedResults.empty()) {
                auto results_to_send = "WORKER: " + node_id + " MATCHED_RESULTS: " + matchedResults + "\n";
                send(client_socket, results_to_send.c_str(), results_to_send.size(), 0);
                if (op2 == "count.exe") {
                    std::unordered_map<std::string, int> categoryCounts;
                    auto category = getCategoryFromLine(line);
                    categoryCounts[category]++;
                    std::string countResults;
                    for (auto &kv : categoryCounts) {
                        // Each line might look like: "CategoryName:Count"
                        countResults += kv.first + ":" + std::to_string(kv.second) + "\n";
                    }
                    auto results2_to_send = "WORKER: " + node_id + " COUNT_RESULTS:\n" + countResults;
                    send(client_socket, results2_to_send.c_str(), results2_to_send.size(), 0);
                } else {
                    send(client_socket, "INVALID\n", 8, 0);
                }
            }
        } else {
            send(client_socket, "INVALID\n", 8, 0);
        }
    }
    
    //writeFilteredResultsToFile(full_path, op1, x1_param, op2, x2_param);
    //auto categoryCounts = countCategoriesForSignPostType(full_path, op1, x1_param, op2, x2_param);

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
