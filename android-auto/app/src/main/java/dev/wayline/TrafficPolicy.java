package dev.wayline;

final class TrafficPolicy {
    static final long MINUTE=60000;
    static int minutes(Guide guide,double pos,boolean parked,boolean busy,int used){
        if(used>=TrafficMeter.LIMIT)return 0;
        if(parked || guide.onTransport(pos))return 10;
        if(used>=TrafficMeter.SAVE)return 5;
        if(busy)return 1;
        if(guide.steps.isEmpty())return 2;
        int next=guide.next(pos);
        Guide.Turn turn=guide.steps.get(next);
        boolean junction=turn.at-pos<=3 && (!turn.exit.isEmpty() || turn.type.equals("fork")
            || turn.type.equals("merge") || turn.type.endsWith("ramp") || turn.type.equals("turn")
            || turn.type.equals("roundabout") || turn.type.equals("rotary"));
        return !junction && guide.steps.get(Math.max(0,next-1)).motorway?5:2;
    }
}
