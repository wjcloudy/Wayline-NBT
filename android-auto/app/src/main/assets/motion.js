// Display-only camera samples. The trip, guidance and energy model always use measured fixes.
const METRES_PER_MILE=1609.344;
function routeIndex(line,miles){
 let lo=0,hi=line.length;
 while(lo<hi){
   const i=(lo+hi)>>>1;
   if(line[i][2]<=miles)lo=i+1;else hi=i;
 }
 return lo;
}
const mixPoint=(a,b,t)=>[a[0]+(b[0]-a[0])*t,a[1]+(b[1]-a[1])*t];
function routePoint(line,miles){
 const i=routeIndex(line,miles);
 if(i===0)return line[0];
 if(i===line.length)return line[i-1];
 const a=line[i-1],b=line[i];
 return mixPoint(a,b,(miles-a[2])/(b[2]-a[2]));
}
function separation(a,b){
 return 111320*Math.hypot((b[0]-a[0])*Math.cos(a[1]*Math.PI/180),b[1]-a[1]);
}
function direction(a,b){
 return Math.atan2((b[0]-a[0])*Math.cos(a[1]*Math.PI/180),b[1]-a[1]);
}
function angleDelta(to,from){return Math.atan2(Math.sin(to-from),Math.cos(to-from))}
function roadHeading(line,at,speed,ahead=false){
 const radius=ahead?9+Math.min(11,speed*.38):4+Math.min(7,speed*.25);
 const a=routePoint(line,at-radius/METRES_PER_MILE);
 const b=routePoint(line,at+(ahead?radius*2.05:radius+1)/METRES_PER_MILE);
 if(separation(a,b)>radius*.5)return direction(a,b);
 const before=routePoint(line,at-1/METRES_PER_MILE),after=routePoint(line,at+1/METRES_PER_MILE);
 return separation(before,after)>.25?direction(before,after):null;
}
// Use the same two continuous angles as the projected and NBT maps.
class MapHeading {
 update(goal,seconds,camera){
   this.moving=false;
   if(!Number.isFinite(this.value)||seconds==null){
     this.value=goal;this.rate=0;return goal;
   }
   const elapsed=Math.min(.12,Math.max(0,seconds)),steps=Math.max(1,Math.ceil(elapsed*90));
   const w=camera?6.2:15,cap=camera?1.35:2.8,dt=elapsed/steps;
   const accel=(camera?5:14)*dt,decay=Math.exp(-w*dt);
   const target=this.value+angleDelta(goal,this.value);
   for(let i=0;i<steps;i++){
     const v=(this.rate+w*(w*(target-this.value)-this.rate)*dt)*decay;
     const speed=Math.max(-cap,Math.min(cap,this.rate+Math.max(-accel,Math.min(accel,v-this.rate))));
     this.value+=.5*(this.rate+speed)*dt;
     this.rate=speed;
   }
   this.moving=Math.abs(target-this.value)>.0005||Math.abs(this.rate)>.003;
   if(!this.moving){this.value=target;this.rate=0}
   return this.value;
 }
}

