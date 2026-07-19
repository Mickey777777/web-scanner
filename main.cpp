#include <cstdio>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <iostream>
#include <vector>

int main(){
    char ip[32] = "";
    std::cout << "input target ip: ";
    std::cin >> ip;

    int port_start = 0, port_end = 0;
    std::cout << "input target port range (start, end): ";
    std::cin >> port_start >> port_end;

    int total_cnt = 0;
    std::vector<int> scanned;

    for(int port=port_start; port<=port_end; ++port){
        int sock = socket(AF_INET, SOCK_STREAM, 0);

        if(sock < 0){
            perror("socket");
            return 1;
        }

        struct sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        inet_pton(AF_INET, ip, &addr.sin_addr);

        if(connect(sock, (sockaddr*)&addr, sizeof(addr)) == 0){
            ++total_cnt;
            scanned.push_back(port);
        }

        close(sock);
    }

    std::cout << "total_cnt: " << total_cnt << std::endl;
    for(int p:scanned){
        std::cout << p << std::endl;
    }

    return 0;
}