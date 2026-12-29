package dev.wayline;

import android.media.AudioAttributes;
import android.media.AudioFocusRequest;
import android.media.AudioManager;
import android.os.Handler;
import android.speech.tts.TextToSpeech;
import android.speech.tts.UtteranceProgressListener;

// One temporary focus request per burst of directions. All state is owned
// by the service handler, including callbacks arriving from the TTS engine.
final class GuidanceSpeech extends UtteranceProgressListener {
    private final TextToSpeech engine;
    private final Handler ui;
    private final AudioManager audio;
    private final AudioAttributes attributes=new AudioAttributes.Builder()
        .setUsage(AudioAttributes.USAGE_ASSISTANCE_NAVIGATION_GUIDANCE)
        .setContentType(AudioAttributes.CONTENT_TYPE_SPEECH).build();
    private AudioFocusRequest focus;
    private long sequence,focusGeneration;
    private String active;
    private final Runnable timeout=this::stop;

    GuidanceSpeech(TextToSpeech engine,Handler ui,AudioManager audio){
        this.engine=engine;this.ui=ui;this.audio=audio;
    }
    void configure(){
        engine.setAudioAttributes(attributes);
        engine.setSpeechRate(.85f);
        engine.setOnUtteranceProgressListener(this);
    }
    boolean busy(){return active!=null;}
    boolean speak(String message,boolean turn){
        if(!turn && busy())return false;
        if(focus==null){
            long owner=++focusGeneration;
            AudioFocusRequest request=new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN_TRANSIENT_MAY_DUCK)
                .setAudioAttributes(attributes)
                .setOnAudioFocusChangeListener(change->{if(owner==focusGeneration && change<0)stop();},ui).build();
            if(audio.requestAudioFocus(request)!=AudioManager.AUDIOFOCUS_REQUEST_GRANTED)return false;
            focus=request;
        }
        // A new turn can interrupt a traffic report. The late onStop for the
        // old report must not restore the music over the new instruction.
        active="wayline-"+(++sequence);
        if(engine.speak(message,TextToSpeech.QUEUE_FLUSH,null,active)!=TextToSpeech.SUCCESS){
            stop();return false;
        }
        ui.removeCallbacks(timeout);
        ui.postDelayed(timeout,30000);
        return true;
    }
    private void release(){
        ui.removeCallbacks(timeout);
        active=null;
        if(focus!=null){
            focusGeneration++;
            audio.abandonAudioFocusRequest(focus);
            focus=null;
        }
    }
    void stop(){
        if(busy())engine.stop();
        release();
    }
    private void finished(String id){
        ui.post(()->{if(active!=null && active.equals(id))release();});
    }
    @Override public void onStart(String id){}
    @Override public void onDone(String id){finished(id);}
    @Override public void onStop(String id,boolean interrupted){finished(id);}
    @Override public void onError(String id){finished(id);}
    @Override public void onError(String id,int code){finished(id);}
}
