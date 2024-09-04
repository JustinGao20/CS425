// C++ program to illustrate the client application in the socket programming
#include <cstring>
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sstream>
#include <vector>
#include <thread>

void connectAndSend(const std::string& serverIP, const std::string& commandstring) {
    int clientSocket = socket(AF_INET, SOCK_STREAM, 0);

    sockaddr_in serverAddress;
    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(8080);
    serverAddress.sin_addr.s_addr = inet_addr(serverIP.c_str());

    if (connect(clientSocket, (struct sockaddr*)&serverAddress, sizeof(serverAddress)) == 0) {
        send(clientSocket, commandstring.c_str(), commandstring.length(), 0);

        char receivebuffer[4096];
        int bytereads = recv(clientSocket, receivebuffer, sizeof(receivebuffer) - 1, 0);
        if (bytereads > 0) {
            receivebuffer[bytereads] = '\0';
            std::cout << "Server Output from " << serverIP << ":\n" << receivebuffer << std::endl;
        } else {
            std::cerr << "No data received from server: " << serverIP << std::endl;
        }
    } else {
        std::cerr << "Failed to connect to server: " << serverIP << std::endl;
    }
    close(clientSocket);
}

int main(int argc, char* argv[]) {
    std::vector<std::string> serverIPs = {"192.168.0.253", "192.168.0.125"};

    std::stringstream command;
    for (int i = 1; i < argc; i++) {
        command << argv[i] << " ";
    }
    std::string commandstring = command.str();
    std::vector<std::thread> threads;
    for (const auto& ip : serverIPs) {
        threads.emplace_back(connectAndSend, ip, commandstring);
    }
    for (auto& thread : threads) {
        thread.join();
    }

    return 0;
}
