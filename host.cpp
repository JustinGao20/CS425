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
        cout << "socket error" << endl;
        close(serverSocket);
        return 1;
    }
    int opt = 1;
    if (setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        cout << "setsockopt error" << endl;
        close(serverSocket);
        return 1;
    }
    sockaddr_in serverAddress;
    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(8080);
    serverAddress.sin_addr.s_addr = INADDR_ANY;
    if (bind(serverSocket, (struct sockaddr*)&serverAddress, sizeof(serverAddress)) < 0) {
        cout << "bind error" << endl;
        close(serverSocket);
        return 1;
    }
    if (listen(serverSocket, 5) < 0) {
        cout << "listen error" << endl;
        close(serverSocket);
        return 1;
    };
    cout << "VM listening......" << endl;
    while (true) {
        int clientSocket = accept(serverSocket, NULL, NULL);
        if (clientSocket < 0) {
            cout << "accept error" << endl;
            break;
        }
        cout << "received connection" << endl;
        char buffer[1024] = {0};
        int bytesRead = recv(clientSocket, buffer, sizeof(buffer), 0);
        if (bytesRead > 0) {
            buffer[bytesRead] = '\0';
            string command(buffer);
            cout << "received command: " << command << endl;
            string fileName = "vm10.log";
            string fullCommand = command + " " + fileName;
            // https://stackoverflow.com/questions/44610978/popen-writes-output-of-command-executed-to-cout
            shared_ptr<FILE> pipe(popen(fullCommand.c_str(), "r"), pclose);
            if (!pipe) {
                cout << "popen error" << endl;
                close(clientSocket);
                break;
            }
            stringstream fullResult;
            char result[1024];
            int lineCount = 0;
            while (fgets(result, sizeof(result), pipe.get()) != NULL) {
                lineCount++;
                fullResult << result;
            }
            fullResult << "Total Matching Lines: " << lineCount << " File Name: " << fileName;
            send(clientSocket, fullResult.str().c_str(), fullResult.str().size(), 0);
        } else if (bytesRead == 0) {
            cout << "connection closed" << endl;
            continue;
        } else {
            cout << "error receiving message" << endl;
            break;
        }
        close(clientSocket);
    }
    close(serverSocket);
    return 0;
    return 0;
}
