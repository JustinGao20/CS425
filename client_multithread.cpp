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
#include <fstream>
#include <sys/time.h>

using namespace std;

int totalLines = 0;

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
        //track the total number of matching lines
        string lastpacket = "";
        string lastline = "";

        //reference resources: https://www.cprogramming.com/tutorial/lesson10.html
        //open a file
        string filename = "VM" + to_string(VMnumber) + ".output";
        ofstream log(filename);

        //check whether it is valid
        if(!log.is_open()) {
            cout << "Failed to open log file: " << filename << endl;
            close(clientSocket);
            return;
        }

        while (true) {
            char receivebuffer[1024] = {};
            readbytes = recv(clientSocket, receivebuffer, sizeof(receivebuffer) - 1, 0);
            if(readbytes > 0) {
                // cout << "Server output from " << serverIP << " VMnumber: " << VMnumber << "\n" << receivebuffer << endl;
                receivebuffer[readbytes] ='\0';
                log << receivebuffer;
                lastpacket = receivebuffer;
            } else if(readbytes == 0) {
                cout << "Connection Closed By: " << serverIP << " VMnumber: " << VMnumber << endl;
                break;
            } else {
                cout << "Fail to get server output from " << serverIP << " VMnumber: " << VMnumber << endl;
                break;
            }
        }  

        // Extract the last line from the last packet
        if (!lastpacket.empty()) {
            stringstream ss(lastpacket);
            string line;
            while (getline(ss, line)) {
                lastline = line;
            }
            // Output the last line of the last packet
            cout << lastline << endl;
            //Refereence source: https://www.geeksforgeeks.org/substring-in-cpp/
            //Reference source: https://www.geeksforgeeks.org/string-find-in-cpp/
            string numberoflines = "";
            size_t begin = 22;
            size_t end = lastline.find(" ", begin);
            numberoflines = lastline.substr(begin, end - begin);
            //cout << numberoflines << endl;
            totalLines += stoi(numberoflines);
        } 

        log.close();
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

    stringstream command;
    for (int i = 1; i < argc; i++) {
        command << argv[i] << " ";
    }
    string commandstring = command.str();

    vector<thread> threads(serverIPs.size());
    int i = 0;

    //reference resource: https://blog.csdn.net/shomy_liu/article/details/45110949
    struct timeval start;
    struct timeval end;
    double totaltimes = 0;

    gettimeofday(&start, NULL);

    //https://www.geeksforgeeks.org/how-to-create-a-dictionary-in-cpp/
    for (const auto& pair: serverIPs){
        threads[i] = thread(initilizeConnectionAndSendCommand, pair.second, pair.first, commandstring);
        i++;
    }

    for (auto& thread : threads) {
        thread.join();
    }

    gettimeofday(&end, NULL);
    totaltimes = (end.tv_sec - start.tv_sec) * 1000;
    totaltimes += (end.tv_usec - start.tv_usec) / 1000;

    cout << "Total Matching Lines for all VM: " << totalLines << endl;
    cout << "Total Programming Running Time: " << totaltimes << "ms" << endl;
    return 0;
}