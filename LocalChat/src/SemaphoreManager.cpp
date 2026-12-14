#include "SemaphoreManager.h"
#include <fcntl.h>
#include <sys/stat.h>
#include <ctime>
#include <cerrno>


SemaphoreManager::SemaphoreManager(const std::string& name, unsigned int init_val)
                : sem_name(name), sem_handle(SEM_FAILED), initial_value(init_val) {}

SemaphoreManager::~SemaphoreManager() {
    close();
}



bool SemaphoreManager::open() {

    if (sem_handle != SEM_FAILED) return true;

    sem_handle = sem_open(
        sem_name.c_str(),
        O_CREAT,
        0666,
        initial_value
    );




    return sem_handle != SEM_FAILED;
}



bool SemaphoreManager::wait() {
    if (sem_handle == SEM_FAILED) return false;

    while (sem_wait(sem_handle) == -1)
    {
        if (errno != EINTR) return false;
    }
    

    return true;
}

bool SemaphoreManager::timeWait(int timeout_ms) {

    if (timeout_ms < 0) return false;
    if (sem_handle == SEM_FAILED) return false;

    struct timespec ts;

    if (clock_gettime(CLOCK_REALTIME, &ts) == -1) return false;

    ts.tv_sec += timeout_ms / 1000;
    ts.tv_nsec += (timeout_ms % 1000) * 1000000L;

    if (ts.tv_nsec >= 1000000000L) {
        ts.tv_sec += 1;
        ts.tv_nsec -= 1000000000L;
    }
    

    while (sem_timedwait(sem_handle, &ts) == -1)
    {
        if (errno == EINTR) continue;

        return false;
    }
    

    return true;

}

bool SemaphoreManager::post() {
    if (sem_handle == SEM_FAILED) return false;

    return sem_post(sem_handle) == 0;
}

void SemaphoreManager::close() {
    if (sem_handle != SEM_FAILED)
    {
        sem_close(sem_handle);
        sem_handle = SEM_FAILED;
    }
    
}


void SemaphoreManager::unLink() {
    sem_unlink(sem_name.c_str());
}
