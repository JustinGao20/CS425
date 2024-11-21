#include "leader_server.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <filesystem>
#include <vector>
#include <algorithm>

namespace fs = std::filesystem;

// Constructor for LeaderServer
LeaderServer::LeaderServer(std::ofstream& log, int num_tasks)
    : workers(), log_file(log), numPartitions(num_tasks) {}

// The top synthesis for the elader serve
void LeaderServer::run(const std::string& src_file, const std::string& dest_file, int num_tasks) {
   distributeFiles(src_file);
   assignWorks(src_file, dest_file);
}

// Add a new worker to the list
void LeaderServer::add_worker(const std::string& worker, int node_id) {
    if (std::find_if(workers.begin(), workers.end(),
        [&worker](const std::pair<std::string, int>& w) { return w.first == worker; }) == workers.end()) {
        workers.push_back({worker, node_id});
        log_file << "Added new worker: " << worker << std::endl;
    } else {
        log_file << "Worker " << worker << " already exists in the list." << std::endl;
    }
}

// Remove a worker from the list
void LeaderServer::delete_worker(const std::string& worker, int node_id) {
    auto it = std::remove_if(workers.begin(), workers.end(),
        [&worker](const std::pair<std::string, int>& w) { return w.first == worker; });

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
    // Open the source file in binary mode
    std::ifstream sourceFile("HyDFS/" + src_file, std::ios::binary);
    if (!sourceFile.is_open()) {
        log_file << "Error: Cannot open file: " << src_file << std::endl;
        return;
    }

    // Calculate file size
    sourceFile.seekg(0, std::ios::end);
    std::streamsize fileSize = sourceFile.tellg();
    sourceFile.seekg(0, std::ios::beg);

    if (fileSize <= 0) {
        log_file << "Error: File is empty or could not determine size: " << src_file << std::endl;
        return;
    }

    // Calculate the size of each partition
    std::streamsize partSize = fileSize / numPartitions;
    std::streamsize remainder = fileSize % numPartitions;

    // Buffer to store file data for each partition
    std::vector<char> buffer(partSize + (remainder > 0 ? 1 : 0)); // Allocate max needed buffer

    // Split file into partitions
    for (int partIndex = 1; partIndex <= numPartitions; ++partIndex) {
        std::streamsize currentPartSize = partSize + (partIndex <= remainder ? 1 : 0); // Adjust for remainder

        // Read the current part into the buffer
        sourceFile.read(buffer.data(), currentPartSize);

        // Create a new partition file
        std::string partitionFilePath = outputDir + "/partition" + std::to_string(partIndex) + ".txt";
        std::ofstream output_file(partitionFilePath, std::ios::binary);
        if (!output_file.is_open()) {
            log_file << "Error: Cannot create partition file: " << partitionFilePath << std::endl;
            continue;
        }

        // Write the buffer to the partition file
        output_file.write(buffer.data(), currentPartSize);
        output_file.close();

        log_file << "Created partition file: " << partitionFilePath
                 << " with size " << currentPartSize << " bytes" << std::endl;
    }
    sourceFile.close();
}


// Handle worker failure and reschedule tasks
void LeaderServer::handle_failure(const std::string& failed_worker) {
    log_file << "Worker " << failed_worker << " failed. Rescheduling tasks." << std::endl;
}

// Function to assign partitions to workers
void LeaderServer::assignWorks(const std::string& src_file, const std::string& dest_file) {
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

    if (partitionFiles.size() != static_cast<std::size_t>(numPartitions)) {
        log_file << "Error: Expected " << numPartitions << " partitions but found " 
                 << partitionFiles.size() << " in " << src_file << std::endl;
        return;
    }

    // Assign partitions to workers in a round-robin manner
    int workerIndex = 0;
    for (const auto& partition : partitionFiles) {
        const std::string& worker = workers[workerIndex].first;
        int port = 8090 + workers[workerIndex].second;
        // Send the partition to the worker

        std::ofstream log_file("rainstorm_client.log", std::ios::app);
        RainStormClient client(worker, port, log_file);
        client.send_rainstorm_file((src_file + "/" + partition), dest_file);

        // Log the assignment
        log_file << "Assigned partition: " << partition << " to worker: " << worker << std::endl;

        // Move to the next worker (round-robin)
        workerIndex = (workerIndex + 1) % workers.size();
    }
}

// Helper function to send a partition to a worker
// void LeaderServer::sendPartitionToWorker(const std::string& src_file, const std::string& dest_file, const std::string& worker, int port) {
//     // Open the partition file in binary mode
//     // std::ifstream partitionFile(partitionPath, std::ios::binary);
//     // if (!partitionFile.is_open()) {
//     //     log_file << "Error: Cannot open partition file: " << partitionPath << std::endl;
//     //     return;
//     // }

//     // // Read the content of the file into memory
//     // partitionFile.seekg(0, std::ios::end);
//     // std::streamsize fileSize = partitionFile.tellg();
//     // partitionFile.seekg(0, std::ios::beg);

//     // std::vector<char> fileBuffer(fileSize);
//     // if (!partitionFile.read(fileBuffer.data(), fileSize)) {
//     //     log_file << "Error: Failed to read partition file: " << partitionPath << std::endl;
//     //     return;
//     // }

//     std::ofstream log_file("rainstorm_client.log", std::ios::app);
//     RainStormClient client(worker, port, log_file);
//     client.send_rainstorm_file(src_file, dest_file);
//     // partitionFile.close();
// }