#include <cstring>
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sstream>
#include <vector>
#include <thread>
#include <map>

using namespace std;

//declare a function that used in each thread, the fucntion initilize connection to each server and send over the grep command
//reference resources: https://www.geeksforgeeks.org/socket-programming-in-cpp/

void initilizeConnectionAndSendCommand(const string& serverIP, const int& VMnumber, const string& userCommand){

    int clientSocket = socket(AF_INET, SOCK_STREAM, 0);

    sockaddr_in serverAddress;
    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(8080);
    serverAddress.sin_addr.s_addr = inet_addr(serverIP.c_str());

    //bind to the server socket, 
    // reference resources: https://pubs.opengroup.org/onlinepubs/007904975/functions/connect.html
    if(connect(clientSocket, (struct sockaddr*)&serverAddress, sizeof(serverAddress)) != 0){
        cout << "Failed to connect to server: " << serverIP << " VMnumber: " << VMnumber << endl;
    } else {
        send(clientSocket, userCommand.c_str(), userCommand.length(), 0);
        // reference resources: https://pubs.opengroup.org/onlinepubs/007904975/functions/recv.html
        //receiving data from the server
        int readbytes = 0;

        while (true) {
            char receivebuffer[1024] = {};
            readbytes = recv(clientSocket, receivebuffer, sizeof(receivebuffer), 0);
            if(readbytes > 0) {
                cout << "Server output from " << serverIP << " VMnumber: " << VMnumber << "\n" << receivebuffer << endl;
            } else if(readbytes == 0) {
                cout << "Connection Closed By: " << serverIP << " VMnumber: " << VMnumber << "\n" << endl;
                break;
            } else {
                cout << "Fail to get server output from " << serverIP << " VMnumber: " << VMnumber << endl;
                break;
            }
        }  
    }
    close(clientSocket);
}

int main(int argc, char* argv[]) {
    //reference resources: https://www.geeksforgeeks.org/how-to-create-a-dictionary-in-cpp/
    map<int, std::string> serverIPs;
    serverIPs.insert(make_pair(1, "172.22.158.155"));
    serverIPs.insert(make_pair(2, "172.22.94.155"));
    serverIPs.insert(make_pair(3, "172.22.156.156"));
    serverIPs.insert(make_pair(4, "172.22.158.156"));
    serverIPs.insert(make_pair(5, "172.22.94.156"));
    serverIPs.insert(make_pair(6, "172.22.156.157"));
    serverIPs.insert(make_pair(7, "172.22.158.157"));
    serverIPs.insert(make_pair(8, "172.22.94.157"));
    serverIPs.insert(make_pair(9, "172.22.156.158"));
    serverIPs.insert(make_pair(10, "172.22.158.158"));

    std::stringstream command;
    for (int i = 1; i < argc; i++) {
        command << argv[i] << " ";
    }
    std::string commandstring = command.str();

    std::vector<std::thread> threads(serverIPs.size());
    int i = 0;
    for (const auto& [key, ip]: serverIPs){
        threads[i] = std::thread(initilizeConnectionAndSendCommand, ip, key, commandstring);
        i++;
    }

    for (auto& thread : threads) {
        thread.join();
    }
    return 0;
}