package dev.wayline;

public final class WaylineApp extends android.app.Application {
    @Override public void onCreate(){
        super.onCreate();
        MapRegion.installed=AutoPack.region(this);
    }
}
