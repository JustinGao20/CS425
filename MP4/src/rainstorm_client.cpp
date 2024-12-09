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

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <cctype>
#include <cstring>
#include <sys/socket.h>
#include <unistd.h>
#include <arpa/inet.h>

// Assume globalCategoryCounts is declared outside
// std::unordered_map<std::string, std::unordered_map<std::string, int>> globalCategoryCounts;

int RainStormClient::send_rainstorm_file(
    const std::string& hydfs_src_file,
    const std::string& hydfs_dest_filename,
    const std::string& op1, 
    const std::string& x1_param, 
    const std::string& op2, 
    const std::string& x2_param,
    std::unordered_map<std::string, std::unordered_map<std::string, int>>& globalCategoryCounts)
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
    {
        char buffer[4096];
        while (file.read(buffer, sizeof(buffer)) || file.gcount() > 0) {
            if (send(sockfd, buffer, file.gcount(), 0) < 0) {
                _log_file << "Failed to send file content." << std::endl;
                file.close();
                return -1;
            }
        }
    }

    file.close();
    _log_file << "File sent successfully: " << hydfs_dest_filename << std::endl;

    // Function to parse worker_id from a line
    auto parse_worker_id = [](const std::string& line) {
        size_t worker_pos = line.find("WORKER:");
        if (worker_pos == std::string::npos) return std::string("UNKNOWN");
        size_t id_start = worker_pos + strlen("WORKER:");
        // Skip spaces
        while (id_start < line.size() && std::isspace((unsigned char)line[id_start])) {
            id_start++;
        }
        size_t id_end = id_start;
        while (id_end < line.size() && !std::isspace((unsigned char)line[id_end])) {
            id_end++;
        }
        std::string worker_id = line.substr(id_start, id_end - id_start);
        return worker_id.empty() ? std::string("UNKNOWN") : worker_id;
    };

    // Function to handle COUNT_RESULTS line
    auto handle_count_results = [&](const std::string& line) {
        std::string worker_id = parse_worker_id(line);
        size_t counts_start = line.find("COUNT_RESULTS:") + strlen("COUNT_RESULTS:");
        if (counts_start >= line.size()) {
            std::cout << "Malformed COUNT_RESULTS line: " << line << std::endl;
            return;
        }

        std::string counts_str = line.substr(counts_start);
        // Trim leading spaces
        while (!counts_str.empty() && std::isspace((unsigned char)counts_str.front())) {
            counts_str.erase(counts_str.begin());
        }

        // Clear previous category counts for this worker
        globalCategoryCounts[worker_id].clear();

        size_t pos = 0;
        while (pos < counts_str.size()) {
            size_t colon_pos = counts_str.find(':', pos);
            if (colon_pos == std::string::npos) break; // no more category
            std::string category = counts_str.substr(pos, colon_pos - pos);

            size_t num_start = colon_pos + 1;
            size_t num_end = num_start;
            while (num_end < counts_str.size() && std::isdigit((unsigned char)counts_str[num_end])) {
                ++num_end;
            }

            if (num_end == num_start) {
                std::cout << "No valid number after category " << category << " in line: " << line << std::endl;
                break;
            }

            int count = std::stoi(counts_str.substr(num_start, num_end - num_start));
            globalCategoryCounts[worker_id][category] = count;

            std::cout << "  Worker " << worker_id << " - Category: " << category
                      << " -> Count: " << count << std::endl;

            pos = num_end;
            while (pos < counts_str.size() && std::isspace((unsigned char)counts_str[pos])) ++pos;
        }
    };

    // Use a persistent buffer to handle partial data and incomplete lines
    std::string read_buffer;
    while (true) {
        char recv_buffer[4096];
        int bytes_read = recv(sockfd, recv_buffer, sizeof(recv_buffer) - 1, 0);
        if (bytes_read <= 0) break; // no more data
        recv_buffer[bytes_read] = '\0';
        read_buffer += recv_buffer;

        // Extract complete lines from read_buffer
        size_t newline_pos;
        while ((newline_pos = read_buffer.find('\n')) != std::string::npos) {
            std::string line = read_buffer.substr(0, newline_pos);
            read_buffer.erase(0, newline_pos + 1);

            // Process the complete line
            if (line.find("FILTERED_RESULTS:") != std::string::npos ||
                line.find("MATCHED_RESULTS:") != std::string::npos) {
                // Write to intermediate results file
                std::ofstream intermediate_file("intermediate_results.txt", std::ios::app);
                if (intermediate_file.is_open()) {
                    intermediate_file << line << "\n";
                    intermediate_file.close();
                } else {
                    _log_file << "Failed to open intermediate results file." << std::endl;
                }
            } else if (line.rfind("SELECT_RESULTS:", 0) == 0) {
                // SELECT_RESULTS lines start with "SELECT_RESULTS:"
                // Write to results file
                std::ofstream final_file("results.txt", std::ios::app);
                if (final_file.is_open()) {
                    final_file << line << "\n";
                    final_file.close();
                } else {
                    _log_file << "Failed to open results file." << std::endl;
                }
            } else if (line.find("COUNT_RESULTS:") != std::string::npos) {
                handle_count_results(line);
            } else if (line.find("DONE") != std::string::npos) {
                return 1;
            } else {
                // Unrecognized line, just print for debugging
                std::cout << line << std::endl;
            }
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
