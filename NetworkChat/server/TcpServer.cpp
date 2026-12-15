#include "TcpServer.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <cstring>
#include <exception>
#include <iostream>

TcpServer::TcpServer() = default;

TcpServer::~TcpServer() {
    stop();

    int fd = serverFd.exchange(-1);
    if (fd >= 0) {
        close(fd);
    }

    shutdownClients();
    joinWorkers();
}

void TcpServer::setOnLog(LogCallback cb) {
    std::lock_guard<std::mutex> lock(logMutex);
    onLog = std::move(cb);
}

bool TcpServer::start(int port) {
    if (running.load() || serverFd.load() >= 0) {
        return false;
    }

    if (port < 1 || port > 65535) {
        logMessage("Invalid port (must be 1-65535)");
        return false;
    }

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        logMessage(std::string("socket failed: ") + std::strerror(errno));
        return false;
    }

    int yes = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = htonl(INADDR_ANY);
    serverAddr.sin_port = htons(static_cast<uint16_t>(port));

    if (bind(fd, reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr)) < 0) {
        logMessage(std::string("bind failed: ") + std::strerror(errno));
        close(fd);
        return false;
    }

    if (listen(fd, SOMAXCONN) < 0) {
        logMessage(std::string("listen failed: ") + std::strerror(errno));
        close(fd);
        return false;
    }

    boundPort = port;
    serverFd.store(fd);
    running.store(true);

    logMessage(
        "Server listening on port " +
        std::to_string(boundPort) +
        " (Press Ctrl+C to stop)"
    );

    return true;
}

void TcpServer::run() {
    if (!running.load() || serverFd.load() < 0) {
        return;
    }

    int yes = 1;

    while (running.load()) {
        int listenFd = serverFd.load();
        if (listenFd < 0) {
            break;
        }

        sockaddr_in clientAddr{};
        socklen_t clientLen = sizeof(clientAddr);

        int clientFd = accept(
            listenFd,
            reinterpret_cast<sockaddr*>(&clientAddr),
            &clientLen
        );

        if (clientFd < 0) {
            if (errno == EINTR) {
                if (!running.load()) {
                    break;
                }
                continue;
            }

            if (!running.load()) {
                break;
            }

            logMessage(std::string("accept failed: ") + std::strerror(errno));
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }

        timeval timeout{5, 0};
        setsockopt(clientFd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
        setsockopt(clientFd, SOL_SOCKET, SO_KEEPALIVE, &yes, sizeof(yes));

        char ip[INET_ADDRSTRLEN] = "?";
        inet_ntop(AF_INET, &clientAddr.sin_addr, ip, sizeof(ip));

        std::string address =
            std::string(ip) + ":" + std::to_string(ntohs(clientAddr.sin_port));

        int id = nextClientId++;

        cleanupFinishedWorkers();

        workers.emplace_back();
        auto done = workers.back().done;

        try {
            workers.back().thread = std::thread(
                [this, clientFd, address, id, done]() {
                    handleClient(clientFd, address, id);
                    done->store(true);
                }
            );
        } catch (const std::exception& e) {
            workers.pop_back();
            close(clientFd);
            logMessage(std::string("Thread creation failed: ") + e.what());
        }
    }

    int fd = serverFd.exchange(-1);
    if (fd >= 0) {
        close(fd);
    }

    logMessage("Shutting down server...");

    shutdownClients();
    joinWorkers();

    logMessage("Server stopped successfully.");
}

void TcpServer::requestStop() noexcept {
    running.store(false, std::memory_order_relaxed);
}

void TcpServer::stop() {
    running.store(false);

    int fd = serverFd.load();
    if (fd >= 0) {
        shutdown(fd, SHUT_RDWR);
    }
}

bool TcpServer::sendAll(int fd, const std::string& message) {
    size_t total = 0;

    while (total < message.size()) {
        ssize_t n = send(
            fd,
            message.data() + total,
            message.size() - total,
            MSG_NOSIGNAL
        );

        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }

        if (n == 0) {
            return false;
        }

        total += static_cast<size_t>(n);
    }

    return true;
}

void TcpServer::logMessage(const std::string& message) {
    std::lock_guard<std::mutex> lock(logMutex);
    if (onLog) {
        onLog(message);
    } else {
        std::cout << message << std::endl;
    }
}

