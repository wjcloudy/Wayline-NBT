package dev.wayline;

import android.app.Dialog;
import android.graphics.Color;
import android.view.Gravity;
import android.view.ViewGroup;
import android.view.Window;
import android.view.WindowManager;
import android.widget.LinearLayout;
import android.widget.TextView;

import com.google.zxing.BarcodeFormat;
import com.journeyapps.barcodescanner.BarcodeView;
import com.journeyapps.barcodescanner.CameraPreview;
import com.journeyapps.barcodescanner.DefaultDecoderFactory;
import java.util.Collections;

/** Scan only in this app. Raw payloads never leave this view in intents,
 * logs, screenshots, process state or saved preferences. */
final class CarScanner extends Dialog {
    interface Receiver {void receive(CarCode code);}
    private final BarcodeView camera;
    private final TextView prompt;
    private boolean finished;
    CarScanner(PhonePage page,Receiver receiver){
        super(page,android.R.style.Theme_Material_NoActionBar);
        requestWindowFeature(Window.FEATURE_NO_TITLE);
        Window w=getWindow();
        if(w!=null){
            w.addFlags(WindowManager.LayoutParams.FLAG_SECURE|WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            w.setNavigationBarColor(Color.BLACK);
        }
        LinearLayout body=page.column();
        body.setBackgroundColor(PhonePage.BASE);
        int d=page.dp(20);
        body.setPadding(d,d,d,d);
        page.label(body,"Scan the car’s Wi-Fi code",23,PhonePage.WHITE);
        prompt=page.label(body,"On iDrive, open NBT Manager → Settings → Pair a phone. Centre the QR code here.",16,PhonePage.DIM);
        camera=new BarcodeView(page);
        camera.setSaveEnabled(false);
        camera.setContentDescription("Wi-Fi QR camera");
        camera.setDecoderFactory(new DefaultDecoderFactory(Collections.singleton(BarcodeFormat.QR_CODE)));
        camera.setMarginFraction(.05);
        LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,0,1f);
        p.gravity=Gravity.CENTER;p.setMargins(0,d,0,0);
        body.addView(camera,p);
        camera.addStateListener(new CameraPreview.StateListener(){
            public void previewSized(){}
            public void previewStarted(){}
            public void previewStopped(){}
            public void cameraClosed(){}
            public void cameraError(Exception error){error();}
        });
        camera.decodeContinuous(result->{
            if(finished||!isShowing())return;
            CarCode code=CarCode.parse(result.getText());
            if(code==null){
                PhonePage.text(prompt,"Use the Wi-Fi QR code shown under Pair a phone on iDrive.");
                return;
            }
            finished=true;
            dismiss();
            receiver.receive(code);
        });
        page.action(body,"Cancel",false,this::dismiss);
        setContentView(body);
    }
    private void error(){PhonePage.text(prompt,"Camera unavailable. Close this view and use Wi-Fi settings.");}
    @Override protected void onStart(){
        super.onStart();
        try{camera.resume();}catch(RuntimeException unavailable){error();}
    }
    @Override protected void onStop(){
        finished=true;
        camera.stopDecoding();
        camera.pause();
        super.onStop();
    }
}
