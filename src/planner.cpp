#include "planner.hpp"
#include "nbt/app/log.hpp"
#include <new>
namespace wayline {
namespace offline {
Result Planner::check(int input){
    Result r=inspect(input,info);
    if(r==Ready&&((expected&&!expected->same(*info.region))||(expectedDate&&info.date!=expectedDate))){
        info=Stats();return Bad;
    }
    return r;
}
void Planner::scan(const char* files,const atlas::Region* region,unsigned date){
    expected=region;expectedDate=date;
    int input=openRead(files,"uk.wlg");
    installed=check(input);
    diskBytes=input<0?0:std::max(0L,long(lseek(input,0,SEEK_END)));
    if(input>=0)close(input);
}
bool Planner::stopped(void* user){
    auto& self=*static_cast<Planner*>(user);
    pthread_mutex_lock(&self.guard);
    bool abort=self.interrupt;
    pthread_mutex_unlock(&self.guard);
    return abort;
}
void* Planner::run(void* user){
    auto& self=*static_cast<Planner*>(user);
    self.answer=calculate(self.fd,self.request,*self.output,self.work,stopped,user);
    pthread_mutex_lock(&self.guard);
    self.finished=true;
    pthread_mutex_unlock(&self.guard);
    return nullptr;
}
bool Planner::start(const char* files,const Query& q){
    if(running){last=Cancelled;return false;}
    request=q;
    fd=openRead(files,"uk.wlg");
    installed=check(fd);
    if(installed!=Ready){
        last=installed;
        if(fd>=0)close(fd);
        fd=-1;return false;
    }
    interrupt=finished=false;
    output=new(std::nothrow) Route();
    if(!output||pthread_create(&worker,nullptr,run,this)!=0){
        delete output;output=nullptr;close(fd);fd=-1;
        last=TooLarge;return false;
    }
    running=true;last=Searching;
    return true;
}
void Planner::reap(){
    pthread_join(worker,nullptr);
    close(fd);fd=-1;running=false;
}
Result Planner::poll(Route& route){
    if(!running)return Idle;
    pthread_mutex_lock(&guard);
    bool ready=finished;
    pthread_mutex_unlock(&guard);
    if(!ready)return Searching;
    reap();
    last=interrupt?Cancelled:answer;
    if(!interrupt)info=work;
    // A field diagnostic without addresses, road names, or coordinates.
    nbt::app::log_info("Offline routing: %s, %u pages",reason(last),work.pages);
    if(last==Ready)route=*output;
    delete output;output=nullptr;
    return last;
}
void Planner::cancel(){
    if(running){
        pthread_mutex_lock(&guard);
        interrupt=true;
        pthread_mutex_unlock(&guard);
    }
}
void Planner::stop(){
    if(!running)return;
    cancel();reap();delete output;output=nullptr;
}
}
}
