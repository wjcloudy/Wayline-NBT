package dev.wayline;

import android.content.Context;
import android.content.SharedPreferences;
import java.security.KeyStore;

/** Removal only. Earlier private builds could store a repository token.
 * Public downloads never read, decrypt or send it. */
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
}
