package dev.wayline;

import android.content.Context;
import android.content.SharedPreferences;
import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;

import java.nio.charset.StandardCharsets;
import java.security.KeyStore;
import java.util.Base64;
import javax.crypto.Cipher;
import javax.crypto.KeyGenerator;
import javax.crypto.SecretKey;
import javax.crypto.spec.GCMParameterSpec;

// Only an authenticated ciphertext is persisted. The wrapping key stays in
// Android Keystore and the plaintext is never returned through the JS bridge.
final class TrafficKey {
    private static final String ALIAS="dev.wayline.traffic.v1", STORE="AndroidKeyStore";
    private static SharedPreferences prefs(Context context){
        return context.getSharedPreferences("traffic-secret",Context.MODE_PRIVATE);
    }
    static boolean saved(Context context){return prefs(context).contains("sealed");}
    private static KeyStore store() throws Exception {
        KeyStore store=KeyStore.getInstance(STORE);
        store.load(null);
        return store;
    }
    static String seal(SecretKey key,String value)throws Exception{
        Cipher cipher=Cipher.getInstance("AES/GCM/NoPadding");
        cipher.init(Cipher.ENCRYPT_MODE,key);
        return Base64.getEncoder().encodeToString(cipher.getIV())+"."+
            Base64.getEncoder().encodeToString(cipher.doFinal(value.getBytes(StandardCharsets.UTF_8)));
    }
    static String open(SecretKey key,String sealed)throws Exception{
        int split=sealed.indexOf('.');
        Cipher cipher=Cipher.getInstance("AES/GCM/NoPadding");
        cipher.init(Cipher.DECRYPT_MODE,key,new GCMParameterSpec(128,Base64.getDecoder().decode(sealed.substring(0,split))));
        return new String(cipher.doFinal(Base64.getDecoder().decode(sealed.substring(split+1))),StandardCharsets.UTF_8);
    }
    static synchronized String read(Context context)throws Exception{
        String sealed=prefs(context).getString("sealed",null);
        if(sealed==null)throw new IllegalStateException();
        return open((SecretKey)store().getKey(ALIAS,null),sealed);
    }
    static synchronized void write(Context context,String token)throws Exception{
        String value=token.trim();
        if(value.isEmpty() || value.length()>512)throw new IllegalArgumentException();
        SecretKey key=(SecretKey)store().getKey(ALIAS,null);
        if(key==null){
            KeyGenerator gen=KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES,STORE);
            gen.init(new KeyGenParameterSpec.Builder(ALIAS,KeyProperties.PURPOSE_ENCRYPT|KeyProperties.PURPOSE_DECRYPT)
                .setBlockModes(KeyProperties.BLOCK_MODE_GCM).setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
                .setKeySize(256).build());
            key=gen.generateKey();
        }
        String sealed=seal(key,value);
        if(!value.equals(open(key,sealed)) || !prefs(context).edit().putString("sealed",sealed).commit())
            throw new IllegalStateException();
    }
    static synchronized void clear(Context context)throws Exception{
        if(!prefs(context).edit().clear().commit())throw new IllegalStateException();
        store().deleteEntry(ALIAS);
    }
}
