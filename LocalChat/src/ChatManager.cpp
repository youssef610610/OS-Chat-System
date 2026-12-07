#include "ChatManager.h"
#include <cstring>
#include <ctime>

using namespace std;

ChatManager::ChatManager(string& user) 
: username(user), user_slot(-1), shm_manager("/os_chat_shm", sizeof(SharedChatData)), 
    init_sem("/os_chat_init_sem", 1), running(false) {}


ChatManager::~ChatManager() {
    stop();
}


bool ChatManager::start(function<void(const Message&)> callback) {
    on_message = move(callback);

    if (!init_sem.open() || !init_sem.wait()) return false;

    if (!shm_manager.openOrCreate()) {
        init_sem.post();
        return false;

    }


    SharedChatData* data = shm_manager.getData();

    if (data == nullptr) {
        init_sem.post();
        shm_manager.detach();
        return false;
    }

    for (int i = 0; i < 2; i++)
    {
        if (!data->slot_taken[i]) {
            user_slot = i;
            data->slot_taken[i] = true;
            data->active_users++;
            break;
        }
    }
    init_sem.post();

    if(user_slot == -1) {
        shm_manager.detach();
        return false;

    }
    

    if (user_slot == 0) {
        send_q = make_unique<MessageQueue>(&data->q_0_to_1, "/os_chat_q0to1");
        recv_q = make_unique<MessageQueue>(&data->q_1_to_0, "/os_chat_q1to0");
    } else {
        send_q = make_unique<MessageQueue>(&data->q_1_to_0, "/os_chat_q1to0");
        recv_q = make_unique<MessageQueue>(&data->q_0_to_1, "/os_chat_q0to1");
    }
    if (!send_q->init() || !recv_q->init()) {
        stop();
        return false;
    }

    running = true;
    receiver_thread = thread(&ChatManager::receiveLoop, this);

    return true;

}

void ChatManager::receiveLoop() {
    while (running.load())
    {
        Message msg{};

        if (recv_q->pop(msg, 200)) {
            if(on_message) on_message(msg);
            
        }
        
    }
    
}



bool ChatManager::sendMessage(const string& text) {
    if(!running.load() || !send_q) return false;

    Message msg{};
    strncpy(msg.sender, username.c_str(), MAX_SENDER_LEN - 1);
    strncpy(msg.text, text.c_str(), MAX_TEXT_LEN - 1);
    msg.timestamp = static_cast<int64_t>(time(nullptr));

    return send_q->push(msg);
}


void ChatManager::stop() {
    running = false;

    if (receiver_thread.joinable()) {
        receiver_thread.join();
    }

    if (user_slot != -1) {
        bool is_last = false;

        if (init_sem.wait()) {
            SharedChatData* data = shm_manager.getData();
            if (data != nullptr) {
                data->slot_taken[user_slot] = false;
                data->active_users--;
                is_last = (data->active_users <= 0);
            }
            init_sem.post();
        }

        if (is_last) {
            if (send_q) send_q->cleanupSemaphores();
            if (recv_q) recv_q->cleanupSemaphores();
            shm_manager.detach();
            shm_manager.unlink();
            init_sem.close();
            init_sem.unLink();
        } else {
            shm_manager.detach();
            init_sem.close();
        }

        user_slot = -1;
    }
}

int ChatManager::getUserSlot() const {
    return user_slot;
}