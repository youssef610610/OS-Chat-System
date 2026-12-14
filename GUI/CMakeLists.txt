cmake_minimum_required(VERSION 3.16)
project(ChatGUI CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)
find_package(Threads REQUIRED)
set(CHAT ${CMAKE_CURRENT_SOURCE_DIR}/../LocalChat)
add_executable(ChatGUI main.cpp Local.cpp
    ${CHAT}/src/ChatManager.cpp ${CHAT}/src/MessageQueue.cpp
    ${CHAT}/src/SemaphoreManager.cpp ${CHAT}/src/SharedMemoryManager.cpp)
target_include_directories(ChatGUI PRIVATE ${CHAT}/include)
target_link_libraries(ChatGUI PRIVATE Qt${QT_VERSION_MAJOR}::Widgets Threads::Threads rt)
