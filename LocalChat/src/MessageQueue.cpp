#include "MessageQueue.h"
using namespace std;


MessageQueue::MessageQueue(RingBuffer* buffer, const string& prefix)
    : ring(buffer),
      sem_empty(prefix + "_empty", QUEUE_CAPACITY),
      sem_full(prefix + "_full", 0),
      sem_mutex(prefix + "_mutex", 1) {}


bool MessageQueue::init() {
    if (ring == nullptr) return false;

    if (!sem_empty.open()) return false;

    if (!sem_full.open()) {
        sem_empty.close();
        return false;
    }

    if (!sem_mutex.open()) {
        sem_empty.close();
        sem_full.close();
        return false;
    }

    return true;
}


bool MessageQueue::push(const Message& msg) {
    if (ring == nullptr) return false;

    if (!sem_empty.wait()) return false;
    if (!sem_mutex.wait()) {
        sem_empty.post();
        return false;
    }


    ring->buffer[ring->tail] = msg;
    ring->tail = (ring->tail + 1) % QUEUE_CAPACITY;
    ring->count++;

    sem_mutex.post();
    sem_full.post();

    return true;
}

bool MessageQueue::pop(Message& out, int timeout_ms) {
    if (ring == nullptr) return false;

    bool has_msg = (timeout_ms >= 0) ? sem_full.timeWait(timeout_ms) : sem_full.wait();

    if (!has_msg) return false;
    if (!sem_mutex.wait()) {
        sem_full.post();
        return false;
    }

    out = ring->buffer[ring->head];
    ring->head = (ring->head + 1) % QUEUE_CAPACITY;
    ring->count--;

    sem_mutex.post();
    sem_empty.post();

    return true;
    
}


void MessageQueue::cleanupSemaphores() {
    sem_empty.close();
    sem_full.close();
    sem_mutex.close();
    sem_empty.unLink();
    sem_full.unLink();
    sem_mutex.unLink();

}