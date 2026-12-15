#pragma once

#include <atomic>
#include <cstddef>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

class TcpServer {
public:
    static constexpr int DEFAULT_PORT = 5000;
    static constexpr size_t MAX_LINE  = 4096;
    static constexpr size_t MAX_NAME  = 20;

    using LogCallback = std::function<void(const std::string&)>;

    TcpServer();
    ~TcpServer();

    TcpServer(const TcpServer&) = delete;
    TcpServer& operator=(const TcpServer&) = delete;

    bool start(int port = DEFAULT_PORT);
    void run();
    void stop();
    void requestStop() noexcept;
    bool isRunning() const { return running.load(); }

    void setOnLog(LogCallback cb);

private:
    struct Worker {
        std::thread thread;
        std::shared_ptr<std::atomic<bool>> done =
            std::make_shared<std::atomic<bool>>(false);
    };

    void handleClient(int fd, std::string address, int id);
    void broadcast(const std::string& message);
    void sendTo(int fd, const std::string& message);
    bool sendAll(int fd, const std::string& message);
    void logMessage(const std::string& message);
    void cleanupFinishedWorkers();
    void shutdownClients();
    void joinWorkers();
    static bool isValidName(const std::string& name);

    std::atomic<int> serverFd{-1};
    int boundPort = 0;
    int nextClientId = 1;
    std::atomic<bool> running{false};

    std::mutex clientsMutex;
    std::mutex logMutex;
    std::map<int, std::string> clients;
    std::list<Worker> workers;

    LogCallback onLog;
};
