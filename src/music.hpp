#pragma once
#include "routes.hpp"

namespace wayline {
// An Android session can opt in to share YouTube Music metadata. Text uses
// three separate Foundry events (24 bytes each) with the same track token
// as the timestamped playhead. Never assemble a title across a track change.
struct NowPlaying {
    unsigned stamp=0,token=0,phase=0,elapsed=0,duration=0;
    char title[49]={},artist[25]={};
    bool valid()const{
        return !title[48]&&!artist[24]&&phase<=4&&duration<=86400&&elapsed<=86400;
    }
    bool live(int64_t now)const{return phase&&phase<4&&valid()&&current(stamp,now,12);}
    bool waiting(int64_t now)const{return phase==4&&current(stamp,now,12);}
    unsigned position(int64_t now)const{
        unsigned p=elapsed+(phase==2&&now>stamp&&live(now)?unsigned(now-stamp):0u);
        return duration&&p>duration?duration:p;
    }
    void expire(int64_t now){
        if(stamp&&!current(stamp,now,12))*this=NowPlaying();
    }
    static unsigned number(const char* s,int n){
        unsigned v=0;
        for(int j=0;j<n;j++)v=16*v+unsigned(s[j]<='9'?s[j]-'0':s[j]-'a'+10);
        return v;
    }
    bool receive(const char* id,const char* data,int64_t now){
        constexpr const char* digits="0123456789abcdef";
        if(!id||!data||strlen(id)!=11||strncmp(id,"ym",2)||strspn(id+3,digits)!=8)return false;
        unsigned key=number(id+3,8);
        size_t n=strlen(data);
        if(id[2]=='s'){
            if(n!=21||strspn(data,digits)!=21||data[8]>'4')return false;
            unsigned at=number(data,8),pos=number(data+9,6),len=number(data+15,6);
            if(!current(at,now,12)||at<stamp||len>86400||pos>86400||(len&&pos>len))return false;
            if(token!=key||data[8]=='0'||data[8]=='4')*this=NowPlaying();
            token=key;phase=unsigned(data[8]-'0');stamp=at;
            elapsed=pos;duration=len;return true;
        }
        if(!live(now)||key!=token||n>24)return false;
        for(size_t i=0;i<n;i++)if(data[i]<' '||data[i]>'~'||data[i]==',')return false;
        char* field=id[2]=='t'?title:id[2]=='u'?title+24:id[2]=='a'?artist:nullptr;
        if(!field||(field==title+24&&strlen(title)<24))return false;
        if(field==title)memset(title,0,sizeof title);
        else memset(field,0,25);
        memcpy(field,data,n);
        return true;
    }
};
struct Player {
    enum Source {Phone,Factory};
    enum Panel {Controls,Sources};
    Source source=Phone;
    Panel panel=Controls;
    int pick=Phone,key=1;
    NowPlaying track;
    void sources(){pick=source;panel=Sources;}
    void choose(){source=Source(pick);key=1;panel=Controls;}
    void rotate(int d){
        if(panel==Sources)pick=(pick+d%2+2)%2;
        else if(source==Factory){sources();rotate(d);}
        else key=(key+d%3+3)%3;
    }
};
}
