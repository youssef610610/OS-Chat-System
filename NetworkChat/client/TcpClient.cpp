#include "TcpClient.h"
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstring>
#include <cerrno>

TcpClient::TcpClient() {}

TcpClient::~TcpClient() {
    disconnectFromServer();
}

bool TcpClient::connectToServer(const std::string& ip, int port) {
    if (connected) return false;

    if (recvThread.joinable())
        recvThread.join();

    if (sockfd >= 0) {
        close(sockfd);
        sockfd = -1;
    }

    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        if (onStatus) onStatus("Failed to create socket");
        return false;
    }
    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port   = htons(port);         
    if (inet_pton(AF_INET, ip.c_str(), &serverAddr.sin_addr) <= 0) {
        if (onStatus) onStatus("Invalid IP address");
        close(sockfd);
        sockfd = -1;
        return false;
    }

    if (connect(sockfd, (sockaddr*)&serverAddr, sizeof(serverAddr)) < 0) {
        if (onStatus) onStatus("Connection failed");
        close(sockfd);
        sockfd = -1;
        return false;
    }

    connected = true;
    if (onStatus) onStatus("Connected to server");


    recvThread = std::thread(&TcpClient::receiveLoop, this);
    return true;
}


bool TcpClient::sendAll(const char* data, size_t len) {
    size_t total = 0;
    while (total < len) {
        ssize_t n = send(sockfd, data + total, len - total, MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        total += static_cast<size_t>(n);
    }
    return true;
}

bool TcpClient::sendMessage(const std::string& msg) {
    if (!connected) return false;
    std::string data = msg + "\n";      
    if (!sendAll(data.c_str(), data.size())) {
        if (onStatus) onStatus("Send failed - connection lost");
        disconnectFromServer();
        return false;
    }
    return true;
}

void TcpClient::receiveLoop() {
    char buffer[1024];
    std::string pending;   

    while (connected) {
        ssize_t n = recv(sockfd, buffer, sizeof(buffer), 0);

        if (n > 0) {
            pending.append(buffer, static_cast<size_t>(n));
            size_t pos;
            while ((pos = pending.find('\n')) != std::string::npos) {
                std::string line = pending.substr(0, pos);
                pending.erase(0, pos + 1);
                if (onMessage) onMessage(line);
            }
        }
        else if (n == 0) {

            if (connected && onStatus) onStatus("Server closed the connection");
            break;
        }
        else {
            if (errno == EINTR) continue;
            if (connected && onStatus) onStatus("Connection error");
            break;
        }
    }
    connected = false;
}

void TcpClient::disconnectFromServer() {
    connected = false;

    if (sockfd >= 0)
        shutdown(sockfd, SHUT_RDWR);

    if (recvThread.joinable() && std::this_thread::get_id() != recvThread.get_id())
        recvThread.join();


    if (sockfd >= 0) {
        close(sockfd);
        sockfd = -1;
    }
}