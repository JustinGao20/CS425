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

int main() {
    int serverSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (serverSocket < 0) {
        cout << "Error creating socket" << endl;
        return 1;
    }
    int opt = 1;
    if (setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        cerr << "Error setting socket options" << endl;
        close(serverSocket);
        return 1;
    }
    sockaddr_in serverAddress;
    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(8080);
    serverAddress.sin_addr.s_addr = INADDR_ANY;
    if (bind(serverSocket, (struct sockaddr*)&serverAddress, sizeof(serverAddress)) < 0) {
        cout << "Error binding socket" << endl;
        close(serverSocket);
        return 1;
    }
    listen(serverSocket, 5);
    cout << "Host listening on port 8080..." << endl;

    while (true) {
        int clientSocket = accept(serverSocket, nullptr, nullptr);
        if (clientSocket < 0) {
            cerr << "Error accepting connection" << endl;
            continue;
        }
        cout << "Received Connection from Client" << endl;
        char buffer[1024] = {0};
        int bytesRead = recv(clientSocket, buffer, sizeof(buffer), 0);
        if (bytesRead > 0) {
            buffer[bytesRead] = '\0';
            string command(buffer);
            cout << "Received command from client: " << command << endl;
            string fileName = "vm10.log";
            string fullCommand = command + " " + fileName;
            shared_ptr<FILE> pipe(popen(fullCommand.c_str(), "r"), pclose);
            if (!pipe) {
                cerr << "popen() failed" << endl;
                close(clientSocket);
                continue;
            }
            stringstream fullResult;
            char result[1024];
            int lineCount = 0;
            while (fgets(result, sizeof(result), pipe.get()) != nullptr) {
                lineCount++;
                fullResult << "File: " << result;
            }
            fullResult << "Total matching lines: " << lineCount << " File name: " << fileName;
            send(clientSocket, fullResult.str().c_str(), fullResult.str().size(), 0);
        } else if (bytesRead == 0) {
            cout << "Connection closed by client" << endl;
        } else {
            cerr << "Error receiving message" << endl;
        }
        close(clientSocket);
    }
    close(serverSocket);
    return 0;
}
