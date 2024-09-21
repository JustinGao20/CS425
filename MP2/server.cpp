#include<iostream>
#include <unistd.h>
#include <regex>
#include <string>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>


using namespace std;

#define PORT "3451"
#define BACKLOG 10
#define MAXDATASIZE 500
#define BUFFERSIZE 100

void *get_in_addr(struct sockaddr *sa){
    if (sa->sa_family == AF_INET) {
        return &(((struct sockaddr_in*)sa)->sin_addr);
    }

    return &(((struct sockaddr_in6*)sa)->sin6_addr);
}

char* executeGrep(const char *command){
    char buffer[BUFFERSIZE];

    // execute grep command
    FILE *pipeFile = popen(command, "r");
    if(pipeFile == NULL){
        cerr<<"Grep command failed\n";
        return NULL;
    }

    string result = "";

    // write output from pipe to buffer
    while(fgets(buffer, BUFFERSIZE-1, pipeFile)){
        result += buffer;
    }

    char* output = new char[result.length() + 1];
    strcpy(output, result.c_str());

    return output;
}

int setupSocket(char port[]) {
    struct addrinfo hints, *res, *tmp;
    int socketfd, status;
    
    memset(&hints, 0, sizeof(hints));
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_family = AF_INET;
    hints.ai_flags = AI_PASSIVE;

    if((status = getaddrinfo(NULL, port, &hints, &res)) != 0){
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(status));
    }

    tmp = res;
    
    while(tmp){

        if((socketfd = socket(tmp->ai_family, tmp->ai_socktype, tmp->ai_protocol)) == -1){
            perror("server: socket");
            tmp = tmp->ai_next;
            continue;
        }

        if(bind(socketfd, tmp->ai_addr, tmp->ai_addrlen) == -1){
            close(socketfd);
            perror("server: socket");
            tmp = tmp->ai_next;
            continue;
        }

        break;
    }

    freeaddrinfo(res);

    if(tmp == NULL){
        fprintf(stderr, "server: failed to bind\n");
        exit(1);
    }

    return socketfd;
}

int acceptClientConnection(int socketfd){

    char clinetIp[INET6_ADDRSTRLEN];
    struct sockaddr_storage clientAddress;
    socklen_t sin_size = sizeof clientAddress;
    int new_fd = accept(socketfd, (struct sockaddr *)&clientAddress, &sin_size);

    if(new_fd != -1){
        inet_ntop(clientAddress.ss_family, get_in_addr((struct sockaddr *)&clientAddress),
        clinetIp, sizeof clinetIp);
        printf("server: got connection from %s\n", clinetIp);
    }

    return new_fd;
}

void handleClient(int clientfd) {

    char buf[MAXDATASIZE];
    memset(buf, 0, sizeof(buf));
    int numbytes;

    if ((numbytes = recv(clientfd, buf, MAXDATASIZE-1, 0)) == -1){
        perror("receive");
    }
    printf("size = %d", numbytes);
    buf[numbytes] = '\0';
    printf("command received from client => %s", buf);
    char *output = executeGrep(buf);

    // send grep output back to client
    if((numbytes = send(clientfd, output, strlen(output), 0)) == -1){
        perror("send");
    }
    
    close(clientfd);
}

int main (int argc, char *argv[]) {
   
   
    int socketfd = setupSocket(argv[1]);

    if(listen(socketfd, BACKLOG) == -1){
        perror("listen");
        exit(1);
    }

    printf("\nserver: waiting for connections...\n");

    while(1) {

        int clientfd = acceptClientConnection(socketfd);
        
        if(clientfd == -1){
            perror("accept");
            continue;
        }
        
        if (!fork()) { // this is the child process
            close(socketfd); // child doesn't need the listener
            handleClient(clientfd);
            exit(0); // exit from parent
        }
        close(clientfd); 
    }
    
    return 1;
}