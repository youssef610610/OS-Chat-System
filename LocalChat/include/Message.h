#pragma once
#include <cstdint>


constexpr int QUEUE_CAPACITY = 32;
constexpr int MAX_SENDER_LEN = 32;
constexpr int MAX_TEXT_LEN = 256;

struct Message
{
    char sender[MAX_SENDER_LEN];
    char text[MAX_TEXT_LEN];
    int64_t timestamp;

};



struct RingBuffer
{
    Message buffer[QUEUE_CAPACITY];
    int head;
    int tail;
    int count;
};


struct SharedChatData {     // from Ahmed =>>>> this one is the most important i will give him nakename >> theSharedMemory
    int active_users;
    bool slot_taken[2];
    
    RingBuffer q_0_to_1;
    RingBuffer q_1_to_0;
};