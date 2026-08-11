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
#include <atomic>
#include <chrono>

std::mutex mtx;

const int THREAD_MAX = 64;
const int RETRY_DELAY_MS = 10;
std::atomic<int> nxt_port;

void scan_worker(int end, struct addrinfo *servinfo, std::vector<int>&scanned){
    while(true){
        int port = nxt_port.fetch_add(1);
        if(port > end) break;

        int sock = -1;
        while((sock = socket(servinfo->ai_family, servinfo->ai_socktype, servinfo->ai_protocol)) < 0){

            if(errno != ENOBUFS && errno != EMFILE){
                perror("socket");
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(RETRY_DELAY_MS));
        }

        if(sock < 0) continue;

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

    int total_cnt = 0;
    std::vector<int> scanned;
    std::vector<std::thread> threads;

    nxt_port = port_start;

    for(int i=0; i<THREAD_MAX; ++i){
        threads.emplace_back(scan_worker, port_end, servinfo, std::ref(scanned));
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