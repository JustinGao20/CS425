// C++ program to illustrate the client application in the
// socket programming
#include <cstring>
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sstream>
#include <vector>

int main(int argc, char* argv[])
{
    // creating a vector of IPs
    std::vector<std::string> serverIPs = {"192.168.0.253", "192.168.0.125"};

    // extracting command from the user
    std::stringstream command;
    const char* commandchar;
    for(int i = 1; i < argc; i++){
        command << argv[i] << " ";
    }
    std::string commandstring = command.str();
    commandchar = commandstring.c_str();

    for(int i = 0; i < 2; i++) {
        // creating socket
        int clientSocket = socket(AF_INET, SOCK_STREAM, 0);

        // specifying address 1
        sockaddr_in serverAddress;
        serverAddress.sin_family = AF_INET;
        serverAddress.sin_port = htons(8080);
        serverAddress.sin_addr.s_addr = inet_addr(serverIPs[i].c_str());
        // serverAddress.sin_addr.s_addr = inet_addr("192.168.0.253");
        // sending connection request
        connect(clientSocket, (struct sockaddr*)&serverAddress, sizeof(serverAddress));

        // sending command
        send(clientSocket, commandchar, strlen(commandchar), 0);

        //receiving results from server
        char receivebuffer[4096];
        int bytereads = recv(clientSocket, receivebuffer, sizeof(receivebuffer), 0);
        if(bytereads > 0) {
            std::cout << "Server Output:\n" << receivebuffer << std::endl;
        } else {
            continue;
        }

        // closing socket
        close(clientSocket);
    }
    return 0;
}