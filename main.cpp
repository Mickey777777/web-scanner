#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <fcntl.h>

#include <cerrno>
#include <cstdio>
#include <iostream>
#include <vector>
#include <thread>
#include <mutex>
#include <cstring>
#include <algorithm>

std::mutex mtx;

void scan_port(int start, int end, struct addrinfo *servinfo, std::vector<int>&scanned){
    for(int port=start; port<=end; ++port){
        int sock = socket(servinfo->ai_family, servinfo->ai_socktype, servinfo->ai_protocol);

        if(sock < 0){
            perror("socket");
            return;
        }

        fcntl(sock, F_SETFL, O_NONBLOCK);

        struct sockaddr_in addr;
        memcpy(&addr, servinfo->ai_addr, servinfo->ai_addrlen);
        addr.sin_port = htons(port);

        int c = connect(sock, (struct sockaddr*)&addr, sizeof(addr));

        if(c == 0){
            std::lock_guard<std::mutex> lock(mtx);
            scanned.push_back(port);
        }else if(errno == EINPROGRESS){
            fd_set wset;
            FD_ZERO(&wset);
            FD_SET(sock, &wset);
            struct timeval tv;
            tv.tv_sec = 1;
            tv.tv_usec = 0;

            int s = select(sock+1, nullptr, &wset, nullptr, &tv);

            if(s > 0){
                int err;
                socklen_t len = sizeof(err);
                getsockopt(sock, SOL_SOCKET, SO_ERROR, &err, &len);

                if(err == 0){
                    std::lock_guard<std::mutex> lock(mtx);
                    scanned.push_back(port);
                }
            }
        }

        close(sock);
    }
}

int main(){
    char ip[256] = "";
    std::cout << "input target domain/ip: ";
    std::cin >> ip;
    
    struct addrinfo hints;
    struct addrinfo *servinfo;
    
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if(getaddrinfo(ip, "80", &hints, &servinfo) != 0){
        return 1;
    }

    int port_start = 0, port_end = 0;
    std::cout << "input target port range (start, end): ";
    std::cin >> port_start >> port_end;

    int port_chunk_size = 100;
    int total_cnt = 0;
    std::vector<int> scanned;
    std::vector<std::thread> threads;

    for(int port = port_start; port<=port_end; port+=port_chunk_size){
        threads.emplace_back(scan_port, port, std::min(port+port_chunk_size-1, port_end), servinfo, std::ref(scanned));
    }

    for(std::thread& t:threads){
        t.join();
    }

    std::sort(scanned.begin(), scanned.end());
    total_cnt = scanned.size();
    std::cout << "total_cnt: " << total_cnt << std::endl;
    for(int p:scanned){
        std::cout << p << std::endl;
    }

    return 0;
}