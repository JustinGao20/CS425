#ifndef TCP_CLIENT_H
#define TCP_CLIENT_H

#include <iostream>
#include <vector>
#include <sstream>
#include <netinet/in.h>
#include <unistd.h>
#include <string>
#include <fstream>
#include <cstring>
#include <arpa/inet.h>

class TCP_Client {
public:
    TCP_Client(const std::string& hostname, int port, std::ofstream& log_file);
    ~TCP_Client();

    bool is_connected() const;

    int send_file(const std::string& localfilename, const std::string& HyDFSfilename);

    int get_file(const std::string& HyDFSfilename, const std::string& localfilename);

    int append_file(const std::string& append_content, const std::string& HyDFSfilename);

    int multi_append(const std::string& localfilename, const std::string& HyDFSfilename, int order);

    int check_file_exists(const std::string& filename);
    
    std::vector<std::pair<int, std::string>> get_ordered_file_portions(const std::string& filename);

    int get_file_content(const std::string& filename, std::string& content);

    int send_file_content(const std::string& filename, const std::string& content);
    
    void close_connection();
private:
    std::ofstream& _log_file;
    int sockfd;
    struct sockaddr_in server_addr;
    bool connected;
};

#endif // TCP_CLIENT_H
