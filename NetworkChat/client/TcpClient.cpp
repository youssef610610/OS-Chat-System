#include "TcpClient.h"
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstring>

TcpClient::TcpClient() {}

TcpClient::~TcpClient() {
    disconnectFromServer();
}

bool TcpClient::connectToServer(const std::string& ip, int port) {
    if (connected) return false;

    // 1) إنشاء السوكيت
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        if (onStatus) onStatus("Failed to create socket");
        return false;
    }

    // 2) تجهيز عنوان السيرفر
    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port   = htons(port);           // تحويل لـ network byte order
    if (inet_pton(AF_INET, ip.c_str(), &serverAddr.sin_addr) <= 0) {
        if (onStatus) onStatus("Invalid IP address");
        close(sockfd);
        return false;
    }

    // 3) الاتصال
    if (connect(sockfd, (sockaddr*)&serverAddr, sizeof(serverAddr)) < 0) {
        if (onStatus) onStatus("Connection failed");
        close(sockfd);
        sockfd = -1;
        return false;
    }

    connected = true;
    if (onStatus) onStatus("Connected to server");

    // 4) تشغيل thread الاستقبال
    recvThread = std::thread(&TcpClient::receiveLoop, this);
    return true;
}

// بتتأكد إن كل البيانات اتبعتت (send ممكن تبعت جزء بس)
bool TcpClient::sendAll(const char* data, size_t len) {
    size_t total = 0;
    while (total < len) {
        ssize_t n = send(sockfd, data + total, len - total, MSG_NOSIGNAL);
        if (n <= 0) return false;
        total += n;
    }
    return true;
}

bool TcpClient::sendMessage(const std::string& msg) {
    if (!connected) return false;
    std::string data = msg + "\n";      // \n هو الفاصل بين الرسايل
    if (!sendAll(data.c_str(), data.size())) {
        if (onStatus) onStatus("Send failed - connection lost");
        disconnectFromServer();
        return false;
    }
    return true;
}

void TcpClient::receiveLoop() {
    char buffer[1024];
    std::string pending;   // بيجمّع البيانات لحد ما يلاقي \n

    while (connected) {
        ssize_t n = recv(sockfd, buffer, sizeof(buffer), 0);

        if (n > 0) {
            pending.append(buffer, n);
            size_t pos;
            while ((pos = pending.find('\n')) != std::string::npos) {
                std::string line = pending.substr(0, pos);
                pending.erase(0, pos + 1);
                if (onMessage) onMessage(line);
            }
        }
        else if (n == 0) {
            // السيرفر قفل الاتصال بشكل سليم
            if (onStatus) onStatus("Server closed the connection");
            break;
        }
        else {
            // خطأ (أو إحنا اللي قفلنا السوكيت)
            if (connected && onStatus) onStatus("Connection error");
            break;
        }
    }
    connected = false;
}

void TcpClient::disconnectFromServer() {
    if (sockfd >= 0) {
        connected = false;
        shutdown(sockfd, SHUT_RDWR);   // بيصحّي recv() اللي واقف
        close(sockfd);
        sockfd = -1;
    }
    if (recvThread.joinable() && std::this_thread::get_id() != recvThread.get_id())
        recvThread.join();
}