void faultPage(const State& t){
    const FaultScan& f=t.faults;
    const bool single=f.unit>=0,detail=single&&f.detail>0;
    const int index=single?f.unit:f.cursor-1;
    const bool enable=!t.demo&&!t.nativeActive();
    int read=0,answered=0,total=0,failing=0;
    for(const auto& r:f.result){
        read+=bool(r.at);answered+=r.answered();total+=r.total;failing+=r.active;
    }
    halo(343,270,475,206,skin(0x094883),55);
    text(56,134,6,white,"%s",single?units[f.unit].name:"Control units");
    if(single)text(-783,132,2,accent,"%s",units[f.unit].tag);
    if(!single)text(-783,132,2,accent,"%d / %d checked",read,unitCount);
    focusBand(50,155+motion.dy(64),739,59);
    for(int i=f.top();i<std::min(f.rows(),f.top()+5);i++){
        bool focused=f.focus()==i;
        unsigned colour=focused?white:skin(0xc5d7eb);
        int y=155+(i-f.top())*64;
        if(!i){
            icon(f.busy()?Clock:Graph,68,y+12,accent);
            text(128,y+39,4,colour,"%s",f.busy()?"Stop scan":enable?"Car reading settings":
                single?"Read this unit":"Read all units");
            text(-765,y+39,2,accent,"%s",f.busy()?units[f.job].tag:t.demo?"Simulation":"Read only");
        }else if(single){
            const auto& code=f.result[index].list[i-1];
            text(76,y+39,5,colour,"%06X",code.id());
            text(272,y+39,3,code.priority()==0?amber:dim,"%s",code.state());
            text(-762,y+39,2,code.bits()&128?amber:accent,code.bits()&128?"Warning requested":"Status %02X",code.bits());
        }else{
            const auto& unit=units[i-1];
            const auto& r=f.result[i-1];
            text(74,y+39,3,focused?accent:dim,"%s",unit.tag);
            fit(175,y+39,3,colour,349,unit.name);
            bool running=f.busy()&&f.job==i-1;
            unsigned c=running?accent:!r.at?dim:!r.answered()||r.active?amber:r.total?accent:mint;
            if(!running&&r.total)text(-763,y+39,2,c,"%u  /  %s",unsigned(r.total),r.answer());
            else text(-763,y+39,2,c,"%s",running?"Checking":r.answer());
        }
    }
    if(f.rows()>5){
        int h=304*5/f.rows();
        int y=163+(304-h)*f.top()/(f.rows()-5);
        rect(803,163,3,304,skin(0x213852));rect(803,y,3,h,skin(0x6ed6ff));
    }
    if(single&&f.rows()==1){
        const auto& r=f.result[f.unit];
        centre(415,318,5,r.status||r.nrc?amber:white,!r.at?"No scan yet":r.answered()?"No matching codes returned":r.answer());
        centre(415,368,2,dim,!r.at?(enable?"Press for car reading settings.":t.parkedEntry()?"Press to check this unit.":"Park and wait for speed data."):!r.answered()?"Check the car is awake and try again.":"This result covers this unit only.");
    }
    if(f.busy())text(57,515,1,accent,"BACK to stop after this request");
    else if(single&&!f.detail)cue(56,515,Control::Press,enable?"Set up car readings":"Read this unit");
    else if(single)text(57,515,1,accent,"Turn to inspect codes   /   BACK to control units");
    else if(f.cursor)cue(56,515,Control::Right,"Inspect unit");
    else cue(56,515,Control::Press,enable?"Set up car readings":"Read all units");
    if(detail){
        const auto& r=f.result[index];
        const auto& code=r.list[f.detail-1];
        char label[36];snprintf(label,sizeof label,"%s   %06X",units[index].tag,code.id());
        title(Graph,label);
        statusLine(215,Mark::History,"On last read",code.state(),code.priority()==0?amber:accent);
        rule(240);
        statusLine(283,Mark::Confirm,"Confirmed",code.bits()&8?"Yes":"No");
        statusLine(328,Mark::Wait,"Pending",code.bits()&4?"Yes":"No");
        statusLine(373,Mark::Refresh,"This cycle",code.bits()&2?"Failed":"No flag");
        statusLine(418,Mark::Warning,"Warning light",code.bits()&128?"Requested":"No flag");
        rule(444);
        rowLabel(Mark::Info,488,1,dim,t.demo?"Example code   /   Simulation":"Use the code with BMW service data.");
    }else if(index>=0){
        const auto& r=f.result[index];
        char label[36];snprintf(label,sizeof label,"%s   /   %02X",units[index].tag,units[index].address);
        title(CarIcon,label);
        statusLine(213,Mark::History,"Last check",r.answer(),r.active?amber:accent);
        stat(266,Mark::Report,"Fault codes",r.answered()?double(r.total):NAN,0,"");
        stat(318,Mark::Warning,"Active at scan",r.answered()?double(r.active):NAN,0,"",r.active?amber:white);
        rule(347);
        if(r.at)rowLabel(Mark::Time,392,2,dim,"Checked %u s ago",unsigned((t.now-r.at)/1000));
        else rowLabel(Mark::Wait,392,2,dim,"No reading in this session");
        if(r.nrc)rowLabel(Mark::Warning,435,1,amber,"Unit response   %02X",unsigned(r.nrc));
        else if(r.via)statusLine(435,Mark::Link,"Via",r.via==1?"Gateway":"Head unit");
        rowLabel(Mark::Info,505,1,accent,r.total>r.count?"First 32 shown, active codes first.":"Reading never clears fault memory.");
    }else{
        title(Graph,f.busy()?"Scanning":"Fault memory");
        statusLine(206,Mark::Data,"Readings",t.demo?"Demo":t.diagText(),accent);
        stat(255,Mark::Units,"Units answered",answered,0,"");
        stat(304,Mark::Report,"Codes returned",answered?double(total):NAN,0,"");
        stat(353,Mark::Warning,"Active at scan",answered?double(failing):NAN,0,"",failing?amber:white);
        if(f.busy()){
            level(910,386,423,read*100./unitCount);
            rowLabel(Mark::Scan,448,3,white,"Checking %s",units[f.job].tag);
        }else{
            rule(385);
            const char* note=t.demo?"Simulated responses":!t.granted()?"Diagnostics not granted":enable?"Enable car readings first":
                !t.parkedEntry()?"Need a fresh zero speed":f.note==FaultScan::NeedPark?"Stopped   /   Speed changed":
                f.note==FaultScan::Busy?"Connection busy":f.note==FaultScan::Lost?"Scan interrupted":
                f.note==FaultScan::Interrupted?"Scan stopped":f.note==FaultScan::Complete?"Last scan finished":"Ready while parked";
            fit(910,437,3,white,436,note);
        }
        rowLabel(Mark::Info,488,1,dim,"Units without a reply are unchecked.");
        rowLabel(Mark::Lock,518,12,accent,"No clearing or coding.");
    }
}
