#pragma once
#include "postcodes.hpp"
#include "car_share.hpp"
#include "nbt/app/companion.hpp"

namespace wayline {
struct Pick {
    Geo p{};
    char label[66]={};
};
struct Matches:Envelope {
    unsigned count=0;
    Pick items[5];
    bool parse(const char* dir,uint32_t request,int64_t wall){
        uint8_t payload[512];
        Buffer b(payload,readFile(dir,"places.wlp",payload,sizeof payload));
        if(!Envelope::parse(b,"WLPLACE1")||id!=request||!current(stamp,wall,25))return false;
        unsigned n=b.u8();
        if(n>5)return false;
        for(unsigned i=0;i<n;i++){
            Pick& hit=items[i];hit.p=Geo::read(b);
            if(!hit.p.valid()||(!hit.p.lat&&!hit.p.lon)||
               !b.string(hit.label,sizeof hit.label,b.u8())||!hit.label[0])return false;
        }
        count=n;return b.finished();
    }
};
struct Request {
    uint32_t id=0,stamp=0;
    char type=0,data[49]={};
    bool ok(int64_t wall)const{
        size_t n=strnlen(data,sizeof data);
        if(!id||!current(stamp,wall,14)||!n||n>=sizeof data||!type||!strchr("FGBNTRI",type))return false;
        return strspn(data,"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ ,.'-")==n;
    }
};
struct Receipt {
    unsigned id=0,stamp=0,result=0,mode=0;
    bool parse(const char* s,int64_t now){
        if(!s||strlen(s)!=18||strspn(s,"0123456789abcdef")!=18||
           s[16]>'5'||s[17]>'6')return false;
        uint32_t values[2]={};
        for(int i=0;i<16;i++)values[i/8]=values[i/8]*16+(s[i]<='9'?s[i]-'0':s[i]-'a'+10);
        if(!current(values[0],now,12)||values[0]<stamp)return false;
        stamp=values[0];id=values[1];result=s[16]-'0';mode=s[17]-'0';return true;
    }
    unsigned available(int64_t now)const{return current(stamp,now,12)?mode:0;}
};
// Companion ownership stays in the service when granted. The page is
// replaced on acknowledgement, viewer disconnect or expiry, never replayed.
struct Board {
    CarShare share;
    Request pending;
    Receipt receipt;
    bool show(nbt::app::Companion& phone,const Request& msg){
        pending=msg;
        if(!phone.available())return false;
        phone.begin();phone.title("Wayline");
        if(msg.id){
            char line[112];
            snprintf(line,sizeof line,"Wayline link %08x %08x %c %s",msg.id,msg.stamp,msg.type,msg.data);
            phone.text(line);
            phone.text("Open BMW iDrive in Wayline Auto for paired controls.");
        }else phone.text("Use BMW iDrive in Wayline Auto to enable dial navigation for this trip.");
        if(share.energy[0])phone.text(share.energy);
        if(share.wheels[0])phone.text(share.wheels);
        return phone.publish();
    }
    void refresh(nbt::app::Companion& phone,uint64_t now,int64_t wall,const Car& car,const Sample& local){
        if(share.began&&share.update(now,wall,car,local))show(phone,pending);
    }
    void revoke(nbt::app::Companion& phone){
        share.stop();show(phone,pending);
    }
    void tick(nbt::app::Companion& phone,int64_t wall){
        if(pending.id&&(!pending.ok(wall)||(receipt.id==pending.id&&receipt.result)))show(phone,Request());
    }
};
struct Controls {
    // Screen state only. The query is never written to the settings file.
    enum Status {Idle,Sent,Delivered,Empty,Unavailable,Review,OpenPhone,TimedOut,NoLink,NeedGPS,OffRoute,OutsideMap,NeedRoutes,NeedAccess,GraphError,NeedGraph};
    enum Mode {Home,Keyboard,Results,Saved,Preview,Offer};
    enum Item {Postcode,Address,FromBMW,Recent,Nearby,End};
    char query[49]={};
    int cursor=0,home=0,row=0;
    int lastAlpha=0,lastDigit=0;
    bool postal=true,digits=false,local=false;
    Status status=Idle;
    Mode mode=Home,resume=Home;
    uint64_t checkAt=0,expires=0,dropHits=0;
    uint32_t counter=0;
    Receipt receipt;
    Request sent;
    Matches hits;
    Suggestions suggestions;
    unsigned available(int64_t now)const{return receipt.available(now);}
    // 1 music, 2 search/review and music, 3 routes and music (legacy),
    // 4 routes and geocoding only, 5 adds incidents to 4, 6 adds incidents
    // to 3. Navigation must never grant media control on its own.
    bool musicReady(int64_t now)const{unsigned m=available(now);return (m&&m<=3)||m==6;}
    bool incidents(int64_t now)const{unsigned m=available(now);return m==5||m==6;}
    const char* alphabet()const{
        // One fixed delete detent immediately before A or 0. LEFT and BACK
        // both return to the parent, preserving this field for re-entry.
        if(digits)return postal?"0123456789\b":"0123456789-.,' \b";
        return postal?"ABCDEFGHIJKLMNOPQRSTUVWXYZ\b":"ABCDEFGHIJKLMNOPQRSTUVWXYZ \b";
    }
    int wheelSize()const{return int(strlen(alphabet()));}
    void rotate(int d,bool showEnd=false){
        auto shift=[&](int& k,int n){if(n>0)k=(k+n+d%n)%n;};
        if(mode==Keyboard)shift(cursor,wheelSize());
        else if(mode==Results)shift(row,int(hits.count));
        else if(mode==Saved)shift(row,3);
        else if(mode==Home)shift(home,showEnd?6:5);
    }
    void bank(bool numbers){
        if(numbers==digits)return;
        (digits?lastDigit:lastAlpha)=cursor;digits=numbers;
        cursor=(digits?lastDigit:lastAlpha)%wheelSize();
    }
    void edit(bool post){
        if(postal!=post){
            query[0]=0;cursor=lastAlpha=lastDigit=0;digits=false;
            suggestions=Suggestions();
        }
        postal=post;mode=Keyboard;row=0;local=false;hits.count=0;
    }
    void suggest(Postcodes& places){
        suggestions=postal?places.find(query):Suggestions();
        if(!postal)return;
        size_t n=strlen(query);
        // Only change banks automatically. All letters and digits remain
        // reachable by tilting down, even for an unlisted / new postcode.
        const uint64_t alpha=(uint64_t(1)<<26)-1;
        if(n<2)bank(false);
        else if(suggestions.next&&!(suggestions.next&alpha))bank(true);
        else if(suggestions.next&&!(suggestions.next&~alpha))bank(false);
        else if(n==2)bank(true);
        else if(n>=4&&query[n-1]<='9'&&query[n-2]<='9')bank(false);
    }
    void type(Postcodes& places,char ch){
        if(status==Sent)return;
        size_t n=strlen(query);
        status=Idle;
        if(!ch||ch=='\b'){
            if(n){
                ch=query[--n];query[n]=0;
                bank((ch>='0'&&ch<='9')||(ch<'A'&&ch!=' '));
                const char* chars=alphabet();const char* spot=strchr(chars,ch);
                if(spot)cursor=int(spot-chars);
            }
        }else if(n<(postal?7:sizeof query-1)){
            if(ch==' '&&(postal||!n||query[n-1]==' '))return;
            query[n]=ch;query[n+1]=0;
        }
        suggest(places);
    }
    static void displayCode(char* out,size_t cap,const char* code){
        int n=int(strlen(code));
        if(n>=5)snprintf(out,cap,"%.*s %s",n-3,code,code+n-3);
        else snprintf(out,cap,"%s",code);
    }
    void displayQuery(char* out,size_t cap)const{
        // Format a complete postcode or the unambiguous start of an inward
        // code. The stored query is a space-free key regardless of grouping.
        size_t n=strlen(query);
        // If the postcode index knows every valid next character and
        // all are letters, the last digit starts the inward code.
        const uint64_t letters=(uint64_t(1)<<26)-1;
        if(postal&&n>=3&&query[n-1]<='9'&&suggestions.next&&!(suggestions.next&~letters))
            snprintf(out,cap,"%.*s %s",int(n-1),query,query+n-1);
        else if(postal&&n>=5&&query[n-1]>='A'&&query[n-2]>='A'&&query[n-3]<='9')
            displayCode(out,cap,query);
        else if(postal&&n>=4&&query[n-1]>='A'&&query[n-2]<='9'&&query[n-3]<='9')
            snprintf(out,cap,"%.*s %s",int(n-2),query,query+n-2);
        else snprintf(out,cap,"%s",query);
    }
    bool shortlist(){
        if(!postal||!suggestions.count)return false;
        hits.count=suggestions.count;
        for(unsigned i=0;i<hits.count;i++){
            const auto& m=suggestions.first[i];
            auto& hit=hits.items[i];hit.p=m.p;
            displayCode(hit.label,sizeof hit.label,m.code);
        }
        local=true;row=0;mode=Results;status=Idle;
        return true;
    }
    bool start(char action,const char* payload,uint64_t now,int64_t wall){
        if(status==Sent&&now<expires)return false;
        if(available(wall)<(action=='R'?3u:(action=='F'||action=='G')?2u:1u)||
           (strchr("BTN",action)&&!musicReady(wall))||(action=='G'&&available(wall)!=2)||(action=='I'&&!incidents(wall))){
            status=available(wall)?OpenPhone:NoLink;return false;
        }
        Request r;
        r.stamp=uint32_t(wall);r.id=uint32_t(now*2654435761u)^(++counter)^r.stamp;
        if(!r.id)r.id=1;
        r.type=action;
        if(!payload||strlen(payload)>=sizeof r.data)return false;
        memcpy(r.data,payload,strlen(payload)+1);
        if(!r.ok(wall))return false;
        sent=r;expires=now+(action=='R'?55000:21000);status=Sent;checkAt=0;
        return true;
    }
    void update(const char* dir,int64_t wall,uint64_t now){
        if(!local&&hits.count&&now>=dropHits&&mode!=Offer){
            hits.count=0;if(mode==Results||mode==Preview)mode=Keyboard;
        }
        if(status!=Sent||sent.type=='L')return; // L is never sent to the phone
        if(now>=expires){status=TimedOut;return;}
        if(receipt.id==sent.id&&receipt.result){
            if((sent.type!='F'&&sent.type!='R')||receipt.result!=1){status=Status(receipt.result+1);return;}
        }
        if(sent.type=='F'&&now>=checkAt){
            checkAt=now+700;
            Matches received{};
            if(received.parse(dir,sent.id,wall)){
                hits=received;local=false;row=0;dropHits=now+300000;
                if(hits.count){if(mode==Keyboard)mode=Results;status=Delivered;}
                else status=Empty;
            }
        }
    }
};
}
