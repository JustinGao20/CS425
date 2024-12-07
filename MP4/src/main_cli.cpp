#include "node.h"
#include "file_system.h"

std::ofstream log_file;

void Node::command_loop() {
    std::string command;
    bool joined = false;

    while (true) {
        std::cout << "Enter command: ";
        std::getline(std::cin, command);

        if (command == "list_mem") {
            list_mem();
        } else if (command == "list_self") {
            list_self();
        } else if (command == "join") {
            if (!joined) {
                stop_thread = false;
                if (join() == 0) {
                    std::cout << "Successfully joined the group." << std::endl;
                    joined = true;
                    // Start the ping-ack loop in a separate thread after a successful join
                    std::thread ping_ack_thread(&Node::ping_ack_loop, this);
                    ping_ack_thread.detach();
                } else {
                    std::cout << "Failed to join the group." << std::endl;
                }
            } else {
                std::cout << "Already joined the group." << std::endl;
            }
        } else if (command == "leave") {
            leave();
            joined = false;
        } else if (command == "enable_sus") {
            enable_sus();
        } else if (command == "disable_sus") {
            disable_sus();
        } else if (command == "status_sus") {
            status_sus();
        } else if (command == "list_sus") {
            list_sus();
        } else if (command.rfind("create ", 0) == 0) {
            // Create command format: create <localfilename> <HyDFSfilename>
            std::istringstream iss(command);
            std::string localfilename, HyDFSfilename;
            iss >> command >> localfilename >> HyDFSfilename; // Extract filenames
            if (localfilename.empty() || HyDFSfilename.empty()) {
                std::cout << "Usage: create <localfilename> <HyDFSfilename>" << std::endl;
            } else {
                if (_fs->create_file(localfilename, HyDFSfilename) < 0) {
                    std::cout << "Failed to create file " << HyDFSfilename << "." << std::endl;
                } else {
                    std::cout << "File " << HyDFSfilename << " created successfully from " << localfilename << "." << std::endl;
                }
            }
        } else if (command.rfind("get ", 0) == 0) {
            // Get command format: get <HyDFSfilename> <localfilename>
            std::istringstream iss(command);
            std::string HyDFSfilename, localfilename;
            iss >> command >> HyDFSfilename >> localfilename; // Extract filenames

            if (HyDFSfilename.empty() || localfilename.empty()) {
                std::cout << "Usage: get <HyDFSfilename> <localfilename>" << std::endl;
            } else {
                if (_fs->get_file(HyDFSfilename, localfilename) == 0) {
                    std::cout << "File " << HyDFSfilename << " retrieved successfully to " << localfilename << "." << std::endl;
                } else {
                    std::cout << "Failed to retrieve file " << HyDFSfilename << "." << std::endl;
                }
            }
        } else if (command.rfind("getfromreplica ", 0) == 0) {
            std::istringstream iss(command);
            int VMid;
            std::string HyDFSfilename, localfilename;
            iss >> command >> VMid >> HyDFSfilename >> localfilename;

            if (HyDFSfilename.empty() || localfilename.empty()) {
                std::cout << "Usage: getfromreplica <VMaddress> <HyDFSfilename> <localfilename>" << std::endl;
            } else {
                if (_fs->getfromreplica(VMid, HyDFSfilename, localfilename) == 0) {
                    std::cout << "File " << HyDFSfilename << " successfully retrieved from " << VMid << " as " << localfilename << std::endl;
                } else {
                    std::cout << "Failed to retrieve file " << HyDFSfilename << " from " << VMid << std::endl;
                }
            }
        } else if (command.rfind("append ", 0) == 0) {
            // Append command format: append <localfilename> <HyDFSfilename>
            std::istringstream iss(command);
            std::string localfilename, HyDFSfilename;
            iss >> command >> localfilename >> HyDFSfilename; // Extract filenames

            if (localfilename.empty() || HyDFSfilename.empty()) {
                std::cout << "Usage: append <localfilename> <HyDFSfilename>" << std::endl;
            } else {
                if (_fs->append_file(localfilename, HyDFSfilename) == 0) {
                    std::cout << "File " << localfilename << " appended successfully to " << HyDFSfilename << "." << std::endl;
                } else {
                    std::cout << "Failed to append file " << localfilename << " to " << HyDFSfilename << "." << std::endl;
                }
            }
        } else if (command.rfind("multiappend ", 0) == 0) {
            // Multiappend command format: multiappend <HyDFSfilename> <VMi> <localfilei> ... <VMj> <localfilej>
            std::istringstream iss(command);
            std::string HyDFSfilename;
            iss >> command >> HyDFSfilename;
            
            std::vector<int> vm_ids;
            std::vector<std::string> localfilenames;
            int vm_id;
            std::string localfilename;

            // Parse VM IDs and corresponding local file names
            while (iss >> vm_id >> localfilename) {
                vm_ids.push_back(vm_id);
                localfilenames.push_back(localfilename);
            }

            if (HyDFSfilename.empty() || vm_ids.empty() || localfilenames.empty()) {
                std::cout << "Usage: multiappend <HyDFSfilename> <VMi> <localfilei> ... <VMj> <localfilej>" << std::endl;
            } else {
                if (_fs->multiappend(HyDFSfilename, vm_ids, localfilenames) == 0) {
                    std::cout << "Multiappend completed successfully for " << HyDFSfilename << "." << std::endl;
                } else {
                    std::cout << "Failed to perform multiappend on " << HyDFSfilename << "." << std::endl;
                }
            } 
        } else if (command.rfind("ls ", 0) == 0) {
            std::string filename = command.substr(3);
            if (filename.empty()) {
                std::cerr << "Usage: ls <filename>" << std::endl;
            } else {
                int result = _fs->ls(filename);
                if (result != 0) {
                    std::cerr << "Error: Could not list locations for file " << filename << std::endl;
                }
            }
        } else if (command == "store") {
            int result = _fs->store();
            if (result != 0) {
                std::cerr << "Error: Could not list files stored on this machine." << std::endl;
            }
        } else if (command.rfind("merge ", 0) == 0) {
            std::istringstream iss(command);
            std::string filename;
            iss >> command >> filename;
            if (filename.empty()) {
                std::cout << "Usage: merge <filename>" << std::endl;
            } else {
                if (_fs->merge(filename) == 0) {
                    std::cout << "Merge completed successfully for " << filename << "." << std::endl;
                } else {
                    std::cout << "Failed to merge file " << filename << "." << std::endl;
                }
            }
        } else if (command == "list_mem_ids") {
            int result = _fs->list_mem_ids();
            if (result != 0) {
                std::cerr << "Error: Could not list membership IDs on the ring." << std::endl;
            }
        } else if (command.rfind("rainstorm", 0) == 0) {
            // std::istringstream iss(command);
            // std::string command, op1, op2, src_file, dest_file;
            // int num_tasks;
            // // rainstorm <op1> <op2> <src_file> <dest_file> <num_tasks> "X1" "X2"
            // iss >> command >> op1 >> op2 >> src_file >> dest_file >> num_tasks;

            // LeaderServer* leader_server = new LeaderServer(_log_file, num_tasks);
            // this->add_leader_server(leader_server);
            // leader_server->run(src_file, dest_file, num_tasks, op1, op2);
            // // also need to erase job after finish
            // std::cout << "RainStorm job submitted" << std::endl;
            std::istringstream iss(command);
            std::string keyword, op1, op2, src_file, dest_file;
            std::string x1_param, x2_param;
            int num_tasks;

            // Parse fixed fields
            iss >> keyword >> op1;

            // Parse X1 (parameter for op1) enclosed in quotes
            if (!iss.eof()) {
                std::getline(iss, x1_param, '"'); // Discard up to the first quote
                std::getline(iss, x1_param, '"'); // Extract X1
            } else {
                std::cerr << "Error: Missing parameter X1 in command." << std::endl;
                return;
            }

            // Continue parsing op2
            iss >> op2;

            // Parse X2 (parameter for op2) enclosed in quotes
            if (!iss.eof()) {
                std::getline(iss, x2_param, '"'); // Discard up to the first quote
                std::getline(iss, x2_param, '"'); // Extract X2
            } else {
                std::cerr << "Error: Missing parameter X2 in command." << std::endl;
                return;
            }

            // Parse remaining fields
            iss >> src_file >> dest_file >> num_tasks;

            // Log parsed input for debugging
            _log_file << "Parsed RainStorm Command:" << std::endl;
            _log_file << "  op1: " << op1 << ", X1: " << x1_param << std::endl;
            _log_file << "  op2: " << op2 << ", X2: " << x2_param << std::endl;
            _log_file << "  Source file: " << src_file << std::endl;
            _log_file << "  Destination file: " << dest_file << std::endl;
            _log_file << "  Number of tasks: " << num_tasks << std::endl;

            // Create and run the LeaderServer job
            std::unique_ptr<LeaderServer> leader_server = std::make_unique<LeaderServer>(_log_file, num_tasks);
            this->add_leader_server(leader_server.get());

            // Run the job
            leader_server->run(src_file, dest_file, num_tasks, op1, x1_param, op2, x2_param);

            std::cout << "RainStorm job completed successfully!" << std::endl;
        } else if (command == "exit") {
            break;
        } else {
            std::cout << "Unknown command. Please try again." << std::endl;
        }
    }
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: ./node <node_id>" << std::endl;
        return -1;
    }

    int node_id = std::atoi(argv[1]);
    if (node_id < 1 || node_id > 10) {
        std::cerr << "Error: Node ID must be between 1 and 10." << std::endl;
        return -1;
    }

    log_file.open("node" + std::to_string(node_id) + ".log", std::ios::trunc);
    if (!log_file.is_open()) {
        std::cerr << "Error: Unable to open log file." << std::endl;
        return 1;
    }

    // Create a node instance
    Node* node = new Node(node_id, PORT, log_file, nullptr);

    // Create a file_system instance
    file_system* fs = new file_system(node, node_id, log_file);

    node->set_file_system(fs);

    // Start the listener thread for incoming messages
    std::thread listener_thread(&Node::listen, node);
    listener_thread.detach();

    std::ofstream log_file("rainstorm_server.log", std::ios::app);
    RainStormServer server(8090 + node_id, "RainStormFiles", log_file);

    // Start the server in a separate thread
    std::thread server_thread([&server]() {
        try {
            server.start();
        } catch (const std::exception& e) {
            std::cerr << "Server error: " << e.what() << std::endl;
        }
    });

    // Start command loop for user interaction
    node->command_loop();

    return 0;
}
