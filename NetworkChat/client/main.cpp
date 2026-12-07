#include "TcpClient.h"
#include <iostream>

int main() {
    std::string ip;
    int port;
    std::cout << "Server IP: ";   std::cin >> ip;
    std::cout << "Port: ";        std::cin >> port;
    std::cin.ignore();

    TcpClient client;
    client.setOnMessage([](const std::string& m) { std::cout << "\n[Server] " << m << std::endl; });
    client.setOnStatus([](const std::string& s)  { std::cout << "\n[Status] " << s << std::endl; });

    if (!client.connectToServer(ip, port)) return 1;

    std::string line;
    while (client.isConnected() && std::getline(std::cin, line)) {
        if (line == "/quit") break;
        client.sendMessage(line);
    }
    client.disconnectFromServer();
    return 0;
}