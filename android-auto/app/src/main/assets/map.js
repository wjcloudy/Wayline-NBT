const canvas=document.getElementById('surface'), ctx=canvas.getContext('2d');
const merc=([x,y])=>[(x+180)/360,(1-Math.asinh(Math.tan(y*Math.PI/180))/Math.PI)/2];
let tileUrl,tiles=new Map(),focused=true,mapFrame=0,mapReady=false;
const motion=new FollowMotion();
const mapHeading=new MapHeading(),carHeading=new MapHeading();
const reduceMotion=matchMedia('(prefers-reduced-motion: reduce)');
function refreshMap(){
 if(mapReady&&!mapFrame&&!document.hidden)mapFrame=requestAnimationFrame(draw);
}
document.addEventListener('visibilitychange',()=>{
 motion.reset();camera=null;
 cancelAnimationFrame(mapFrame);mapFrame=0;
 if(!document.hidden)refreshMap();
});
reduceMotion.addEventListener('change',refreshMap);
function getTile(key,browse=false){
 if(offline[key])return offline[key];
 if(!isTrip&&!browse)return demoTiles[key];
 if(tiles.has(key))return tiles.get(key);
 if(tiles.size>56)tiles.delete(tiles.keys().next().value);
 tiles.set(key,null);
 if(!tileUrl)tileUrl=fetch('https://tiles.openfreemap.org/planet').then(r=>r.json()).then(d=>{
   let t=d.tiles[0];if(!t.startsWith('https://tiles.openfreemap.org/'))throw Error();return t;
 });
 let [z,x,y]=key.split('/');
 tileUrl.then(t=>fetch(t.replace('{z}',z).replace('{x}',x).replace('{y}',y)))
   .then(r=>{if(!r.ok)throw Error();return r.arrayBuffer()})
   .then(b=>{tiles.set(key,tileData(new Uint8Array(b),z==='14'));refreshMap();queueAtlas();queueRoutes()})
   .catch(()=>{tileUrl=null;setTimeout(()=>tiles.delete(key),30000)});
}
let showFlow=false,flowStatus='';
const flowTiles=new Map();
let flowRevision=0;
function resetFlow(){
 showFlow=false;flowRevision++;flowTiles.clear();flowStatus='';
}
function drawFlow(c,coords,ts){
 let pending=0,failed=0;
 for(const [id,x,y] of coords){
   let t=flowTiles.get(id);
   if(!t||Date.now()-t.time>=120000){
     if(flowTiles.size>=56)flowTiles.delete(flowTiles.keys().next().value);
     t={time:Date.now(),image:new Image()};
     flowTiles.set(id,t);
     t.image.onload=()=>{t.loaded=true;flowRevision++;refreshMap();queueAtlas()};
     t.image.onerror=()=>{t.failed=true;flowRevision++;refreshMap()};
     t.image.src='https://flow.wayline.invalid/'+id+'?at='+t.time;
   }
   if(t.loaded)c.drawImage(t.image,x,y,ts,ts);
   else if(t.failed)failed++;
   else pending++;
 }
 flowStatus=failed?'Flow coverage incomplete':pending?'Updating flow…':'Traffic flow on';
 if(modal==='traffic'&&$('flowStatus'))$('flowStatus').textContent=flowStatus;
}
let bearing=0,previousHeadingTrip=null,camera=null,pan=null,zoom=1;
const touches=new Map();
let gesture=null,overviewTimer,manualView=null;
function following(){return focused&&!pan&&zoom===1}
function mapAction(){return following()?'Show full route':'Follow car'}
function followCar(){
 clearTimeout(overviewTimer);
 focused=true;recenter();
}
function endOverview(){
 if(holdingControl||gesture){overviewTimer=setTimeout(endOverview,250);return}
 followCar();render();
}
function toggleMapView(){
 if(!following())followCar();
 else{
   focused=false;recenter();
   if(playing||state.speed>7)overviewTimer=setTimeout(endOverview,8000);
 }
 render();
}
function recenter(){pan=null;zoom=1;manualView=gesture=null;touches.clear()}
function fingers(){
 const [a,b]=touches.values();
 if(!b)return {x:a[0],y:a[1],span:0};
 return {x:(a[0]+b[0])/2,y:(a[1]+b[1])/2,span:Math.hypot(a[0]-b[0],a[1]-b[1])};
}
// Project the pinch midpoint onto the same ground plane as the last rendered
// frame. Keep that world point under the fingers across one/two-finger changes.
function groundDelta(view,x,y){
 const [u,v]=view.lens.inverse(x-view.rect.left,y-view.rect.top);
 const dx=u-view.cx,dy=v-view.cy,c=Math.cos(view.angle),s=Math.sin(view.angle);
 return [dx*c+dy*s,dy*c-dx*s];
}
function startGesture(tap){
 const view=manualView||gesture?.view||{rect:canvas.getBoundingClientRect(),lens:camera.lens,cx:canvas.clientWidth/2,
   cy:camera.cy,angle:camera.angle,scale:camera.scale,pitch:camera.pitch,center:camera.center};
 const start=fingers(),delta=groundDelta(view,start.x,start.y),center=pan||view.center;
 const anchor=center.map((v,i)=>v+delta[i]/(view.scale*zoom));
 gesture={view,start,anchor,zoom,tap,moved:false};
}
canvas.addEventListener('pointerdown',e=>{
 if(!isTrip||!state.valid||!camera||camera.flying||touches.size>=2)return;
 canvas.setPointerCapture(e.pointerId);
 touches.set(e.pointerId,[e.clientX,e.clientY]);
 startGesture(touches.size===1);
});
canvas.addEventListener('pointermove',e=>{
 if(!touches.has(e.pointerId)||!gesture)return;
 touches.set(e.pointerId,[e.clientX,e.clientY]);
 const {view,start,anchor}=gesture,now=fingers();
 if(!gesture.moved&&Math.hypot(now.x-start.x,now.y-start.y)<3&&Math.abs(now.span-start.span)<3)return;
 gesture.moved=true;gesture.tap=false;
 if(start.span>5)zoom=Math.max(.65,Math.min(4,gesture.zoom*now.span/start.span));
 const delta=groundDelta(view,now.x,now.y);
 pan=anchor.map((v,i)=>v-delta[i]/(view.scale*zoom));
 if(!manualView){
   manualView=view;
   clearTimeout(overviewTimer);
   $('focus').hidden=false;$('focus').innerHTML=icon('focus',21);
   $('focus').title=$('focus').ariaLabel=mapAction();
   if($('go').dataset.toggle==='true'){$('go').innerHTML=icon('nav',19)+' '+mapAction();$('actions')._panel=null}
 }
 refreshMap();
});
for(const event of ['pointerup','pointercancel','lostpointercapture'])canvas.addEventListener(event,e=>{
 if(!touches.has(e.pointerId))return;
 if(event==='pointerup'&&gesture?.tap&&camera?.overviewPins?.length){
   const x=e.clientX-gesture.view.rect.left,y=e.clientY-gesture.view.rect.top;
   let best=null,distance=23;
   for(const pin of camera.overviewPins){
     const d=Math.hypot(x-pin.x,y-pin.y);
     if(d<distance){distance=d;best=pin}
   }
   if(best)openOverviewStop(best.s.id);
 }
 touches.delete(e.pointerId);
 if(touches.size)startGesture(false);
 else{gesture=null;refreshMap()}
});
// Cache world coordinates for a long route while browsing. A road can leave
// the viewport and return later, so retain separate runs and crossing segments.
const browseRoutes=new WeakMap();
function visibleRoute(line,first,here,left,top,right,bottom){
 let world=browseRoutes.get(line);
 if(!world){world=line.map(merc);browseRoutes.set(line,world)}
 const runs=[];
 let a=here,run=null;
 for(let i=first;i<world.length;i++){
   const b=world[i];
   if((a[0]<left&&b[0]<left)||(a[0]>right&&b[0]>right)||(a[1]<top&&b[1]<top)||(a[1]>bottom&&b[1]>bottom))run=null;
   else{
     if(!run){run=[a];runs.push(run)}
     run.push(b);
   }
   a=b;
 }
 return runs;
}
// Reuse vector paths as the camera moves instead of rebuilding every street per frame.
const tilePaths=new WeakMap();
function layerPath(data,k){
 let paths=tilePaths.get(data);
 if(!paths){paths=[];tilePaths.set(data,paths)}
 if(!paths[k]){
   const result=new Path2D();
   for(const path of data[k]){
     const start=k===10?1:0;
     result.moveTo(path[start],path[start+1]);
     for(let i=start+2;i<path.length;i+=2)result.lineTo(path[i],path[i+1]);
   }
   paths[k]=result;
 }
 return paths[k];
}
// Follow at up to 60 frames per second. Carry the frame deadline forward
// so small scheduling variations don't turn every other frame into a skip.
let nextFollowFrame=0;
// The incident feed uses absolute miles along the route. Never add its delay here.
// The service has already included matched delays in the journey time.
function overviewIncidents(c,line,progress,pos){
 if(!line?.length)return;
 c.save();c.lineCap='round';
 for(const t of state.traffic?.items||[]){
   const start=Math.max(progress,t.start),end=Math.min(t.end,progress+45,line.at(-1)[2]);
   if(!(start<=end))continue;
   const [x,y]=pos(routePoint(line,start)),color=t.delay>=600?'#d72c31':'#ed7808';
   if(t.matched){
     c.beginPath();c.moveTo(x,y);
     for(let i=routeIndex(line,start);i<line.length&&line[i][2]<end;i++)c.lineTo(...pos(line[i]));
     c.lineTo(...pos(routePoint(line,end)));
     c.strokeStyle='white';c.lineWidth=7;c.stroke();c.strokeStyle=color;c.lineWidth=4;c.stroke();
   }
   // At country scale a whole queue may be narrower than a pixel.
   c.beginPath();c.arc(x,y,5,0,Math.PI*2);
   c.fillStyle=t.matched?color:'white';c.fill();c.strokeStyle=t.matched?'white':color;c.lineWidth=2;c.stroke();
 }
 c.restore();
}
// Fit the full route around the actual controls. At motorway speed the speed
// sign and traffic chip can otherwise cover the car or destination completely.
function overviewFit(route,sites,boxes,w,h,top,mid,width,height){
 const samples=[route[0],route.at(-1),...sites.map(s=>merc([s.lon,s.lat]))];
 const bottom=h-40,room=Math.max(54,bottom-top);
 const fit=Math.min((w-54)/width,Math.max(30,room-50)/height,1450000);
 let best,score=Infinity;
 for(const k of [1,.94,.86,.76,.65]){
   const scale=fit*k,dx=Math.max(0,(w-width*scale-50)/2),dy=Math.max(0,(room-height*scale-46)/2);
   for(const fx of [0,-.25,.25,-.5,.5,-.75,.75,-1,1])for(const fy of [0,-.5,.5,-1,1]){
     const x=w/2+fx*dx,y=top+room/2+fy*dy;
     let cost=(1-k)*100+Math.abs(fx*dx)*.12+Math.abs(fy*dy)*.12;
     if(cost>=score)continue;
     for(let i=0;i<samples.length;i++){
       const u=x+(samples[i][0]-mid[0])*scale,v=y+(samples[i][1]-mid[1])*scale;
       const r=i===0?21:i===1?15:11;
       if(boxes.some(([l,t,a,b])=>u+r>l&&u-r<a&&v+r>t&&v-r<b))cost+=i<2?500:44;
     }
     if(cost<score){score=cost;best={scale,x,y}}
   }
   if(score<6)break;
 }
 return best;
}
function overviewPins(sites,pos,boxes,w,h,top){
 const pins=[],size=h-top<230?10:12;
 for(const [i,s] of sites.entries()){
   const [mx,my]=pos([s.lon,s.lat]);
   if(mx<0||mx>w||my<top||my>h-27)continue;
   let pin;
   // Only displace a number for a collision, using the shortest clear offset.
   for(const r of [0,13,21,28,36,45,58,72]){
     for(let step=0;step<(r?16:1);step++){
       const angle=step*Math.PI/8,x=mx+r*Math.cos(angle),y=my+r*Math.sin(angle);
       if(x<14||x>w-14||y<top+14||y>h-49)continue;
       if(boxes.some(([l,t,a,b])=>x+13>l&&x-13<a&&y+13>t&&y-13<b))continue;
       if(pins.some(p=>Math.hypot(x-p.x,y-p.y)<2*size+2))continue;
       pin={x,y,mx,my,i,s,r,size};break;
     }
     if(pin)break;
   }
   if(pin)pins.push(pin);
 }
 return pins;
}
function draw(stamp){
 mapFrame=0;
 if(document.hidden||$('chargerMap')?.open||$('preferences')?.open)return;
 const passive=isTrip&&!modal&&!gesture&&following()&&camera?.tracking&&!camera.flying;
 if(passive&&stamp!=null&&stamp<nextFollowFrame-1){refreshMap();return}
 nextFollowFrame=passive&&stamp!=null?(stamp-nextFollowFrame>1000/60?stamp:nextFollowFrame)+1000/60:0;
 const W=canvas.clientWidth,H=canvas.clientHeight,dpr=Math.min(2,devicePixelRatio);
 if(!W || !H)return;
 if(canvas.width!==Math.round(W*dpr)||canvas.height!==Math.round(H*dpr)){
   canvas.width=Math.round(W*dpr);canvas.height=Math.round(H*dpr);
 }
 ctx.setTransform(dpr,0,0,dpr,0,0);
 const c=ctx;
 const paper=night?'#07192d':'#eef2eb';
 const line=state.line||[],end=[state.lon,state.lat],now=performance.now();
 const planning=['plan','itinerary','preview'].includes(modal);
 const tracking=focused&&state.valid&&!!state.here&&!planning;
 const flying=overviewFlight(camera,tracking,state,now,reduceMotion.matches||!!modal||!!gesture);
 viewButton.hidden=!tracking||!!pan||zoom!==1;
 const held=!planning&&state.valid&&(manualView||gesture?.view);
 const animate=tracking&&!held&&following()&&!reduceMotion.matches;
 let pose=null;
 if(tracking&&isTrip&&!reduceMotion.matches)pose=motion.read(state,now,Date.now());
 else motion.reset();
 if(animate&&!isTrip&&state.demoStep){
   const {start,from}=state.demoStep;
   const t=Math.min(1,(now-start)/450);
   if(t<1){
     const progress=from+(state.progress-from)*t;
     pose={progress,here:routePoint(line,progress),animate:true};
   }
 }
 const here=pose?.here||state.here||end,progress=pose?.progress??state.progress;
 const first=routeIndex(line,progress);
 const browsing=tracking&&!!held;
 const points=state.valid&&!browsing?line.slice(first,tracking&&!flying?routeIndex(line,progress+3)+1:line.length):[];
 const frame=canvas.getBoundingClientRect();
 const top=document.body.classList.contains('onTrip')?Math.max(0,$('directions').getBoundingClientRect().bottom-frame.top):0;
 const floor=top?$('telemetry').getBoundingClientRect().top-frame.top:H;
 const room=Math.max(60,floor-top);
 const overview=isTrip&&state.valid&&!tracking&&!planning;
 const planned=state.valid&&activePlan()?.rows||[];
 const controls=[];
 if(top)for(const id of ['traffic','focus','viewMode','telemetry','roadSpeed']){
   const box=$(id).getBoundingClientRect();
   if(box.width)controls.push([box.left-frame.left,box.top-frame.top,box.right-frame.left,box.bottom-frame.top]);
 }
 const route=[here,...points].map(merc);
 let center=route[0],scale,fit;
 const prev=camera;
 const smooth=animate&&!flying&&!prev?.flying&&prev?.tracking&&previousHeadingTrip===state.tripId&&prev.version===state.routeVersion;
 let tween=animate&&pose?.animate||false,markerHeading=null;
 const fraction=smooth?1-Math.exp(-Math.min(65,Math.max(1,now-prev.time))/125):1;
 if(!state.valid){
    // Avoid jumping to a new zoom level and evicting the visible streets on reroute.
    scale=prev?.trip===state.tripId?Math.max(4400000,prev.scale):6500000;
 }else if(held){
    center=pan||held.center;scale=held.scale;
 }else if(tracking){
    // Blend between street and motorway zoom instead of switching repeatedly near 80 km/h.
    const cruise=Math.max(0,Math.min(1,((state.speed||0)-55)/45));
    scale=6500000-2850000*cruise;
    // Keep the manoeuvre in the space between the banner and the car.
    const remaining=state.metres-(progress-state.progress)*METRES_PER_MILE;
    if(state.metres>0&&remaining<650){
      const metresPerWorld=40075017*Math.cos(here[1]*Math.PI/180);
      const approach=Math.max(4000000,Math.min(14500000,metresPerWorld*(room*.68-25)/Math.max(1,remaining)));
      scale+=(approach-scale)*Math.min(1,(650-remaining)/150);
    }
    const speed=(state.speed||0)/3.6;
    const heading=pose?.heading??(line.length?roadHeading(line,progress,speed):null);
    if(heading!=null){
      const seconds=smooth&&now-prev.time<1200?(now-prev.time)/1000:null;
      const target=pose?.ahead??roadHeading(line,progress,speed,true)??heading;
      bearing=mapHeading.update(target,seconds,true);
      markerHeading=carHeading.update(heading,seconds,false);
      tween||=mapHeading.moving||carHeading.moving;
    }else if(previousHeadingTrip!==state.tripId)bearing=0;
 }else{
    const X=route.map(p=>p[0]),Y=route.map(p=>p[1]);
    const minX=Math.min(...X),maxX=Math.max(...X),minY=Math.min(...Y),maxY=Math.max(...Y);
    center=[(minX+maxX)/2,(minY+maxY)/2];
    if(overview&&route.length>1)fit=overviewFit(route,planned,controls,W,H,top,center,Math.max(.0001,maxX-minX),Math.max(.0001,maxY-minY));
    const height=top?Math.max(44,room-75):Math.max(H-(H<200?133:160),38);
    scale=Math.min((W-111)/Math.max(.0001,maxX-minX),height/Math.max(.0001,maxY-minY),isTrip?1450000:285000);
 }
 let pitch=tracking&&preferDepth?drivePitch(state.speed,state.metres):0;
 if(smooth&&Math.abs(prev.pitch-pitch)>.001){
   pitch=prev.pitch+(pitch-prev.pitch)*fraction;tween=true;
 }
 if(pan)center=pan;
 scale*=held?zoom:zoom*(1+1.18*Math.sin(pitch));
 if(smooth&&Math.abs(scale-prev.scale)>5000){
    scale=prev.scale+(scale-prev.scale)*fraction;tween=true;
 }
 previousHeadingTrip=state.tripId;
 const cx=W/2;
 let cy=tracking?Math.min(floor-31,top+room*.68):top?top+room/2+8:H/2-(H<200?20:29);
 if(fit){
   scale=fit.scale*zoom;cy=fit.y;
   if(!pan)center=[center[0]+(cx-fit.x)/fit.scale,center[1]];
 }
 let angle=tracking?-bearing:0;
 if(held){cy=held.cy;angle=held.angle;pitch=held.pitch}
 if(flying){
   const {from,t}=flying;
   const target=scale;
   scale=from.scale*Math.pow(target/from.scale,t);
   // Interpolate the on-screen displacement to keep the vehicle in the viewport.
   center=center.map((v,i)=>route[0][i]+((from.center[i]-from.here[i])*from.scale*(1-t)+(v-route[0][i])*target*t)/scale);
   cy=from.cy+(cy-from.cy)*t;
   pitch=from.pitch+(pitch-from.pitch)*t;
   angle=from.angle+angleDelta(angle,from.angle)*t;
   tween=true;
 }
 const lens=mapLens(W,H,cx,cy,top,pitch);
 camera={center,scale,time:now,tracking,trip:state.tripId,version:state.routeVersion,progress,
   lens,pitch,cy,angle,here:route[0],valid:state.valid,flying:!!flying};
 if(tween&&!modal&&!document.querySelector('dialog[open]'))refreshMap();
 const depth=pitch>.001;
 ground.hidden=!depth;
 const cached=tracking&&!flying;
 const g=depth||cached?groundCtx:c;
 if(depth)c.clearRect(0,0,W,H);
 else{c.fillStyle=paper;c.fillRect(0,0,W,H)}
 const detail=!isTrip&&scale>2000000&&demoTiles['14/'+Math.floor(center[0]*16384)+'/'+Math.floor(center[1]*16384)];
 let z=isTrip?Math.min(14,Math.max(3,Math.round(Math.log2(scale/256)))):detail?14:9;
 if(isTrip&&flying){
   // Reuse a cached overview tile during the zoom without requesting each scale.
   for(let level=z;level>=3;level--){
     const key=level+'/'+Math.floor(center[0]*2**level)+'/'+Math.floor(center[1]*2**level);
     if(offline[key]||tiles.get(key)){z=level;break}
   }
 }
 const n=2**z,ts=scale/n,ox=cx-scale*center[0],oy=cy-scale*center[1];
 const co=Math.cos(angle),si=Math.sin(angle);
 const rotate=(x,y)=>[cx+co*(x-cx)-si*(y-cy),cy+si*(x-cx)+co*(y-cy)];
 const project=(x,y)=>lens.project(...rotate(x,y));
 const pixel=([x,y])=>project(ox+x*scale,oy+y*scale),pos=p=>pixel(merc(p));
 function baseTransform(){g.save();g.translate(cx,cy);g.rotate(angle);g.translate(-cx,-cy)}
 const blocks=[],flowCoords=[];
 // Fetch the visible ground trapezoid, unrotated into the tile grid.
 const corners=[[0,depth?top*.54:0],[W,depth?top*.54:0],[0,H],[W,H]].map(([x,y])=>{
   const [u,v]=lens.inverse(x,y);
   return [(cx+co*(u-cx)+si*(v-cy)-ox)/ts,(cy-si*(u-cx)+co*(v-cy)-oy)/ts];
 });
 const xs=corners.map(p=>p[0]),ys=corners.map(p=>p[1]);
 for(let x=Math.floor(Math.min(...xs));x<=Math.max(...xs);x++)for(let y=Math.floor(Math.min(...ys));y<=Math.max(...ys);y++){
   const key=z+'/'+x+'/'+y;
   flowCoords.push([key,x*ts+ox,y*ts+oy]);
   // A brief overview transition must not fetch every intervening zoom level.
   const data=flying&&isTrip?offline[key]||tiles.get(key):getTile(key);
   if(data)blocks.push([data,x*ts+ox,y*ts+oy]);
 }
 const flow=showFlow&&state.trafficEnabled&&state.valid&&!flying;
 const view={W,H,cx,cy,scale,center,angle,z,depth,dpr,flow,night,trip:state.tripId,version:state.routeVersion,time:now};
 if(!cached||!coveredByGround(view,blocks,corners,n,flowCoords)){
   const buffer=depth||cached?prepareGround(W,H,cx,cy,dpr,paper,depth):null;
   baseTransform();paintBase(g,blocks,ts,tracking,scale);g.restore();
   if(flow){baseTransform();g.globalAlpha=.7;drawFlow(g,flowCoords,ts);g.restore()}
   paintedGround=buffer?{...view,...buffer,tiles:new Set(blocks.map(b=>b[0])),flowKeys:flow?new Set(flowCoords.map(b=>b[0])):null,flowRevision}:null;
 }
 if(depth||cached)presentGround(c,view,lens);
 if(depth){
   const metre=scale/(40075017*Math.cos(here[1]*Math.PI/180));
   camera.buildings=drawBuildings(c,blocks,ts,rotate,lens,W,H,top,metre,night,angle,cy);
 }
 const [ex,ey]=pos(end),[hx,hy]=pos(here);
 const fullRoute=overview&&!flying;
 const marks=fullRoute&&planned.length?[]:visibleStops().slice(0,4).map(s=>pos([s.lon,s.lat]));
 const rects=[...controls,[hx-21,hy-21,hx+21,hy+21],fullRoute?[ex-15,ey-15,ex+15,ey+15]:[ex-22,ey-34,ex+22,ey+8],
   ...marks.map(([x,y])=>[x-16,y-16,x+16,y+16])];
 const pins=fullRoute?overviewPins(planned,pos,rects,W,H,top):[];
 for(const {x,y} of pins)rects.push([x-13,y-13,x+13,y+13]);
 camera.overviewPins=pins;
 c.textBaseline='middle';c.textAlign='center';
 function label(txt,x,y,big){
   if(x<0||x>W||y<top+13||y>H-36)return;
   c.font=(big?'bold 14px':'500 11.5px')+' Arial,sans-serif';
   let r=c.measureText(txt).width/2;
   if(x-r<5||x+r>W-5||y<top+13||y>H-36||rects.some(([l,t,a,b])=>x+r>l-6&&x-r<a+6&&y>t-13&&y<b+13))return;
   rects.push([x-r,y-12,x+r,y+12]);
   c.strokeStyle=night?'#0f2032':'#f7faf6';c.lineWidth=3.5;c.strokeText(txt,x,y);
   c.fillStyle=night?'#b4c9df':big?'#344255':'#667685';c.fillText(txt,x,y);
 }
 if(!isTrip)label('Oxford',ex,ey-51,true);
 if(isTrip&&!blocks.length&&!flying){
   c.font='600 13px Arial';c.fillStyle=night?'#b8cee3':'#43556b';
   const msg=!state.here?'Waiting for phone location':state.valid?'Route only · map unavailable':'Waiting for map details';
   if(fullRoute)label('Route only',W/2,top+18,false);
   else c.fillText(msg,W/2,top+Math.max(22,room*.26));
 }
 for(let k=8;k>=7;k--)for(let [data,x,y] of blocks)for(let [txt,type,a,b] of data[k]){
   if(type==='village'||(!isTrip&&txt==='Oxford'))continue;
   label(txt,...project(x+a*ts/4096,y+b*ts/4096),k===8);
 }
 if(tracking||(!state.valid&&state.here)){
   const seen=new Set();
   for(let [data,x,y] of blocks)for(const path of data[9]||[]){
     const [txt,type]=path;
     if(!txt||seen.has(txt)||txt.length>28||path.length<6)continue;
     const u=path.at(-2)-path[2],v=path.at(-1)-path[3];
     if(Math.hypot(u,v)*ts/4096<Math.min(118,txt.length*7.5))continue;
     const [sx,sy]=project(x+(path[2]+u/2)*ts/4096,y+(path[3]+v/2)*ts/4096);
     const old=rects.length;
     if(Math.abs(sx-cx)<50&&sy<hy)continue;
     label(txt,sx,sy,['motorway','trunk','primary'].includes(type));
     if(rects.length>old)seen.add(txt);
   }
 }
 c.lineCap='round';c.lineJoin='round';
 const runs=browsing?visibleRoute(line,first,route[0],(Math.min(...xs)-.1)/n,(Math.min(...ys)-.1)/n,
    (Math.max(...xs)+.1)/n,(Math.max(...ys)+.1)/n):[route];
 if(state.valid&&depth&&!flying){
    for(const run of runs)if(run.length>1)ribbon(c,run.map(pixel),lens,cy,night,W,H);
 }else if(state.valid){
    c.beginPath();
    for(const run of runs)if(run.length>1){
      c.moveTo(...pixel(run[0]));
      for(let i=1;i<run.length;i++)c.lineTo(...pixel(run[i]));
    }
    for(let [width,color] of tracking?[[14,'#06329720'],[11,'#ffffff'],[9,night?'#3364db':'#143ebe'],[6,night?'#82c6ff':'#357eff']]:[[7,'#19309826'],[6,night?'#072450':'white'],[4,night?'#61a3ff':'#235cff']]){
      c.strokeStyle=color;c.lineWidth=width;c.stroke();
    }
 }
 if(state.valid && line.length){
   const at=mile=>pos(routePoint(line,mile));
   if(tracking&&state.metres>40&&state.metres<650){
     const [tx,ty]=at(state.progress+state.metres/1609.344);
     if(Math.hypot(tx-hx,ty-hy)>43){
       const ahead=state.progress+state.metres/1609.344;
       const [ax,ay]=at(ahead+18/1609.344);
       if(Math.hypot(ax-tx,ay-ty)>3){
         c.save();c.translate(tx,ty);c.rotate(Math.atan2(ay-ty,ax-tx)+Math.PI/2);
         const head=new Path2D('M-8 4L0 -4L8 4');
         c.lineWidth=8;c.strokeStyle='#154dc4';c.stroke(head);
         c.lineWidth=4;c.strokeStyle='#fff';c.stroke(head);c.restore();
       }
     }
   }
   if(!tracking)overviewIncidents(c,line,progress,pos);
   else for(const t of state.traffic?.items||[]){
     const color=t.delay>=600?'#e53d36':'#fa9023',a=Math.max(t.start,progress);
     if(t.end<a||tracking&&!pan&&a>progress+3)continue;
     if(!t.matched){circle(...at(a),6,color);continue}
     c.beginPath();c.moveTo(...at(a));
     for(let i=routeIndex(line,a);i<line.length&&line[i][2]<t.end;i++)c.lineTo(...pos(line[i]));
     c.lineTo(...at(t.end));c.lineWidth=tracking?4.5:3;c.strokeStyle=color;c.stroke();
   }
 }
 function circle(x,y,r,color){
   c.fillStyle=color;c.beginPath();c.arc(x,y,r,0,Math.PI*2);c.fill();
 }
 function shadow(){c.shadowBlur=6*dpr;c.shadowOffsetY=2*dpr;c.shadowColor='#12294442'}
 function clean(){c.shadowColor='transparent'}
 const inView=(x,y)=>x>=-40&&x<=W+40&&y>=-40&&y<=H+50;
 if(fullRoute&&inView(ex,ey)){
   shadow();circle(ex,ey,14,'white');clean();circle(ex,ey,12,'#102342');
   c.save();c.translate(ex,ey);c.fillStyle='white';c.fill(new Path2D('M-5 7V-7H7L4 -3L7 1H-3V7Z'));c.restore();
 }else if(state.valid&&inView(ex,ey)){shadow();c.save();c.translate(ex,ey);
 c.beginPath();c.moveTo(0,1);c.bezierCurveTo(-4,-5,-16,-14,-16,-23);c.arc(0,-23,16,Math.PI,2*Math.PI);c.bezierCurveTo(16,-14,4,-5,0,1);
 c.lineWidth=2.3;c.strokeStyle='white';c.stroke();c.fillStyle='#14263f';c.fill();c.restore();clean();circle(ex,ey-23,6,'white')}
 let placed=[];
 if(fullRoute){
   for(const {x,y,mx,my,r} of pins){
     if(r<=12)continue;
     c.beginPath();c.moveTo(mx,my);c.lineTo(x,y);
     c.strokeStyle=night?'#ccdbf6':'#31486b';c.lineWidth=1.5;c.stroke();
     circle(mx,my,3,'#235cff');
   }
   for(const {x,y,s,i,size} of pins){
     shadow();circle(x,y,size,'white');clean();
     circle(x,y,size-1.5,s.safe===false?'#a24b0b':'#2254ce');
     c.fillStyle='white';c.font=size===10?'bold 11px Arial':'bold 13px Arial';c.fillText(i+1,x,y+.5);
   }
 }else planned.forEach((s,i)=>{
   const [x,y]=pos([s.lon,s.lat]);if(!inView(x,y))return;placed.push([x,y]);
   shadow();circle(x,y,15,'white');clean();circle(x,y,13,s.safe?'#007d60':'#ad4b11');
   c.fillStyle='white';c.font='bold 16px Arial';c.fillText(i+1,x,y+1);
 });
 marks.forEach(([x,y],i)=>{
   if(!inView(x,y)||Math.hypot(x-ex,y-ey)<25 || Math.hypot(x-hx,y-hy)<34 || placed.some(([a,b])=>Math.hypot(x-a,y-b)<30))return;
   const site=visibleStops()[i],letters=networkTag(site);
   placed.push([x,y]);shadow();circle(x,y,16,'white');clean();
   circle(x,y,14.5,reachable(site)?'#008966':'#a36213');
   if(letters){
     circle(x,y,12.5,'#091c32');c.save();c.fillStyle='#d9f4ff';
     c.font='bold 11px sans-serif';c.textAlign='center';c.textBaseline='middle';
     c.fillText(letters,x,y+.5,21);c.restore();
   }else{
     c.save();c.translate(x,y);c.fillStyle='white';
     c.fill(new Path2D('M1 -8 L-6 1 H-1 L-2 8 L6 -2 H1 L3 -8Z'));c.restore();
   }
   if(site.count>=LARGE_SITE){
     circle(x+12,y-12,10,'white');circle(x+12,y-12,9,'#245bff');
     c.font='bold 10px Arial';c.fillStyle='white';c.fillText(site.count,x+12,y-11.5);
   }
 });
 if(depth)mist(c,W,top,night,pitch);
 if(state.here&&!state.valid&&state.positionFresh){
   circle(hx,hy,25,'#2479ff26');shadow();circle(hx,hy,12,'white');clean();circle(hx,hy,9,'#2276ea');
 }
 if(state.here&&state.valid){
   if(tracking){
     if(depth){
       c.beginPath();c.ellipse(hx,hy+5,36,36*Math.cos(pitch*.83),0,0,2*Math.PI);
       c.fillStyle='#2676ff28';c.fill();
     }else circle(hx,hy,36,'#2676ff21');
     c.save();c.translate(hx,hy);
     const relative=angle+(markerHeading??pose?.heading??(line.length?roadHeading(line,progress,(state.speed||0)/3.6):null)??-angle);
     c.rotate(Math.atan2(Math.sin(relative),Math.cos(relative)*Math.cos(pitch)));
     c.lineJoin='round';
     const needle=new Path2D('M0 -24 L18 18 L0 11 L-18 18 Z');
     if(depth){
       c.save();c.translate(0,5*Math.sin(pitch));c.fillStyle='#052179';c.fill(needle);c.restore();
       c.translate(0,-2);c.scale(1.09,.96);
     }
     shadow();c.lineWidth=7;c.strokeStyle='white';c.stroke(needle);clean();
     c.fillStyle='#0c43c6';c.fill(needle);
     c.fillStyle='#448cff';c.fill(new Path2D('M0 -24 L0 11 L-18 18 Z'));c.restore();return;
   }
   circle(hx,hy,30,'#225bff24');shadow();circle(hx,hy,19,'white');clean();circle(hx,hy,16.5,'#245bff');
   c.save();c.translate(hx,hy);
   const ahead=points.find(p=>p[2]>state.progress+(focused?.07:2))||points.at(-1);
   if(ahead){let [u,v]=pos(ahead);c.rotate(Math.atan2(v-hy,u-hx)+Math.PI/2)}
   c.fillStyle='white';c.fill(new Path2D('M0 -11 L8 9 L0 5 L-8 9 Z'));c.restore();
 }
}
window.addEventListener('resize',refreshMap);
document.addEventListener('close',refreshMap,true);
if(window.ResizeObserver)new ResizeObserver(refreshMap).observe(canvas);

