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
    Node node(node_id, PORT, log_file);

    // Start the listener thread for incoming messages
    std::thread listener_thread(&Node::listen, &node);
    listener_thread.detach();

    // Start command loop for user interaction
    node.command_loop();

    return 0;
}
