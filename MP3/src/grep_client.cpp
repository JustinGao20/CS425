#include <iostream>
#include <unistd.h>
#include <cstring>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <sys/wait.h>
#include <fstream>
#include <map>
#include <sstream>
#include <vector>
#include <algorithm>
#include <chrono>
#include <errno.h>

using namespace std;
using namespace std::chrono;

#define PORT "3450"
#define BUFFERSIZE 100

map<string, string> hostname_to_vmlog;
ofstream error_log;

void *get_in_addr(struct sockaddr *sa)
{
    if (sa->sa_family == AF_INET) {
        return &(((struct sockaddr_in*)sa)->sin_addr);
    }
    return &(((struct sockaddr_in6*)sa)->sin6_addr);
}

int connectToServer(char hostname[], const char port[]){
    struct addrinfo hints, *service;
    char ipaddr[INET6_ADDRSTRLEN];

    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    
    int status;
    if((status = getaddrinfo(hostname, port, &hints, &service)) == -1){
        cerr<<"Error while resolving host name"<<endl;
        exit(1);
    }

    int sockfd;
    while(service){
        if((sockfd = socket(service->ai_family, service->ai_socktype, service->ai_protocol)) == -1){
            error_log << "client: socket error for " << hostname << ": " << strerror(errno) << endl;
            service = service->ai_next;
            exit(1);
        }

        if(connect(sockfd, service->ai_addr, service->ai_addrlen)==-1){
            error_log << "client: connect error for " << hostname << ": " << strerror(errno) << endl;
            service = service->ai_next;
            continue;
        }

        break;
    }

    if(service == NULL){
        error_log << "client: failed to connect to " << hostname << endl;
        return -1;
    }

    inet_ntop(service->ai_family, get_in_addr(service->ai_addr), ipaddr, sizeof ipaddr);

    return sockfd;
}

// get number of matching lines from servers output
int extractNumOfMatchingLines(char* buffer, int len){
    int i = len - 2;
    while (i >= 0 && isdigit(buffer[i])) {
        i--;
    }

    const char* numberPart = &buffer[i + 1];
    int number = atoi(numberPart);
    return number;
}

int sendGrepCommand(string server_hostname, string grep_command, string port, bool output_flag) {
    char hostname[server_hostname.size() + 1];
    strcpy(hostname, server_hostname.c_str());

    int sockfd = connectToServer(hostname, port.c_str());
    if (sockfd < 0) return -1;

    // send command to server
    send(sockfd, grep_command.c_str(), grep_command.size(), 0);

    char buffer[BUFFERSIZE];
    int bytes_received;
    int line_count = 0;

    if (output_flag) {
        // read output from the server
        bytes_received = recv(sockfd, buffer, sizeof(buffer)-1, 0);
        if (bytes_received > 0) {
            buffer[bytes_received] = '\0'; // Null-terminate the buffer
            try {
                line_count = extractNumOfMatchingLines(buffer, bytes_received);
                cout << "File " << hostname_to_vmlog[server_hostname] << " -> " << line_count << " matching lines." << endl;
            } catch (exception &e) {
                
                cerr << "Error converting result to line count: " << e.what() << endl;
                close(sockfd);
                return -1;
            }
        }
    }
    else {
        ofstream output_file("grep_output.txt", ios::out | ios::app | ios::binary);
        if (!output_file) {
            cerr << "Error opening file for writing: grep_output.txt" << endl;
            close(sockfd);
            return -1;
        }

        output_file << "File: " << hostname_to_vmlog[server_hostname] << " -> " << "\n";

        bool received_data = false;

        while ((bytes_received = recv(sockfd, buffer, BUFFERSIZE-1, 0)) > 0) {
            if (!received_data) {
            // Only log and print when we receive the first bytes
            output_file << "File: " << hostname_to_vmlog[server_hostname] << " -> " << "\n";
            received_data = true;
            }
            output_file.write(buffer, bytes_received);
            line_count += count(buffer, buffer + bytes_received, '\n');
        }


        if (received_data) {
            output_file << "\n\n";
            output_file.close();
            cout << "File: " << hostname_to_vmlog[server_hostname] << " -> " << line_count << " matching lines." << endl;
        } 
        else {
            // No data received from the server
            cout << "No data received from file: " << hostname_to_vmlog[server_hostname] << endl;
        }
    }

    close(sockfd);

    if (bytes_received < 0) {
        cerr << "Error receiving data from " << server_hostname << endl;
        return -1;
    }

    return line_count;
}

