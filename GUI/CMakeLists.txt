cmake_minimum_required(VERSION 3.16)
project(ChatGUI CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)
find_package(Threads REQUIRED)

set(LOCAL_CHAT ${CMAKE_CURRENT_SOURCE_DIR}/../LocalChat)
set(NET_CHAT   ${CMAKE_CURRENT_SOURCE_DIR}/../NetworkChat)

add_executable(ChatGUI
    main.cpp
    Home.cpp
    local/Local.cpp
    network/Network.cpp
    ${LOCAL_CHAT}/src/ChatManager.cpp
    ${LOCAL_CHAT}/src/MessageQueue.cpp
    ${LOCAL_CHAT}/src/SemaphoreManager.cpp
    ${LOCAL_CHAT}/src/SharedMemoryManager.cpp
    ${NET_CHAT}/client/TcpClient.cpp
    ${NET_CHAT}/server/TcpServer.cpp
)

target_include_directories(ChatGUI PRIVATE
    ${LOCAL_CHAT}/include
    ${NET_CHAT}/client
    ${NET_CHAT}/server
)

target_link_libraries(ChatGUI PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    Threads::Threads
    rt
)
