#include "UDP_sender.h"

using namespace std;

int sockfd;
struct sockaddr_in server_addr;

UDP_Sender::UDP_Sender() {
  // create socket
  sockfd = socket(AF_INET, SOCK_DGRAM, 0);
  if (sockfd < 0) {
    perror("Failed to create socket");
    exit(1);
  }
  // cout << "UDP sender initialized" << endl;
}

UDP_Sender::~UDP_Sender() {
  close(sockfd);
  // cout << "UDP sender closed" << endl;
}

int UDP_Sender::UDP_send(const string &message, const string &hostname, const string &port) {
  // resolve host name
  string ip = get_addr(hostname);
  if (ip.empty()) {
    cerr << "Error while resolving host name" << endl;
    return -1;
  }
  // setup the server address
  memset(&server_addr, 0, sizeof(server_addr));
  server_addr.sin_family = AF_INET;
  server_addr.sin_port = htons(std::stoi(port));
  inet_pton(AF_INET, ip.c_str(), &server_addr.sin_addr);

  // send message
  if (sendto(sockfd, message.c_str(), message.length(), 0, 
                (const struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
    perror("UDP Send failed");
  } else {
    return 0;
    // cout << "Message sent: " << message << endl;  
  }
  return 0;
}

string UDP_Sender::get_addr(const string &hostname) {
  struct addrinfo hints, *res;
  char ipaddr[INET6_ADDRSTRLEN];

  memset(&hints, 0, sizeof(hints));
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_DGRAM;
  if (getaddrinfo(hostname.c_str(), NULL, &hints, &res) != 0) {
      cerr << "getaddrinfo failed" << endl;
      return "";
  }
  struct sockaddr_in *ipv4 = (struct sockaddr_in *)res->ai_addr;
  inet_ntop(res->ai_family, &(ipv4->sin_addr), ipaddr, sizeof(ipaddr));
  freeaddrinfo(res);
  return string(ipaddr);
}

