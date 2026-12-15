#pragma once

#include <QWidget>
#include <functional>

QWidget* createHomeWindow(std::function<void()> onLocalSelected,
                          std::function<void()> onNetworkSelected);
