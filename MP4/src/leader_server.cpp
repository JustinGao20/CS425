#include "leader_server.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <filesystem>
#include <vector>
#include <algorithm>
#include <thread>
#include <mutex>
#include <unordered_map>

namespace fs = std::filesystem;



// Constructor for LeaderServer
LeaderServer::LeaderServer(std::ofstream& log, int num_tasks)
    : workers(), log_file(log), numPartitions(num_tasks) {}

// The top synthesis for the elader serve
void LeaderServer::run(const std::string& src_file, 
                       const std::string& dest_file, 
                       int num_tasks, 
                       const std::string& op1, 
                       const std::string& x1_param, 
                       const std::string& op2, 
                       const std::string& x2_param) {
    log_file << "Starting job with the following parameters:" << std::endl;
    log_file << "  Source file: " << src_file << std::endl;
    log_file << "  Destination file: " << dest_file << std::endl;
    log_file << "  Number of tasks: " << num_tasks << std::endl;
    log_file << "  op1: " << op1 << ", X1: " << x1_param << std::endl;
    log_file << "  op2: " << op2 << ", X2: " << x2_param << std::endl;

    // Step 1: Distribute files to workers
    distributeFiles(src_file);

    // Step 2: Assign tasks with op1 and op2 parameters
    assignWorks(src_file, dest_file, op1, x1_param, op2, x2_param);

    log_file << "Job completed for destination file: " << dest_file << std::endl;
}

// Add a new worker to the list
void LeaderServer::add_worker(const std::string& worker, int node_id) {
    if (std::find_if(workers.begin(), workers.end(),
        [&worker](const std::pair<std::string, int>& w) { return w.first == worker; }) == workers.end()) {
        workers.emplace_back(std::move(worker), node_id);
        log_file << "Added new worker: " << worker << std::endl;
    } else {
        log_file << "Worker " << worker << " already exists in the list." << std::endl;
    }
}

// Remove a worker from the list
void LeaderServer::delete_worker(const std::string& worker, int node_id) {
    auto it = std::remove_if(workers.begin(), workers.end(),
        [worker](const std::pair<std::string, int>& w) { return w.first == worker; });
    if (it != workers.end()) {
        workers.erase(it, workers.end());
        log_file << "Removed worker: " << worker << std::endl;
    } else {
        log_file << "Worker " << worker << " not found in the list." << std::endl;
    }
}

void LeaderServer::distributeFiles(const std::string& src_file) {
    const std::string outputDir = src_file;
    fs::create_directories(outputDir);

    // Open the source file in text mode
    std::ifstream sourceFile("HyDFS/" + src_file);
    if (!sourceFile.is_open()) {
        log_file << "Error: Cannot open file: " << src_file << std::endl;
        return;
    }

    // Count the total number of lines in the source file
    std::string line;
    size_t totalLines = 0;
    while (std::getline(sourceFile, line)) {
        ++totalLines;
    }

    // If file is empty, log and return
    if (totalLines == 0) {
        log_file << "Error: File is empty: " << src_file << std::endl;
        return;
    }

    // Calculate how many lines per partition and the remainder
    size_t linesPerPart = totalLines / numPartitions;
    size_t remainder = totalLines % numPartitions;

    // Reset the file pointer to the beginning
    sourceFile.clear();
    sourceFile.seekg(0, std::ios::beg);

    // Create and write the partitions
    for (int partIndex = 1; partIndex <= numPartitions; ++partIndex) {
        size_t currentPartLineCount = linesPerPart + (partIndex <= static_cast<int>(remainder) ? 1 : 0);

        // Construct the partition file path
        std::string partitionFilePath = outputDir + "/partition" + std::to_string(partIndex) + ".txt";
        std::ofstream output_file(partitionFilePath);
        if (!output_file.is_open()) {
            log_file << "Error: Cannot create partition file: " << partitionFilePath << std::endl;
            // If we cannot create this partition file, continue with the next partition
            // (though this may leave the distribution incomplete)
            for (size_t skipped = 0; skipped < currentPartLineCount && std::getline(sourceFile, line); ++skipped) {
                // We still need to consume these lines from the sourceFile even if we can't write
            }
            continue;
        }

        // Write the appropriate number of lines to this partition
        size_t writtenLines = 0;
        while (writtenLines < currentPartLineCount && std::getline(sourceFile, line)) {
            output_file << line << "\n";
            ++writtenLines;
        }

        output_file.close();

        log_file << "Created partition file: " << partitionFilePath
                 << " with " << writtenLines << " lines" << std::endl;
    }

    sourceFile.close();
}