void runClient(vector<pair<string, string> >& servers, string& grep_command, bool output_flag) {
    vector<pid_t> pids;
    int num_servers = servers.size();

    int pipefd[2];
    if (pipe(pipefd) == -1) {
        perror("pipe");
        exit(EXIT_FAILURE);
    }

    for (const auto& server : servers) {
        pid_t pid = fork();

        if (pid < 0) {
            cerr << "Fork failed for " << server.first << endl;
            continue;
        }

        if (pid == 0) { // child process
            close(pipefd[0]);
            int line_count = sendGrepCommand(server.first, grep_command, server.second, output_flag);

            if (line_count >= 0) {
                write(pipefd[1], &line_count, sizeof(line_count));
            }
            close(pipefd[1]);

            exit(0); // Child process exits after handling the command
        } else { // parent process
            pids.push_back(pid); // Parent process stores PID of child
        }
    }

    int total_count = 0;
    close(pipefd[1]);

    for (int i = 0; i < num_servers; i++) {
        int line_count = 0;
        read(pipefd[0], &line_count, sizeof(line_count));
        total_count += line_count;
    }

    for (pid_t pid : pids) {
        waitpid(pid, NULL, 0); // parent process waits for all child processes to finish
    }
    close(pipefd[0]);

    cout << "\nTotal Line Count: " << total_count << endl;

}

/*
various supported patterns of grep command
./client grep "pattern"
./client -test grep "pattern"
./client -test grep -c "pattern"
./client -test grep -e [option] "regex"
 */

string constructGrep(int argc, char *argv[], bool &output_flag) {

    string grepCommand = "";
    
    string args[argc];

    // Convert each char* in argv to string
    for (int i = 0; i < argc; ++i) {
        args[i] = argv[i];
        if(args[i] == "-c"){
            output_flag = true;
        }
    }

    // Construct grep command to be sent to the server from these args
    if(argc>1 && args[1]=="-test"){
        for(int i=2;i<argc-1;i++){
            grepCommand += args[i]+" ";
        }
        grepCommand += "\"" + args[argc-1] + "\" ";
        grepCommand += "../../test_logs/*";
    } else {
        for(int i=1;i<argc-1;i++){
            grepCommand += args[i]+" ";
        }
        grepCommand += "\"" + args[argc-1] + "\" ";
        grepCommand += "../../logs/*";
    }

    return grepCommand;
    
}

int main(int argc, char *argv[]){
    vector<pair<string, string> > server_hostnames;
    server_hostnames.push_back(make_pair("fa24-cs425-4701.cs.illinois.edu", PORT));
    server_hostnames.push_back(make_pair("fa24-cs425-4702.cs.illinois.edu", PORT));
    server_hostnames.push_back(make_pair("fa24-cs425-4703.cs.illinois.edu", PORT));
    server_hostnames.push_back(make_pair("fa24-cs425-4704.cs.illinois.edu", PORT));
    server_hostnames.push_back(make_pair("fa24-cs425-4705.cs.illinois.edu", PORT));
    server_hostnames.push_back(make_pair("fa24-cs425-4706.cs.illinois.edu", PORT));
    server_hostnames.push_back(make_pair("fa24-cs425-4707.cs.illinois.edu", PORT));
    server_hostnames.push_back(make_pair("fa24-cs425-4708.cs.illinois.edu", PORT));
    server_hostnames.push_back(make_pair("fa24-cs425-4709.cs.illinois.edu", PORT));
    server_hostnames.push_back(make_pair("fa24-cs425-4710.cs.illinois.edu", PORT));

    hostname_to_vmlog["fa24-cs425-4701.cs.illinois.edu"] = "vm1.log";
    hostname_to_vmlog["fa24-cs425-4702.cs.illinois.edu"] = "vm2.log";
    hostname_to_vmlog["fa24-cs425-4703.cs.illinois.edu"] = "vm3.log";
    hostname_to_vmlog["fa24-cs425-4704.cs.illinois.edu"] = "vm4.log";
    hostname_to_vmlog["fa24-cs425-4705.cs.illinois.edu"] = "vm5.log";
    hostname_to_vmlog["fa24-cs425-4706.cs.illinois.edu"] = "vm6.log";
    hostname_to_vmlog["fa24-cs425-4707.cs.illinois.edu"] = "vm7.log";
    hostname_to_vmlog["fa24-cs425-4708.cs.illinois.edu"] = "vm8.log";
    hostname_to_vmlog["fa24-cs425-4709.cs.illinois.edu"] = "vm9.log";
    hostname_to_vmlog["fa24-cs425-4710.cs.illinois.edu"] = "vm10.log";


    ofstream output_file("grep_output.txt", ios::out | ios::binary);
    error_log.open("error.log", std::ios::app);
    if (!error_log.is_open()) {
        std::cerr << "Failed to open error log file" << std::endl;
        return 1;
    }

    bool output_flag; 
    string grep_command = constructGrep(argc, argv, output_flag);

    auto start = high_resolution_clock::now();

    runClient(server_hostnames, grep_command, output_flag);

    auto end = high_resolution_clock::now();

    auto duration = duration_cast<microseconds>(end - start).count();

    cout << "Total execution time: " << duration << " microseconds" << endl;

    error_log.close();

    return 0;
}
