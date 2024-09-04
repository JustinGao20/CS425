#include <iostream>
#include <cstring>
#include <netinet/in.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstdio>
#include <memory>
#include <sstream>
#include <vector>

using namespace std;

// Helper function to split a command into parts based on space
vector<string> splitCommand(const string& command) {
    vector<string> result;
    istringstream iss(command);
    string word;
    while (iss >> word) {
        result.push_back(word);
    }
    return result;
}

int main() {
    int serverSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (serverSocket < 0) {
        cerr << "Error creating socket" << endl;
        return 1;
    }

    sockaddr_in serverAddress;
    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(8080);
    serverAddress.sin_addr.s_addr = INADDR_ANY;

    if (bind(serverSocket, (struct sockaddr*)&serverAddress, sizeof(serverAddress)) < 0) {
        cerr << "Error binding socket" << endl;
        close(serverSocket);
        return 1;
    }

    listen(serverSocket, 5);
    cout << "Server listening on port 8080..." << endl;

    int clientSocket = accept(serverSocket, nullptr, nullptr);
    if (clientSocket < 0) {
        cerr << "Error accepting connection" << endl;
        close(serverSocket);
        return 1;
    }
    cout << "Client connected." << endl;

    while (true) {
        char buffer[1024] = {0};
        int bytesRead = recv(clientSocket, buffer, sizeof(buffer), 0);
        if (bytesRead > 0) {
            buffer[bytesRead] = '\0';  // Null-terminate the received string
            string command(buffer);
            cout << "Received grep command from client: " << command << endl;

            // Split the command to extract the file name
            vector<string> commandParts = splitCommand(command);
            if (commandParts.empty()) {
                cerr << "Invalid command format" << endl;
                break;
            }
            string fileName = commandParts.back();  // Last part is the file name

            // Execute the grep command and capture the output
            shared_ptr<FILE> pipe(popen(command.c_str(), "r"), pclose);
            if (!pipe) {
                cerr << "popen() failed" << endl;
                break;
            }

            stringstream fullResult;
            char result[1024];
            int lineCount = 0;

            // Read and process each line of the command output
            while (fgets(result, sizeof(result), pipe.get()) != nullptr) {
                lineCount++;
                fullResult << "File: " << fileName << " Line " << lineCount << ": " << result;  // Add file name and line count
            }

            // Append summary information
            fullResult << "\nTotal matching lines: " << lineCount << "\n";

            // Print the full result for reference
            cout << "Full command output:\n" << fullResult.str() << endl;

            // Send the full output to the client at once
            send(clientSocket, fullResult.str().c_str(), fullResult.str().size(), 0);

        } else if (bytesRead == 0) {
            cout << "Connection closed by client" << endl;
            break;
        } else {
            cerr << "Error receiving message" << endl;
            break;
        }
    }

    close(clientSocket);
    close(serverSocket);

    return 0;
}