// Handle worker failure and reschedule tasks
void LeaderServer::handle_failure(const std::string& failed_worker) {
    log_file << "Worker " << failed_worker << " failed. Rescheduling tasks." << std::endl;
}

void LeaderServer::assignWorks(const std::string& src_file, 
                               const std::string& dest_file, 
                               const std::string& op1, 
                               const std::string& x1_param, 
                               const std::string& op2, 
                               const std::string& x2_param) {
    if (workers.empty()) {
        log_file << "Error: No workers available to assign tasks." << std::endl;
        return;
    }

    // List all partition files in the directory
    std::vector<std::string> partitionFiles;
    for (const auto& entry : fs::directory_iterator(src_file)) {
        if (fs::is_regular_file(entry.path())) {
            partitionFiles.push_back(entry.path().string());
        }
    }

    // Verify the number of partitions matches the expected number
    if (partitionFiles.size() != static_cast<std::size_t>(numPartitions)) {
        log_file << "Error: Expected " << numPartitions << " partitions but found " 
                  << partitionFiles.size() << " in " << src_file << std::endl;
        return;
    }

    // Lambda function to run tasks in parallel
    auto task = [&](const std::string& partition, const std::string& worker, int port, int workerIndex) {
        // Create a log file for the client
        std::ofstream client_log_file("rainstorm_client_" + std::to_string(workerIndex) + ".log", std::ios::app);

        // Initialize the client
        RainStormClient client(worker, port, client_log_file);

        // Send the task to the worker
        int result = client.send_rainstorm_file(partition, dest_file, op1, x1_param, op2, x2_param, globalCategoryCounts);

        if (result == 0) {
            log_file << "Worker " << worker << " completed task for partition: " 
                     << partition << std::endl;
        } else {
            log_file << "Error: Worker " << worker << " failed to process partition: " 
                     << partition << std::endl;
        }
    };

    // Vector to hold threads
    std::vector<std::thread> threads;

    // Assign partitions to workers in a round-robin manner
    int workerIndex = 0;
    for (const auto& partition : partitionFiles) {
        const std::string& worker = workers[workerIndex].first;
        int port = 8090 + workers[workerIndex].second;

        // Start a new thread for each task
        threads.emplace_back(task, partition, worker, port, workerIndex);

        // Move to the next worker (round-robin)
        workerIndex = (workerIndex + 1) % workers.size();
    }

    // Wait for all threads to finish
    for (auto& t : threads) {
        if (t.joinable()) {
            t.join();
        }
    }

    std::cout << "All partitions processed successfully." << std::endl;

    // Print the final global category counts

    if (!globalCategoryCounts.empty()) {
        std::cout << "\nGlobal Category Counts:\n";

        // Map to store total counts for each category
        std::unordered_map<std::string, int> totalCategoryCounts;

        for (const auto& [worker, categories] : globalCategoryCounts) {
            std::cout << "Worker: " << worker << std::endl;
            for (const auto& [category, count] : categories) {
                std::cout << "  Category: " << category << " -> Count: " << count << std::endl;

                // Aggregate counts into the total map
                totalCategoryCounts[category] += count;
            }
        }

        // Output total counts for each category
        std::cout << "\nTotal Category Counts:\n";
        for (const auto& [category, total_count] : totalCategoryCounts) {
            std::cout << "  Category: " << category << " -> Total Count: " << total_count << std::endl;
        }
    }
}