void TcpServer::broadcast(const std::string& message) {
    std::lock_guard<std::mutex> lock(clientsMutex);

    for (const auto& client : clients) {
        if (!sendAll(client.first, message)) {
            shutdown(client.first, SHUT_RDWR);
        }
    }
}

void TcpServer::sendTo(int fd, const std::string& message) {
    std::lock_guard<std::mutex> lock(clientsMutex);

    auto it = clients.find(fd);
    if (it != clients.end()) {
        if (!sendAll(fd, message)) {
            shutdown(fd, SHUT_RDWR);
        }
    }
}

bool TcpServer::isValidName(const std::string& name) {
    if (name.empty() || name.size() > MAX_NAME) {
        return false;
    }

    for (unsigned char c : name) {
        if (c <= ' ' || c == 127 || c == '[' || c == ']') {
            return false;
        }
    }

    return true;
}

void TcpServer::handleClient(int fd, std::string address, int id) {
    std::string username = "User" + std::to_string(id);

    {
        std::lock_guard<std::mutex> lock(clientsMutex);
        clients[fd] = username;

        sendAll(
            fd,
            "* Welcome " + username +
            "! Commands: /name <new>, /users, /quit\n"
        );
    }

    logMessage("[+] " + username + " connected from " + address);
    broadcast("* " + username + " joined\n");

    std::string buffer;
    char chunk[1024];
    bool quit = false;

    while (running.load() && !quit) {
        ssize_t n = recv(fd, chunk, sizeof(chunk), 0);

        if (n == 0) {
            break;
        }

        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            break;
        }

        buffer.append(chunk, static_cast<size_t>(n));

        size_t pos;
        while ((pos = buffer.find('\n')) != std::string::npos) {
            std::string line = buffer.substr(0, pos);
            buffer.erase(0, pos + 1);

            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }

            if (line.empty()) {
                continue;
            }

            if (line.size() > MAX_LINE) {
                sendTo(fd, "* Message too long\n");
                quit = true;
                break;
            }

            if (line == "/quit") {
                quit = true;
                break;
            } else if (line == "/users") {
                std::string response = "* Users online:";

                {
                    std::lock_guard<std::mutex> lock(clientsMutex);
                    for (const auto& client : clients) {
                        response += " " + client.second;
                    }
                }

                sendTo(fd, response + "\n");
            } else if (line.rfind("/name ", 0) == 0) {
                std::string newName = line.substr(6);
                bool changed = false;
                bool taken = false;
                bool valid = isValidName(newName);
                std::string oldName = username;

                {
                    std::lock_guard<std::mutex> lock(clientsMutex);

                    if (valid) {
                        for (const auto& client : clients) {
                            if (client.first != fd && client.second == newName) {
                                taken = true;
                                break;
                            }
                        }
                    }

                    if (!valid) {
                        sendAll(fd, "* Invalid name (1-20 characters, no spaces)\n");
                    } else if (taken) {
                        sendAll(fd, "* Name already taken\n");
                    } else {
                        clients[fd] = newName;
                        username = newName;
                        changed = true;
                        sendAll(fd, "* You are now " + username + "\n");
                    }
                }

                if (changed) {
                    broadcast("* " + oldName + " is now " + username + "\n");
                }
            } else {
                broadcast("[" + username + "]: " + line + "\n");
            }
        }

        if (buffer.size() > MAX_LINE) {
            sendTo(fd, "* Message too long, disconnecting\n");
            break;
        }
    }

    {
        std::lock_guard<std::mutex> lock(clientsMutex);
        clients.erase(fd);
        close(fd);
    }

    logMessage("[-] " + username + " disconnected");

    if (running.load()) {
        broadcast("* " + username + " left\n");
    }
}

void TcpServer::cleanupFinishedWorkers() {
    for (auto it = workers.begin(); it != workers.end();) {
        if (it->done->load()) {
            it->thread.join();
            it = workers.erase(it);
        } else {
            ++it;
        }
    }
}

void TcpServer::shutdownClients() {
    std::lock_guard<std::mutex> lock(clientsMutex);

    for (const auto& client : clients) {
        sendAll(client.first, "* Server is shutting down\n");
        shutdown(client.first, SHUT_RDWR);
    }
}

void TcpServer::joinWorkers() {
    for (Worker& worker : workers) {
        if (worker.thread.joinable()) {
            worker.thread.join();
        }
    }
    workers.clear();
}
