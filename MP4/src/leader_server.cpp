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
#include <unordered_set>
namespace fs = std::filesystem;

LeaderServer::~LeaderServer() {
    log_file << "Cleaning up LeaderServer resources..." << std::endl;

    // Ensure all threads in activeThreads are either joined or detached
    for (auto& [worker, thread] : activeThreads) {
        if (thread.joinable()) {
            log_file << "Joining thread for worker: " << worker << std::endl;
            thread.join();
        }
    }
    activeThreads.clear();

    log_file << "LeaderServer cleanup complete." << std::endl;
}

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

    globalSrcFile = src_file;
    globalDestFile = dest_file;
    globalOp1 = op1;
    globalX1Param = x1_param;
    globalOp2 = op2;
    globalX2Param = x2_param;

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
        handle_failure(worker, node_id);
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


void LeaderServer::handle_failure(const std::string& failed_worker, int failed_worker_id) {
    log_file << "Worker " << failed_worker << " failed. Checking for active tasks..." << std::endl;
    std::string failedPartition;
    bool has_active_task = false;
    {
        std::lock_guard<std::mutex> lock(assign_mutex);

        // Stop the thread associated with the failed worker
        auto thread_it = activeThreads.find(failed_worker);
        if (thread_it != activeThreads.end()) {
            if (thread_it->second.joinable()) {
                thread_it->second.detach(); // Ensure the thread is properly detached
            }
            activeThreads.erase(thread_it); // Remove the thread from the map
            has_active_task = true;
        }

        // Find the partition assigned to the failed worker
        auto partition_it = std::find_if(partitionAssignments.begin(), partitionAssignments.end(),
                                         [&failed_worker](const auto& entry) {
                                             return entry.second == failed_worker;
                                         });
        if (partition_it != partitionAssignments.end()) {
            failedPartition = partition_it->first;
            partitionAssignments.erase(partition_it);
        }
    }

    if (!has_active_task || failedPartition.empty()) {
        log_file << "No active task or partition for failed worker: " << failed_worker << std::endl;
        return;
    }

    if (globalOp1 == "filter.exe" && globalOp2 == "extract.exe") {
        const std::string results_file = "Log/APP1_results.txt";
        const std::string duplicate_file = "Log/APP1_duplicate.txt";

        std::ifstream input_file(results_file);
        std::ofstream duplicate_output(duplicate_file, std::ios::app);

        if (!input_file.is_open() || !duplicate_output.is_open()) {
            log_file << "Error: Unable to open files for cleanup." << std::endl;
            return;
        }
        std::string line;
        while (std::getline(input_file, line)) {
            if (line.find("WORKER: " + std::to_string(failed_worker_id)) != std::string::npos) {
                duplicate_output << line << "\n";
            }
        }
        duplicate_output.close();
    }


    {
        std::lock_guard<std::mutex> lock(assign_mutex);
        if (globalCategoryCounts.find(std::to_string(failed_worker_id)) != globalCategoryCounts.end()) {
            globalCategoryCounts.erase(std::to_string(failed_worker_id));
            log_file << "Removed global category counts for failed worker: " << failed_worker_id << std::endl;
        }
    }
    
    // Reschedule the partition
    std::pair<std::string, int> new_worker;
    {
        std::lock_guard<std::mutex> lock(assign_mutex);

        auto worker_it = std::find_if(workers.begin(), workers.end(),
                                  [this, &failed_worker](const auto& worker_entry) {
                                      const std::string& worker_name = worker_entry.first;
                                      return worker_name != failed_worker &&
                                             activeThreads.find(worker_name) == activeThreads.end(); // Not active
                                  });
        if (worker_it != workers.end()) {
            new_worker = *worker_it; // Assign the entire pair (name and port)
            partitionAssignments[failedPartition] = new_worker.first;
        } else {
            log_file << "No available workers to reschedule partition: " << failedPartition << std::endl;
            return;
        }
    }

    int port = 8090 + new_worker.second; // Use the port from the pair

    log_file << "Rescheduling partition: " << failedPartition << " to worker: " << new_worker.first << " on port: " << port << std::endl;

    // Resend the partition
    std::thread new_task([=, this]() {
        std::ofstream client_log_file("rainstorm_client_" + new_worker.first + ".log", std::ios::app);
        RainStormClient client(new_worker.first, port, client_log_file);

        int result = client.send_rainstorm_file(failedPartition, globalDestFile, globalOp1, globalX1Param, globalOp2, globalX2Param, globalCategoryCounts);

        if (result == 1) {
            log_file << "Worker " << new_worker.first << " completed rescheduled task for partition: " << failedPartition << std::endl;

            {
                std::lock_guard<std::mutex> lock(cv_mutex);
                completedTasks++;
                if (completedTasks == numPartitions) {
                    cv_all_done.notify_all();
                }
            }
        } else {
            log_file << "Error: Worker " << new_worker.first << " failed to process rescheduled partition: " << failedPartition << std::endl;
        }
    });

    {
        std::lock_guard<std::mutex> lock(assign_mutex);
        activeThreads[new_worker.first] = std::move(new_task);
    }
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

    completedTasks = 0;
    int workerIndex = 0;

    for (const auto& partition : partitionFiles) {
        const std::string& worker = workers[workerIndex].first;
        int port = 8090 + workers[workerIndex].second;

        {
            std::lock_guard<std::mutex> lock(assign_mutex);
            partitionAssignments[partition] = worker;
        }

        // Create and track a thread for the task
        activeThreads[worker] = std::thread([=, this]() {
            std::ofstream client_log_file("rainstorm_client_" + worker + ".log", std::ios::app);
            RainStormClient client(worker, port, client_log_file);

            int result = client.send_rainstorm_file(partition, dest_file, op1, x1_param, op2, x2_param, globalCategoryCounts);

            if (result == 1) {
                log_file << "Worker " << worker << " completed task for partition: " << partition << std::endl;

                {
                    std::lock_guard<std::mutex> lock(cv_mutex);
                    completedTasks++;
                    if (completedTasks == numPartitions) {
                        cv_all_done.notify_all();
                    }
                }
            } else {
                log_file << "Error: Worker " << worker << " failed to process partition: " << partition << std::endl;
            }
        });

        workerIndex = (workerIndex + 1) % workers.size();
    }

    // Wait for all tasks to complete
    {
        std::unique_lock<std::mutex> lock(cv_mutex);
        cv_all_done.wait(lock, [this]() { return completedTasks == numPartitions; });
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

    remove_duplicates_from_results();
}

void LeaderServer::remove_duplicates_from_results() {
    const std::string results_file = "Log/APP1_results.txt";
    const std::string duplicate_file = "Log/APP1_duplicate.txt";

    std::unordered_set<std::string> duplicate_lines;

    // Step 1: Load duplicate lines into a set
    std::ifstream dup_input(duplicate_file);
    if (!dup_input.is_open()) {
        std::cerr << "Error: Unable to open duplicate file." << std::endl;
        return;
    }

    std::string line;
    while (std::getline(dup_input, line)) {
        duplicate_lines.insert(line);
    }
    dup_input.close();

    // Step 2: Filter APP1_results.txt and remove duplicate lines
    std::ifstream results_input(results_file);
    if (!results_input.is_open()) {
        std::cerr << "Error: Unable to open results file." << std::endl;
        return;
    }

    std::ofstream temp_output("Log/APP1_results_cleaned.txt");
    if (!temp_output.is_open()) {
        std::cerr << "Error: Unable to create temporary results file." << std::endl;
        return;
    }

    while (std::getline(results_input, line)) {
        if (duplicate_lines.find(line) == duplicate_lines.end()) {
            // Write back only non-duplicate lines
            temp_output << line << "\n";
        }
    }

    results_input.close();
    temp_output.close();

    // Step 3: Replace the original results file with the cleaned file
    fs::remove(results_file);                      // Remove the original file
    fs::rename("Log/APP1_results_cleaned.txt", results_file); // Rename the cleaned file

    std::cout << "Removed duplicate lines from results successfully." << std::endl;
}
