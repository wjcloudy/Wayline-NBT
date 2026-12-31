#pragma once
#include "router.hpp"
#include <pthread.h>

namespace wayline {
namespace offline {
// Only the viewer opens/closes files. The calculation uses its own descriptor
// and never touches the car, the UI's route book, or the Manager connection.
class Planner {
    pthread_t worker;
    pthread_mutex_t guard=PTHREAD_MUTEX_INITIALIZER;
    bool running=false,interrupt=false,finished=false;
    int fd=-1;
    Route* output=nullptr;
    Query request;
    Result answer=Idle;
    Stats work;
    const atlas::Region* expected=nullptr;
    unsigned expectedDate=0;
    Result check(int input);
    static bool stopped(void* user);
    static void* run(void* user);
    void reap();
public:
    Stats info;
    long diskBytes=0;
    Result installed=Missing,last=Idle;
    void scan(const char* files,const atlas::Region* region=nullptr,unsigned date=0);
    bool start(const char* files,const Query& q);
    Result poll(Route& route);
    void cancel();
    void stop();
};
}
}
