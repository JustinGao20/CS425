#include "addr_util.h"
#include <iostream>
#include <netdb.h>
#include <arpa/inet.h>
#include <cstring>

std::string get_addr(const std::string& hostname) {
    struct addrinfo hints, *res;
    char ipaddr[INET6_ADDRSTRLEN];

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(hostname.c_str(), NULL, &hints, &res) != 0) {
        std::cerr << "getaddrinfo failed" << std::endl;
        return "";
    }

    struct sockaddr_in *ipv4 = (struct sockaddr_in *)res->ai_addr;
    inet_ntop(res->ai_family, &(ipv4->sin_addr), ipaddr, sizeof(ipaddr));
    freeaddrinfo(res);

    return std::string(ipaddr);
}
