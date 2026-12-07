#pragma once

#include <string>
#include <semaphore.h>



class SemaphoreManager
 {
    private:
        std::string sem_name;
        sem_t* sem_handle;
        unsigned int initial_value;

    public:
        SemaphoreManager(const std::string& name, unsigned int init_val);
        ~SemaphoreManager();

        SemaphoreManager(const SemaphoreManager&) = delete;
        SemaphoreManager& operator=(const SemaphoreManager&) = delete;


        bool open();
        bool wait();
        bool timeWait(int timeout_ms);
        bool post();
        void close();
        void unLink();


 };