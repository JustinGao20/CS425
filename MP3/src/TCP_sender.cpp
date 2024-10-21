#include "TCP_sender.h"

using namespace std;

TCP_Sender::TCP_Sender() {
    // Constructor to initialize the socket (TCP)
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        perror("Failed to create TCP socket");
        exit(1);
    }
}

TCP_Sender::~TCP_Sender() {
    close(sockfd);  // Close the TCP socket
}

int TCP_Sender::TCP_send(const string &message, const string &hostname, const string &port) {
    // Resolve the hostname to get the IP address
    string ip = get_addr(hostname);
    if (ip.empty()) {
        cerr << "Error while resolving host name" << endl;
        return -1;
    }

    // Setup the server address structure
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(std::stoi(port));
    inet_pton(AF_INET, ip.c_str(), &server_addr.sin_addr);

    // Connect to the server
    if (connect(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("TCP connection failed");
        return -1;
    }

    // Send the message
    if (send(sockfd, message.c_str(), message.length(), 0) < 0) {
        perror("TCP Send failed");
        return -1;
    } else {
        cout << "Message sent: " << message << endl;
        return 0;
    }
}

string TCP_Sender::get_addr(const string &hostname) {
    struct addrinfo hints, *res;
    char ipaddr[INET6_ADDRSTRLEN];

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;       // Use IPv4
    hints.ai_socktype = SOCK_STREAM; // TCP socket type
    if (getaddrinfo(hostname.c_str(), NULL, &hints, &res) != 0) {
        cerr << "getaddrinfo failed" << endl;
        return "";
    }

    struct sockaddr_in *ipv4 = (struct sockaddr_in *)res->ai_addr;
    inet_ntop(res->ai_family, &(ipv4->sin_addr), ipaddr, sizeof(ipaddr));
    freeaddrinfo(res);

    return string(ipaddr);
}
