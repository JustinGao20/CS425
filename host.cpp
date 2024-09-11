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
  while(true) {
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
        buffer[bytesRead] = '\0';
        string command(buffer);
        cout << "Received grep pattern from client: " << command << endl;
        string fileName = "vm10.log";
        string fullCommand = command + " " + fileName;
        shared_ptr<FILE> pipe(popen(fullCommand.c_str(), "r"), pclose);
        if (!pipe) {
          cerr << "popen() failed" << endl;
          break;
        }
        stringstream fullResult;
        char result[1024];
        int lineCount = 0;
        while (fgets(result, sizeof(result), pipe.get()) != nullptr) {
          lineCount++;
        }
        fullResult << "\nTotal matching lines: " << lineCount << " File name: " << fileName << "\n";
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
  }
}