class FollowMotion {
 reset(){this.fix=null}
 read(s,now,wall){
   // No dead reckoning for network locations, lost routes or a car on a ferry/train.
   if(!s.valid||!s.here||!s.gpsTime||!s.line?.length||s.chargingNow||s.aboard||s.motionBlocked){
     this.reset();return null;
   }
   const old=this.fix;
   const same=old&&old.trip===s.tripId&&old.version===s.routeVersion;
   // Battery, service and traffic updates can republish a fix. Never extend its lifetime.
   if(same&&s.gpsTime<=old.id)return this.sample(now);
   const age=wall-s.gpsAt;
   if(!(age>=-100&&age<1500)){
     this.reset();return null;
   }
   const speed=s.speedFresh&&s.speed>=0&&s.speed<=230?s.speed/3.6:0;
   const course=speed>=2&&Number.isFinite(s.course)?s.course*Math.PI/180:null;
   const onLine=routePoint(s.line,s.progress);
   // Compare GPS course to the local road, independently of the camera looking into the turn.
   let alignment=1;
   if(course!=null){
     const before=routePoint(s.line,s.progress-4/METRES_PER_MILE);
     const after=routePoint(s.line,s.progress+4/METRES_PER_MILE);
     const incoming=separation(before,onLine)>.5?Math.cos(course-direction(before,onLine)):-1;
     const outgoing=separation(onLine,after)>.5?Math.cos(course-direction(onLine,after)):-1;
     alignment=Math.max(incoming,outgoing);
   }
   const matched=s.gpsAccuracy<=25&&alignment>.45&&
     separation(s.here,onLine)<=Math.min(18,Math.max(6,s.gpsAccuracy*1.5));
   const stop=speed<1;
   const continuous=same&&s.gpsTime-old.id<3000&&now-old.start<3000;
   const previous=continuous?this.sample(now):null;
   // Anchor drift to the first stopped fix, so small changes cannot accumulate.
   if(continuous&&stop&&old.stop&&separation(s.here,old.anchor)<=Math.min(12,Math.max(6,s.gpsAccuracy))){
     old.id=s.gpsTime;old.start=now;old.base=previous.progress;
     old.point=previous.here;old.offset=0;old.from=null;old.duration=0;
     return this.sample(now);
   }
   const point=matched?onLine:s.here;
   const v=matched&&!stop?speed*Math.max(.75,alignment):0;
   const limit=Math.min(s.line.at(-1)[2],s.progress+(s.viaMiles??Infinity));
   const f=this.fix={trip:s.tripId,version:s.routeVersion,id:s.gpsTime,
     line:s.line,base:s.progress,point,anchor:s.here,start:now,age:Math.max(0,age),
     matched,course,speed,v,stop,limit,offset:0,from:null,duration:0};
   // Blend GPS corrections in route distance, not across the inside of a corner.
   // Reacquisition, large discontinuities and a new route start at the new fix.
   if(previous&&separation(previous.here,point)<65){
     const delta=previous.progress-this.project(now);
     if(Math.abs(delta)*METRES_PER_MILE<55){
       f.offset=delta;
       if(!matched||!old.matched)f.from=previous.here;
       f.duration=stop?300:Math.min(900,Math.max(460,delta*METRES_PER_MILE*1500/Math.max(1,v)));
     }
   }
   return this.sample(now);
 }
 project(now){
   const f=this.fix;
   // Normal GPS cadence is 1 Hz. Coast for at most 1.25 seconds or 40 metres.
   const seconds=Math.max(0,Math.min(1.25,(now-f.start+f.age)/1000));
   return Math.min(f.limit,f.base+Math.min(40,seconds*f.v)/METRES_PER_MILE);
 }
 sample(now){
   const f=this.fix;
   const u=f.duration?Math.min(1,Math.max(0,(now-f.start)/f.duration)):1;
   const blend=u*u*(3-2*u);
   const projected=this.project(now);
   const progress=Math.max(0,Math.min(f.limit,projected+f.offset*(1-blend)));
   let here=f.matched?routePoint(f.line,progress):f.point;
   if(f.from&&u<1)here=mixPoint(f.from,here,blend);
   let heading=f.matched?roadHeading(f.line,progress,f.speed):f.course;
   let ahead=heading;
   if(f.matched&&heading!=null){
     const future=roadHeading(f.line,progress,f.speed,true);
     if(future!=null)ahead+=.72*Math.max(-.76,Math.min(.76,angleDelta(future,heading)));
     const measured=roadHeading(f.line,f.base,f.speed);
     if(f.speed>=3&&f.course!=null&&measured!=null){
       const delta=angleDelta(f.course,measured),bias=delta*Math.max(0,1-Math.abs(delta)/.96);
       heading+=.45*bias;ahead+=.24*bias;
     }
   }
   const moving=f.v>0&&now-f.start+f.age<1250&&projected<f.limit&&
     (projected-f.base)*METRES_PER_MILE<40;
   return {here,progress,heading,ahead,animate:u<1||moving};
 }
}
