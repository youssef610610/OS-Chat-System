#pragma once

#include <string>
#include <thread>
#include <atomic>
#include <memory>
#include <functional>
#include "Message.h"
#include "SharedMemoryManager.h"
#include "SemaphoreManager.h"
#include "MessageQueue.h"



class ChatManager
{
private:
    std::string username;
    int user_slot;
    SharedMemoryManager shm_manager;
    SemaphoreManager init_sem;
    std::unique_ptr<MessageQueue> send_q;
    std::unique_ptr<MessageQueue> recv_q;
    std::thread receiver_thread;
    std::atomic<bool> running;
    std::function<void(const Message&)> on_message;
    void receiveLoop();



public:
    explicit ChatManager(std::string& user);
    ~ChatManager();

    ChatManager(const ChatManager&) = delete;
    ChatManager& operator=(const ChatManager&) = delete;

    bool start(std::function<void(const Message&)> callback);
    bool sendMessage(const std::string& text);
    void stop();
    int getUserSlot() const;

};







