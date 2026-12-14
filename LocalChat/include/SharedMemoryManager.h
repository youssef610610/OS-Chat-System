#pragma once

#include <string>
#include <cstddef>
#include <Message.h>

class SharedMemoryManager {
    private:
        std::string shm_name;
        int shm_fd;
        size_t shm_size;
        void* mapped_ptr;
        bool is_creator;


    public:
        

        explicit SharedMemoryManager(
            const std::string& name,
            size_t size = sizeof(SharedChatData)
        );

        ~SharedMemoryManager();

        SharedMemoryManager(const SharedMemoryManager&) = delete;
        SharedMemoryManager& operator=(const SharedMemoryManager&) = delete;


        bool openOrCreate();

        SharedChatData* getData() const;    // from Ahmed >>>> here i gaved theSharedMemory a value so if we wanna use theSharedMemory we just include Message.h and use SharedChatData* 


        bool isCreator() const;
        void detach();
        void unlink();
   
    
};