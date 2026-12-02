#pragma once

#include <string>
#include <cstddef>
#include <Message.h>
using namespace std;

class SharedMemoryManager {
    private:
        string shm_name;
        int shm_fd;
        size_t shm_size;
        void* mapped_ptr;
        bool is_creator;


    public:
        

        explicit SharedMemoryManager(
            const string& name,
            size_t size = sizeof(SharedChatData)
        );

        ~SharedMemoryManager();

        SharedMemoryManager(const SharedMemoryManager&) = delete;
        SharedMemoryManager& operator=(const SharedMemoryManager&) = delete;


        bool openOrCreate();

        SharedChatData* getData() const;


        bool isCreator() const;
        void detach();
        void unlink();
   
    
};