function paintBase(g,blocks,ts,tracking,scale=0){
 // Use the visible scale, not a change of tile level, to blend road widths
 // while zooming between the regional overview and a street-level turn.
 const street=tracking?Math.max(0,Math.min(1,(scale-380000)/4000000)):0;
 const overview=[0,0,0,1.6,.9,1.4,2.6],close=[0,0,0,2,5,7,10.5];
 const outline=[0,0,0,0,1.2,1.8,2];
 const styles=night?['#0c2037','#0f373b','#0d4570','#19527c','#23415d','#315678','#47739a']:['#e8edee','#c6e8ce','#a2d8f8','#96d1ee','#fff','#fff','#fffbef'];
 for(let k=0;k<=6;k++){
   for(let [data,x,y] of blocks){
     const buildings=k===4&&data[10]?.length&&tracking&&ts>450;
     if(!data[k].length&&!buildings)continue;
     g.save();g.beginPath();g.rect(Math.floor(x),Math.floor(y),Math.ceil(ts)+1,Math.ceil(ts)+1);g.clip();
     g.translate(x,y);g.scale(ts/4096,ts/4096);
     if(buildings){
       g.fillStyle=night?'#19334e':'#d8e0e4';g.fill(layerPath(data,10));
     }
     const path=layerPath(data,k);
     if(k<3){g.fillStyle=styles[k];g.fill(path)}
     else{
       g.lineJoin='round';g.lineCap='round';
       const px=4096/ts;
       const width=overview[k]+(close[k]-overview[k])*street;
       if(k===6||street>0&&k>3){
         const border=k===6?1.1+.9*street:outline[k]*street;
         g.strokeStyle=night?'#061427':'#cbd5d9';g.lineWidth=px*(width+border);g.stroke(path);
       }
       g.strokeStyle=styles[k];g.lineWidth=px*width;g.stroke(path);
     }
     g.restore();
   }
 }
}
