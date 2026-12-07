#pragma once

#include "Message.h"
#include "SemaphoreManager.h"



class MessageQueue {

    private:
        RingBuffer* ring;
        SemaphoreManager sem_empty;
        SemaphoreManager sem_full;
        SemaphoreManager sem_mutex;


    public:

        MessageQueue(RingBuffer* buffer, const std::string& prefix);
        ~MessageQueue() = default;

        MessageQueue(const MessageQueue&) = delete;
        MessageQueue& operator=(const MessageQueue&) = delete;

        bool init();
        bool push(const Message& msg);
        bool pop(Message& out, int timeout_ms = 200);
        void cleanupSemaphores();

};