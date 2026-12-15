#pragma once

#include <QString>
#include <QWidget>
#include <functional>

QString askLocalUserName(QWidget* parent = nullptr);
QWidget* createLocalChatWindow(const QString& username,
                               std::function<void()> onBack = nullptr);
