package dev.wayline;

import java.util.Locale;

final class Energy {
    // BMW SME extended-address ISO-TP. Require both frames and the entire
    // positive DDBC response before accepting any reading.
    static double decode(String text) {
        String first=null;
        for(String line:text.toUpperCase(Locale.ROOT).split("[\\r\\n>]+")){
            String s=line.replaceAll("\\s+","");
            if(s.matches("607F1100962DDBC[0-9A-F]{4}")) first=s.substring(15);
            else if(first!=null && s.matches("607F121[0-9A-F]{8}([0-9A-F]{2}){0,2}")){
                int now=Integer.parseInt(first,16), high=Integer.parseInt(s.substring(7,11),16),
                    low=Integer.parseInt(s.substring(11,15),16);
                if(high>1000 || high-low<500 || now>1000) return Double.NaN;
                // DDBC word 1 is display SOC in tenths of a percent. Words 2 and 3
                // describe HV limits, not the endpoints of the display scale.
                return now/10.0;
            }
        }
        return Double.NaN;
    }

    // SME voltage is a single frame. Signed current crosses two ISO-TP frames.
    static double voltage(String text){
        for(String line:text.toUpperCase(Locale.ROOT).split("[\\r\\n>]+")){
            String s=line.replaceAll("\\s+","");
            if(!s.matches("607F10562DD68[0-9A-F]{4}([0-9A-F]{2})?"))continue;
            double volts=Integer.parseInt(s.substring(13,17),16)/100.;
            if(volts>=200 && volts<=450)return volts;
        }
        return Double.NaN;
    }
    static double current(String text){
        String hi=null;
        for(String line:text.toUpperCase(Locale.ROOT).split("[\\r\\n>]+")){
            String s=line.replaceAll("\\s+","");
            if(s.matches("607F1100762DD69[0-9A-F]{4}"))hi=s.substring(15);
            else if(hi!=null && s.matches("607F121[0-9A-F]{4}([0-9A-F]{2}){0,4}")){
                double amps=(int)Long.parseLong(hi+s.substring(7,11),16)/100.;
                if(Math.abs(amps)<=600)return amps;
            }else if(!s.isEmpty())hi=null;
        }
        return Double.NaN;
    }

    // An absent car reading is different from an empty battery. Never seed an
    // adapter trip from a form value, the demo, or the previous car's reading.
    static double initialCharge(boolean adapter,double entered){
        if(adapter)return Double.NaN;
        if(!Double.isFinite(entered)||entered<0||entered>100)throw new IllegalArgumentException("Enter battery percentage");
        return entered;
    }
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
