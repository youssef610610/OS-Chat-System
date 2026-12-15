#pragma once

#include <QString>
#include <QWidget>
#include <functional>

struct NetworkConfig {
    QString ip = "127.0.0.1";
    int port = 5000;
    QString username;
    bool hostServer = false;
    bool accepted = false;
};

NetworkConfig askNetworkConfig(QWidget* parent = nullptr);

QWidget* createNetworkChatWindow(const NetworkConfig& config,
                                 std::function<void()> onBack = nullptr,
                                 QString* errorOut = nullptr);
