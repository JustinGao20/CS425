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

    std::unordered_map<std::string, int> globalCategoryCounts;

    // Receive and process results
    while (true) {
        int bytes_read = recv(sockfd, buffer, sizeof(buffer) - 1, 0);
        if (bytes_read <= 0) break;
        buffer[bytes_read] = '\0';

        std::string received_data(buffer);
        std::istringstream iss(received_data);
        std::string line;

        while (std::getline(iss, line)) {
            if (line.find("FILTERED_RESULTS:") != std::string::npos ||
                line.find("MATCHED_RESULTS:") != std::string::npos) {
                std::ofstream intermediate_file("intermediate_results.txt", std::ios::app);
                if (intermediate_file.is_open()) {
                    intermediate_file << line << "\n";
                    intermediate_file.close();
                } else {
                    _log_file << "Failed to open intermediate results file." << std::endl;
                }
            } else if (line.find("SELECT_RESULTS:") == 0) {
                // Print this line to stdout
                std::cout << line << std::endl;
            } else if (line.find("COUNT_RESULTS:") != std::string::npos) {
                // Parse the worker ID first
                size_t worker_pos = line.find("WORKER:");
                std::string worker_id = "UNKNOWN";

                if (worker_pos != std::string::npos) {
                    size_t id_start = worker_pos + strlen("WORKER: ");
                    size_t id_end = line.find(' ', id_start); // Worker ID ends at the next space
                    if (id_end != std::string::npos) {
                        worker_id = line.substr(id_start, id_end - id_start);
                    }
                }

                // Extract category counts after "COUNT_RESULTS:"
                size_t counts_start = line.find("COUNT_RESULTS:") + strlen("COUNT_RESULTS:");
                std::string counts_str = line.substr(counts_start);
                while (!counts_str.empty() && std::isspace((unsigned char)counts_str.front())) {
                    counts_str.erase(counts_str.begin());
                }

                // Accumulate category counts with worker ID
                std::cout << "Worker ID: " << worker_id << " - Processing COUNT_RESULTS..." << std::endl;

                size_t pos = 0;
                while (pos < counts_str.size()) {
                    // Extract category name up to ':'
                    size_t colon_pos = counts_str.find(':', pos);
                    if (colon_pos == std::string::npos) break; // Malformed line

                    std::string category = counts_str.substr(pos, colon_pos - pos);

                    // Move to the number (after ':')
                    size_t num_start = colon_pos + 1;
                    size_t num_end = num_start;
                    while (num_end < counts_str.size() && std::isdigit((unsigned char)counts_str[num_end])) {
                        ++num_end;
                    }

                    if (num_end == num_start) break; // No valid number found

                    int count = std::stoi(counts_str.substr(num_start, num_end - num_start));
                    
                    // Print or accumulate worker-specific category counts
                    std::cout << "  Worker " << worker_id << " - Category: " << category 
                            << " -> Count: " << count << std::endl;

                    // Accumulate counts in a map (optional global map)
                    globalCategoryCounts[category] += count;

                    // Move to the next segment
                    pos = num_end;
                    while (pos < counts_str.size() && std::isspace((unsigned char)counts_str[pos])) ++pos;
                }
            } else {
                std::cout << line << std::endl;
            }
        }
    }

    // After finishing all reads, print aggregated category counts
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
