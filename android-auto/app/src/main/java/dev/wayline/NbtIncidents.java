package dev.wayline;

import java.util.Arrays;

/** Session-only routes computed by this phone. A refresh can address a
 * recently calculated route by ID. It cannot supply coordinates or a URL. */
final class NbtIncidents {
    private int firstId,secondId;
    private Road first,second;
    private long firstReady,secondReady;
    private boolean closed;

    synchronized void remember(int id,Road road){
        if(closed||id==0||road==null)return;
        if(firstId!=id){
            long ready=secondId==id?secondReady:0;
            secondId=firstId;second=first;secondReady=firstReady;firstReady=ready;
        }
        firstId=id;first=road;
    }
    synchronized void close(){closed=true;first=second=null;}
    static final class Query {
        final int id;
        final Road road;
        final double progress;
        final Road.Point here;
        Query(int id,Road road,double miles){
            this.id=id;this.road=road;this.progress=miles;
            int i=Arrays.binarySearch(road.at,miles);
            if(i<0)i= -i-1;
            i=Math.max(1,Math.min(road.line.length-1,i));
            double span=road.at[i]-road.at[i-1];
            double fraction=span>0?Math.min(1,Math.max(0,(miles-road.at[i-1])/span)):0;
            Road.Point a=road.line[i-1],b=road.line[i];
            here=new Road.Point(a.lon+(b.lon-a.lon)*fraction,a.lat+(b.lat-a.lat)*fraction);
        }
    }
    synchronized Query take(NbtRequest request,long elapsed){
        if(closed||request==null||request.kind!='I')return null;
        int id=(int)Long.parseLong(request.value.substring(0,8),16);
        Road road=id==firstId?first:id==secondId?second:null;
        double miles=Integer.parseInt(request.value.substring(9))/Road.METRES;
        if(road==null||road.line.length<2||miles>=road.miles||
           elapsed<(id==firstId?firstReady:secondReady))return null;
        // A replacement route needs an immediate first check, without
        // resetting the earlier route's quota if a stale request arrives.
        if(id==firstId)firstReady=elapsed+180000;
        else secondReady=elapsed+180000;
        return new Query(id,road,miles);
    }
}
