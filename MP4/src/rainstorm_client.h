#ifndef RAINSTORM_CLIENT_H
#define RAINSTORM_CLIENT_H

#include <string>
#include <fstream>
#include <netinet/in.h> // For sockaddr_in

class RainStormClient {
private:
    int sockfd;
    struct sockaddr_in server_addr;
    std::ofstream& _log_file;

public:
    RainStormClient(const std::string& hostname, int port, std::ofstream& log_file);
    ~RainStormClient();

    void close_connection();
    int send_rainstorm_file(const std::string& localfilename, const std::string& HyDFSfilename);
};

#endif // RAINSTORM_CLIENT_H
