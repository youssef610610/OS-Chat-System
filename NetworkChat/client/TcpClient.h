#pragma once
#include <string>
#include <thread>
#include <atomic>
#include <functional>

class TcpClient {
public:
    using MessageCallback = std::function<void(const std::string&)>;
    using StatusCallback  = std::function<void(const std::string&)>;

    TcpClient();
    ~TcpClient();

    bool connectToServer(const std::string& ip, int port);
    bool sendMessage(const std::string& msg);
    void disconnectFromServer();
    bool isConnected() const { return connected; }

    // الـ GUI هيسجل نفسه هنا عشان يستلم الرسايل والأخطاء
    void setOnMessage(MessageCallback cb) { onMessage = cb; }
    void setOnStatus(StatusCallback cb)   { onStatus = cb; }

private:
    void receiveLoop();
    bool sendAll(const char* data, size_t len);

    int sockfd = -1;
    std::atomic<bool> connected{false};
    std::thread recvThread;

    MessageCallback onMessage;
    StatusCallback  onStatus;
};