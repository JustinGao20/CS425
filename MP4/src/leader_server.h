#ifndef LEADER_SERVER_H
#define LEADER_SERVER_H

#include <iostream>
#include <vector>
#include <map>
#include <string>
#include <fstream>
#include <functional>
#include <thread>
#include <mutex>
#include <atomic>
#include <condition_variable>

#include "rainstorm_client.h"

class LeaderServer {
private:
    std::vector<std::pair<std::string, int>> workers;  // List of worker addresses
    std::map<int, std::string> task_assignments;  // TaskID to worker mapping
    std::ofstream& log_file;
    int numPartitions;  // Fixed number of partitions

public:
    // Global shared category counts
    std::unordered_map<std::string, std::unordered_map<std::string, int>> globalCategoryCounts;
    std::unordered_map<std::string, std::string> partitionAssignments;
    std::unordered_map<std::string, std::thread> activeThreads;
    std::mutex assign_mutex;
    std::atomic<int> completedTasks; // Tracks the number of completed partitions
    std::condition_variable cv_all_done;
    std::mutex cv_mutex;

    std::string globalSrcFile;
    std::string globalDestFile;
    std::string globalOp1;
    std::string globalX1Param;
    std::string globalOp2;
    std::string globalX2Param;

    // Constructor
    ~LeaderServer();

    LeaderServer(std::ofstream& log, int num_tasks);

    // Add a new worker to the list
    void add_worker(const std::string& worker, int node_id);

    // Remove a worker from the list
    void delete_worker(const std::string& worker, int node_id);

    // Assign tasks to workers in a round-robin manner
    void run(const std::string& src_file, 
                       const std::string& dest_file, 
                       int num_tasks, 
                       const std::string& op1, 
                       const std::string& x1_param, 
                       const std::string& op2, 
                       const std::string& x2_param);

    // Handle worker failure and reschedule tasks
    void handle_failure(const std::string& failed_worker, int failed_worker_id);

    // Distribute files into /filename/partitionX.txt with 5 equal parts
    void distributeFiles(const std::string& sourceFilePath);

    void assignWorks(const std::string& src_file, 
                                const std::string& dest_file, 
                                const std::string& op1, 
                                const std::string& x1_param, 
                                const std::string& op2, 
                                const std::string& x2_param);

    void remove_duplicates_from_results();
};

#endif // LEADER_SERVER_H