#include "SharedMemoryManager.h"

#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
using namespace std;


SharedMemoryManager::SharedMemoryManager(const string& name, size_t size) 
: shm_name(name), shm_fd(-1), shm_size(size), mapped_ptr(nullptr), is_creator(false) {}


SharedMemoryManager::~SharedMemoryManager() {
    detach();
}

bool SharedMemoryManager::openOrCreate() {
    shm_fd = shm_open(shm_name.c_str(), O_CREAT | O_EXCL | O_RDWR, 0666);

    if (shm_fd >= 0)
    {
        is_creator = true;

        if (ftruncate(shm_fd, static_cast<off_t>(shm_size)) == -1)
        {
            close(shm_fd);
            shm_fd = -1;
            unlink();
            return false;
        }
    
    } else if (errno == EEXIST) {
        is_creator = false;

        shm_fd = shm_open(shm_name.c_str(), O_RDWR, 0666);

        if (shm_fd == -1)
        {
            return false;
        }  
    } else {
        return false;
    }


    mapped_ptr = mmap(nullptr, shm_size, PROT_WRITE | PROT_READ, MAP_SHARED, shm_fd, 0);

    if(mapped_ptr == MAP_FAILED) {
        mapped_ptr = nullptr;
        close(shm_fd);
        shm_fd = -1;
        return false;
    }

    if(is_creator) {
        memset(mapped_ptr, 0, shm_size);
    }

    return true;
    
}


SharedChatData* SharedMemoryManager::getData() const {
    if (mapped_ptr == nullptr)
    {
        return nullptr;
    }

    return static_cast<SharedChatData*>(mapped_ptr);
    
}

bool SharedMemoryManager::isCreator() const {
    return is_creator;
}


void SharedMemoryManager::detach() {
    if (mapped_ptr != nullptr)
    {
        munmap(mapped_ptr, shm_size);
        mapped_ptr = nullptr;
    }

    if (shm_fd != -1)
    {
        close(shm_fd);
        shm_fd = -1;
    }
    
    
}


void SharedMemoryManager::unlink() {
    shm_unlink(shm_name.c_str());
}