#include "TcpServer.h"

#include <csignal>
#include <cstdlib>
#include <iostream>

namespace {
TcpServer* activeServer = nullptr;

void handleSignal(int) {
    if (activeServer) {
        activeServer->requestStop();
    }
}
} // namespace

int main(int argc, char* argv[]) {
    int port = TcpServer::DEFAULT_PORT;

    if (argc > 1) {
        char* end = nullptr;
        long value = std::strtol(argv[1], &end, 10);

        if (*argv[1] == '\0' || *end != '\0' || value < 1 || value > 65535) {
            std::cerr << "Usage: " << argv[0] << " [port 1-65535]\n";
            return 1;
        }

        port = static_cast<int>(value);
    }

    TcpServer server;
    activeServer = &server;

    struct sigaction sa{};
    sa.sa_handler = handleSignal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    sigaction(SIGINT, &sa, nullptr);
    sigaction(SIGTERM, &sa, nullptr);
    std::signal(SIGPIPE, SIG_IGN);

    if (!server.start(port)) {
        activeServer = nullptr;
        return 1;
    }

    server.run();
    activeServer = nullptr;
    return 0;
}
