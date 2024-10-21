#ifndef TCP_SENDER_H
#define TCP_SENDER_H

#include <string>
#include <iostream>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <netdb.h>
#include <cstring>

class TCP_Sender {
public:
    TCP_Sender();
    ~TCP_Sender();

    int TCP_send(const std::string &message, const std::string &hostname, const std::string &port);  // Send message via TCP
    std::string get_addr(const std::string &hostname);  // Helper function to resolve hostnames to IP addresses

private:
    int sockfd;
    struct sockaddr_in server_addr;
};

#endif // TCP_SENDER_H
