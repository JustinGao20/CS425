#include <cstring>
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sstream>
#include <vector>
#include <thread>

using namespace std;

//declare a function that used in each thread, the fucntion initilize connection to each server and send over the grep command
//reference resources: https://www.geeksforgeeks.org/socket-programming-in-cpp/

void initilizeConnectionAndSendCommand(const string& serverIP, const string& userCommand){

    int clientSocket = socket(AF_INET, SOCK_STREAM, 0);

    sockaddr_in serverAddress;
    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(8080);
    serverAddress.sin_addr.s_addr = inet_addr(serverIP.c_str());

    //bind to the server socket, 
    // reference resources: https://pubs.opengroup.org/onlinepubs/007904975/functions/connect.html
    if(connect(clientSocket, (struct sockaddr*)&serverAddress, sizeof(serverAddress)) != 0){
        cout << "Failed to connect to server: " << serverIP << endl;
    } else {
        send(clientSocket, userCommand.c_str(), userCommand.length(), 0);
        //receiving data from the server
        char receivebuffer[4096];
        // reference resources: https://pubs.opengroup.org/onlinepubs/007904975/functions/recv.html
        int readbytes;
        
        readbytes = recv(clientSocket, receivebuffer, sizeof(receivebuffer), 0);
        if (readbytes > 0) {
            cout << "Server output from " << serverIP << receivebuffer << endl;
        } else {
            cout << "Fail to get server output from " << serverIP << endl;
        }
    }
    close(clientSocket);
}

// void connectAndSend(const std::string& serverIP, const std::string& commandstring) {
//     int clientSocket = socket(AF_INET, SOCK_STREAM, 0);

//     sockaddr_in serverAddress;
//     serverAddress.sin_family = AF_INET;
//     serverAddress.sin_port = htons(8080);
//     serverAddress.sin_addr.s_addr = inet_addr(serverIP.c_str());

//     if (connect(clientSocket, (struct sockaddr*)&serverAddress, sizeof(serverAddress)) == 0) {
//         send(clientSocket, commandstring.c_str(), commandstring.length(), 0);

//         char receivebuffer[4096];
//         int bytereads = recv(clientSocket, receivebuffer, sizeof(receivebuffer) - 1, 0);
//         if (bytereads > 0) {
//             receivebuffer[bytereads] = '\0';
//             std::cout << "Server Output from " << serverIP << ":\n" << receivebuffer << std::endl;
//         } else {
//             std::cerr << "No data received from server: " << serverIP << std::endl;
//         }
//     } else {
//         std::cerr << "Failed to connect to server: " << serverIP << std::endl;
//     }
//     close(clientSocket);
// }

int main(int argc, char* argv[]) {
    std::vector<std::string> serverIPs = {
        "172.22.158.155", // VM1
        "172.22.94.155",  // VM2
        "172.22.156.156", // VM3 
        "172.22.158.156", // VM4
        "172.22.94.156",  // VM5
        "172.22.156.157", // VM6
        "172.22.158.157", // VM7
        "172.22.94.157",  // VM8
        "172.22.156.158", // VM9
        "172.22.158.158"  // VM10
        };
    std::stringstream command;
    for (int i = 1; i < argc; i++) {
        command << argv[i] << " ";
    }
    std::string commandstring = command.str();
    std::vector<std::thread> threads;
    for (const auto& ip : serverIPs) {
        threads.emplace_back(initilizeConnectionAndSendCommand, ip, commandstring);
    }
    for (auto& thread : threads) {
        thread.join();
    }
    return 0;
}
