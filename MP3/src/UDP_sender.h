#ifndef UDP_SENDER_H
#define UDP_SENDER_H

#include <iostream>
#include <cstring>
#include <cstdlib>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <netdb.h>
#include <string>

using namespace std;

class UDP_Sender {
public:
    // initializes the UDP sender with a hostname and port
    UDP_Sender();

    // closes the socket when the object is destroyed
    ~UDP_Sender();

    // send a UDP message
    int UDP_send(const string &message, const string &hostname, const string &port);

private:
    // socket file descriptor
    int sockfd;

    // server address struct
    struct sockaddr_in server_addr;

    // resolve hostname to an IP address
    std::string get_addr(const std::string &hostname);
};

#endif  // UDP_SENDER_H

