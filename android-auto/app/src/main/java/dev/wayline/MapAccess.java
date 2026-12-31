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

/** Optional, read-only repository access. Android backup is disabled. The car
 * signing key, trip data, downloads and URLs never contain this credential. */
final class MapAccess {
    private static final String ALIAS="wayline.map.download.v1";
    private static SharedPreferences preferences(Context c){
        return c.getSharedPreferences("map-access",Context.MODE_PRIVATE);
    }
    static boolean configured(Context c){return preferences(c).contains("encrypted");}
    private static KeyStore store()throws Exception{
        KeyStore s=KeyStore.getInstance("AndroidKeyStore");s.load(null);return s;
    }
    static void clear(Context c)throws Exception{
        if(!preferences(c).edit().clear().commit())throw new java.io.IOException();
        store().deleteEntry(ALIAS);
    }
    static void save(Context c,String value)throws Exception{
        if(!value.matches("github_pat_[a-zA-Z0-9_]{20,255}"))
            throw new IllegalArgumentException("Expected a fine-grained token");
        KeyStore s=store();
        if(!s.containsAlias(ALIAS)){
            KeyGenerator generator=KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES,"AndroidKeyStore");
            generator.init(new KeyGenParameterSpec.Builder(ALIAS,
                KeyProperties.PURPOSE_ENCRYPT|KeyProperties.PURPOSE_DECRYPT)
                .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
                .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE).build());
            generator.generateKey();
        }
        Cipher cipher=Cipher.getInstance("AES/GCM/NoPadding");
        cipher.init(Cipher.ENCRYPT_MODE,(SecretKey)s.getKey(ALIAS,null));
        byte[] data=cipher.doFinal(value.getBytes(StandardCharsets.US_ASCII));
        if(!preferences(c).edit().putString("iv",Base64.getEncoder().encodeToString(cipher.getIV()))
            .putString("encrypted",Base64.getEncoder().encodeToString(data)).commit())
            throw new java.io.IOException();
    }
    static MapDownload.Fetch source(Context c)throws MapDownload.Access{
        if(!configured(c))return new MapDownload.GitHub("");
        try{
            SharedPreferences p=preferences(c);
            byte[] iv=Base64.getDecoder().decode(p.getString("iv",""));
            Cipher cipher=Cipher.getInstance("AES/GCM/NoPadding");
            cipher.init(Cipher.DECRYPT_MODE,(SecretKey)store().getKey(ALIAS,null),new GCMParameterSpec(128,iv));
            byte[] data=cipher.doFinal(Base64.getDecoder().decode(p.getString("encrypted","")));
            return new MapDownload.GitHub(new String(data,StandardCharsets.US_ASCII));
        }catch(Exception error){throw new MapDownload.Access();}
    }
}
