#include "rainstorm_client.h"
#include <sstream>  
#include <unistd.h>
#include <arpa/inet.h>
#include <cstring>
#include <fstream>
#include <iostream>
#include "addr_util.h"
#include <unordered_map>

RainStormClient::RainStormClient(const std::string& hostname, int port, std::ofstream& log_file)
    : _log_file(log_file) {
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        log_file << "Socket creation failed." << std::endl;
        sockfd = -1;
        return;
    }

    std::string ip = get_addr(hostname);
    if (ip.empty()) {
        _log_file << "Failed to resolve hostname: " << hostname << std::endl;
        close(sockfd);
        sockfd = -1;
        return;
    }

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);

    if (inet_pton(AF_INET, ip.c_str(), &server_addr.sin_addr) <= 0) {
        log_file << "Invalid address/Address not supported: " << hostname << std::endl;
        close(sockfd);
        sockfd = -1;
        return;
    }

    if (connect(sockfd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        log_file << "Connection to server failed." << std::endl;
        close(sockfd);
        sockfd = -1;
    }
}

RainStormClient::~RainStormClient() {
    close_connection();
}

int RainStormClient::send_rainstorm_file(
    const std::string& hydfs_src_file,
    const std::string& hydfs_dest_filename,
    const std::string& op1, 
    const std::string& x1_param, 
    const std::string& op2, 
    const std::string& x2_param)
{
    if (sockfd < 0) {
        _log_file << "No connection to server." << std::endl;
        return -1;
    }

    std::ifstream file(hydfs_src_file, std::ios::binary);
    if (!file.is_open()) {
        _log_file << "Cannot open local file: " << hydfs_src_file << std::endl;
        return -1;
    }

    // Determine file size
    file.seekg(0, std::ios::end);
    size_t filesize = file.tellg();
    file.seekg(0, std::ios::beg);

    // Construct the command line with OP1, X1, OP2, X2
    std::string request = "RAINSTORM_FILE " + hydfs_dest_filename +
                          " SIZE " + std::to_string(filesize) +
                          " OP1 \"" + op1 + "\" X1 \"" + x1_param + "\"" +
                          " OP2 \"" + op2 + "\" X2 \"" + x2_param + "\"\n";

    // Send the metadata (command line)
    if (send(sockfd, request.c_str(), request.size(), 0) < 0) {
        _log_file << "Failed to send file metadata." << std::endl;
        file.close();
        return -1;
    }

    // Send the file content
    char buffer[4096];
    while (file.read(buffer, sizeof(buffer)) || file.gcount() > 0) {
        if (send(sockfd, buffer, file.gcount(), 0) < 0) {
            _log_file << "Failed to send file content." << std::endl;
            file.close();
            return -1;
        }
    }

    file.close();
    _log_file << "File sent successfully: " << hydfs_dest_filename << std::endl;

    // We'll store category counts globally or locally here
    std::unordered_map<std::string, int> globalCategoryCounts;

    // Receive and process results
    while (true) {
        int bytes_read = recv(sockfd, buffer, sizeof(buffer) - 1, 0);
        if (bytes_read <= 0) break;  // No more data
        buffer[bytes_read] = '\0';

        std::string received_data(buffer);
        std::istringstream iss(received_data);
        std::string line;

        while (std::getline(iss, line)) {
            if (line.rfind("FILTERED_RESULTS:", 0) == 0 ||
                line.rfind("MATCHED_RESULTS:", 0) == 0) {
                // Write to intermediate results file
                std::ofstream intermediate_file("intermediate_results.txt", std::ios::app);
                if (intermediate_file.is_open()) {
                    intermediate_file << line << "\n";
                    intermediate_file.close();
                } else {
                    _log_file << "Failed to open intermediate results file." << std::endl;
                }
            } else if (line.rfind("SELECT_RESULTS:", 0) == 0) {
                // Print this line to stdout
                std::cout << line << std::endl;
            } else if (line.rfind("COUNT_RESULTS:", 0) == 0) {
                // Parse and accumulate category counts
                // Format assumption: COUNT_RESULTS: CategoryA:10CategoryB:5...
                std::string counts_str = line.substr(strlen("COUNT_RESULTS:"));
                // Trim leading spaces if any
                while (!counts_str.empty() && std::isspace((unsigned char)counts_str.front())) {
                    counts_str.erase(counts_str.begin());
                }

                // Parse format: CategoryName:CountCategory2:Count2...
                // We'll parse by detecting patterns "Name:Digits"
                size_t pos = 0;
                while (pos < counts_str.size()) {
                    // Extract category name up to ':'
                    size_t colon_pos = counts_str.find(':', pos);
                    if (colon_pos == std::string::npos) {
                        break; // Malformed line
                    }

                    std::string category = counts_str.substr(pos, colon_pos - pos);

                    // category might have trailing non-letters, let's trust the server or ensure category is cleaned
                    // Move colon_pos + 1 to start reading the number
                    size_t num_start = colon_pos + 1;
                    // Find where number ends (stop at first non-digit or end of string)
                    size_t num_end = num_start;
                    while (num_end < counts_str.size() && std::isdigit((unsigned char)counts_str[num_end])) {
                        num_end++;
                    }

                    if (num_end == num_start) {
                        // No digits found, malformed
                        break;
                    }

                    int count = std::stoi(counts_str.substr(num_start, num_end - num_start));
                    globalCategoryCounts[category] += count;

                    // Move pos to the next segment
                    pos = num_end;
                }

            } else {
                // Other lines: print them out or handle as needed
                std::cout << line << std::endl;
            }
        }
    }

    // After finishing all reads, print aggregated category counts
    // if op2 == "count.exe" scenario or whenever you choose to finalize
    if (!globalCategoryCounts.empty()) {
        std::cout << "Global Category Counts:" << std::endl;
        for (const auto &kv : globalCategoryCounts) {
            std::cout << kv.first << ": " << kv.second << std::endl;
        }
    }
    return 0;
}

void RainStormClient::close_connection() {
    if (sockfd >= 0) {
        close(sockfd);
        sockfd = -1;
    }
}
