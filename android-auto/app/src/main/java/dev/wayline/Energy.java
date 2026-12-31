package dev.wayline;

final class Energy {
    boolean known(){return Double.isFinite(soc) && soc>=0 && soc<=100;}
    static final double I3_MAX_KW=50;
    double maxChargeKw=I3_MAX_KW;
    void setChargeLimit(double kw){
        maxChargeKw=Double.isFinite(kw)&&kw>=1?Math.min(I3_MAX_KW,kw):I3_MAX_KW;
    }
    double nominal,soh=100;
    int preferredTarget=80,checkInTarget;
    void health(double percent){
        soh=Double.isFinite(percent)&&percent>=1&&percent<=100?percent:100;
        capacity=nominal*soh/100;
        refreshReserve();
    }
    double capacity, efficiency, soc, reserve, reserveAmount;
    double destinationPct;
    double destination(){return destinationPct>=1 && destinationPct<=100?destinationPct:reserve;}
    String reserveUnit="pct";
    void setReserve(String unit,double value){
        reserveUnit=unit;reserveAmount=value;
        refreshReserve();
    }
    void refreshReserve(){
        double miles="km".equals(reserveUnit)?reserveAmount/Guide.KM:reserveAmount;
        reserve="pct".equals(reserveUnit)?reserveAmount:Math.ceil(miles*100/full());
    }
    Energy(double capacity,double efficiency,double soc,double reserve){
        this.nominal=this.capacity=capacity; this.efficiency=efficiency;
        this.soc=soc; this.reserve=this.reserveAmount=reserve;
    }
    double full(){return capacity*efficiency;}
    double range(){return full()*soc/100;}
    double arrival(double miles){return soc-100*miles/full();}
    double safeMiles(){return Math.max(0,range()-reserve*full()/100);}
}
