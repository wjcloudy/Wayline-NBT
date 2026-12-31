// The platter only turns with an explicitly shared playback clock.
void platter(int x,int y,double seconds){
    constexpr double tau=6.283185307179586;
    const double angle=fmod(seconds,7.5)*tau/7.5;
    const double p=cos(angle),q=sin(angle);
    halo(x,y,194,190,skin(0x137fea),116);
    screen.disc(x,y+6,131,0x000713,181);
    screen.disc(x,y,130,skin(0x8ec6ea));
    screen.disc(x,y,129,skin(0x031326));
    screen.disc(x,y,126,skin(0x124475));
    screen.disc(x,y,125,skin(0x040b1d));
    for(int j=-122;j<=122;++j)for(int i=-122;i<=122;++i){
        const int d=i*i+j*j;
        if(d<1700||d>14884)continue;
        const double r=sqrt(double(d));
        double h=(i*.52+j*.854)/r;
        double t=h*h*h*h;
        double f=(i*p-j*q)/r;
        unsigned light=unsigned(18+114*t*t+32*f*f*f*f*f*f);
        unsigned c=blend(0x010912,skin(0x3976aa),light);
        if((int(r)%3)==0)c=blend(c,skin(0xbddefb),light/5);
        if((int(r)%22)==0)c=blend(c,skin(0x031127),100);
        screen.pixel(x+i,y+j,c);
    }
    screen.disc(x,y,47,skin(0x081723));
    screen.disc(x,y,45,skin(0x4bbcee));
    screen.disc(x,y,44,skin(0x084d92));
    screen.disc(x,y,35,skin(0x0a376f));
    screen.disc(x,y,12,skin(0x052245));
    screen.disc(x,y,7,skin(0xbfdef6));
    screen.disc(x,y,4,skin(0x031426));
    screen.disc(x+39*p,y+39*q,2.8,white);
    screen.disc(x-39*p,y-39*q,2.8,accent);
}
const char* audioName(int i){return i==Player::Phone?"YouTube Music":"BMW radio";}
void radioArt(){
    int x=208,y=244;
    halo(x,y,195,180,skin(0x137fea),104);
    for(int i=0;i<3;i++)for(int side:{-1,1}){
        double r=46.+i*30;
        for(int k=-26;k<26;++k){
            double a=k*.03,b=(k+1)*.03;
            screen.stroke(x+side*cos(a)*r,y+sin(a)*r,x+side*cos(b)*r,y+sin(b)*r,7,
                blend(skin(0x9eecff),skin(0x1884dc),i*102));
        }
    }
    screen.disc(x,y,24,skin(0x0a4887));screen.disc(x,y,15,white);
    screen.stroke(x,y+35,x-26,y+97,6,accent);screen.stroke(x,y+35,x+26,y+97,6,accent);
    screen.stroke(x-17,y+79,x+17,y+79,5,accent);
}
void transportKey(int x,int y,int key,bool pause,unsigned tint){
    if(key==1&&pause){
        for(int dx:{-7,7}){
            screen.stroke(x+dx,y-12,x+dx,y+12,6,tint);
            screen.disc(x+dx,y-12,3,tint);screen.disc(x+dx,y+12,3,tint);
        }
        return;
    }
    const int dir=key==0?-1:1,origin=key==1?x+3:x-dir*3;
    for(int i=-12;i<13;i++){
        double h=(12.5-i)*.60;
        screen.stroke(origin+i*dir,y-h,origin+i*dir,y+h,1.07,tint);
    }
    if(key!=1)screen.stroke(x+dir*14,y-14,x+dir*14,y+14,4,tint);
}
void music(const State& t){
    const Player& p=t.player;
    const auto& song=p.track;
    const auto wall=t.book.utc;
    const bool choose=p.panel==Player::Sources,connected=t.demo||t.remote.musicReady(wall);
    const int focus=choose?p.pick:int(p.source);
    const bool phone=focus==Player::Phone,live=connected&&song.live(wall);
    const unsigned pos=live?song.position(wall):0;
    if(choose){
        text(60,151,6,white,"Audio controls");
        text(-776,149,2,dim,"Turn and press");
        focusBand(52,193+motion.dy(116),733,102);
        for(int i=0;i<2;i++){
            int y=193+i*116;bool on=focus==i;
            icon(i==0?Music:CarIcon,78,y+32,on?accent:dim);
            text(135,y+43,6,on?white:dim,"%s",audioName(i));
            text(135,y+79,2,on?accent:dim,"%s",i==0?"Phone controls over the Wayline link":"Stations and presets in iDrive");
            if(i==int(p.source))screen.disc(738,y+50,5.5,mint);
        }
        text(58,462,2,white,"Choose the controls to show here.");
        text(58,506,1,accent,"Switch the actual audio input in BMW iDrive.");
    }else if(phone){
        platter(205,236,live?pos:0.);
        text(380,148,2,accent,"%s",live?song.phase==2?"Playing":song.phase==1?"Paused":"Buffering":
            connected?"Phone controls":"Bluetooth audio");
        if(live){
            const char* label=song.title[0]?song.title:"YouTube Music";
            char first[90];cut(first,sizeof first,label,6,418);
            text(378,203,6,white,"%s",first);
            if(strcmp(first,label)){
                size_t len=strlen(first);
                fit(380,236,3,white,417,label+(len>=3?len-3:0));
            }
            fit(381,275,2,dim,414,song.artist);
            if(song.duration){
                level(380,301,413,100.*pos/song.duration);
                text(380,345,1,white,"%u:%02u",pos/60,pos%60);
                text(-793,345,1,dim,"%u:%02u",song.duration/60,song.duration%60);
            }
        }else{
            text(377,221,6,white,"YouTube Music");
            text(380,269,2,dim,song.waiting(wall)?"Open YouTube Music":"Start playback on Android");
            text(380,314,1,accent,connected?"Uses your active phone player":"Connect for dial controls");
        }
        if(connected&&!song.waiting(wall)){
            int pos=175+motion.dx(246);
            halo(pos,418,126,69,skin(0x086be5),139);
            activeLine(pos-71,464,142);
            for(int i=0;i<3;++i){
                int mid=175+i*246;bool on=i==p.key;
                transportKey(mid,398,i,live&&song.phase==2,on?white:dim);
                centre(mid,446,2,on?white:dim,i==0?"Previous":i==2?"Next":
                       live&&song.phase!=3?(song.phase==2?"Pause":"Play"):"Play / pause");
            }
            cue(57,510,Control::Turn,"Choose");
            cue(311,510,Control::Press,"Select");
        }else{
            rect(58,451,721,1,skin(0x27415d));
            cue(58,510,Control::Press,"Phone setup",2);
        }
        cue(575,510,Control::Right,"Audio controls",2);
    }else{
        radioArt();
        const Radio& r=t.radio;
        if(r.textAt||r.serviceAt){
            text(380,156,2,accent,r.dab?"Last DAB update":"Last FM update");
            fit(377,221,6,white,410,r.serviceAt?r.service:"Radio text");
            if(r.textAt){
                char first[97];cut(first,sizeof first,r.info,2,405);
                text(380,274,2,dim,"%s",first);
                if(strcmp(first,r.info)&&strlen(first)>3)fit(380,310,2,dim,405,r.info+strlen(first)-3);
            }
            uint64_t stamp=std::max(r.textAt,r.serviceAt);
            text(380,354,1,accent,"Received %u s ago",unsigned((t.now-stamp)/1000));
        }else{
            text(380,156,2,accent,"Factory audio");
            text(377,228,7,white,"BMW radio");
            text(380,284,2,dim,"Use the car's station presets");
            text(380,328,2,dim,"and volume control.");
        }
        rect(58,451,721,1,skin(0x27415d));
        cue(58,510,Control::Press,"Audio controls",2);
        text(-778,510,1,dim,"MAP for navigation");
    }
    title(Music,audioName(focus));
    if(phone){
        linkStatus(t,211,true);rule(239);
        rowLabel(Mark::Wireless,283,3,white,"Choose Bluetooth in iDrive");
        rowLabel(Mark::Phone,322,1,dim,"Play YouTube Music on your phone.");
        rowLabel(Mark::Settings,375,1,dim,"On the phone, open Car link,");
        text(948,408,1,dim,"then choose YouTube Music.");
        rule(443);
        rowLabel(Mark::Sound,491,1,accent,live?"Use BMW volume controls.":"Track details are optional.");
    }else{
        rowLabel(Mark::Radio,216,3,white,"DAB and FM");
        rule(246);
        rowLabel(Mark::Menu,298,2,dim,"MENU twice opens Manager.");
        rowLabel(Mark::Media,343,2,dim,"Select Radio in BMW Media.");
        rowLabel(Mark::Info,403,1,dim,"Radio text depends on the tuner.");
        rule(447);
        if(t.radio.reports)rowLabel(Mark::Data,496,1,accent,"Tuner reports received   %u",t.radio.reports);
        else rowLabel(Mark::Network,496,1,accent,t.radio.fd<0?"Radio text unavailable":t.radio.up?"Waiting for radio text":"Waiting for tuner link");
    }
}
