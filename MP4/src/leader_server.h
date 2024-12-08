#ifndef LEADER_SERVER_H
#define LEADER_SERVER_H

#include <iostream>
#include <vector>
#include <map>
#include <string>
#include <fstream>
#include <functional>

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
    // Constructor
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
    void handle_failure(const std::string& failed_worker);

    // Distribute files into /filename/partitionX.txt with 5 equal parts
    void distributeFiles(const std::string& sourceFilePath);

    void assignWorks(const std::string& src_file, 
                                const std::string& dest_file, 
                                const std::string& op1, 
                                const std::string& x1_param, 
                                const std::string& op2, 
                                const std::string& x2_param);
};

#endif // LEADER_SERVER_H