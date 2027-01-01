package volantis;

import android.content.Context;
import android.content.SharedPreferences;
import android.os.Build;
import android.provider.Settings;

import com.limelight.nvstream.http.ComputerDetails;

/** Los nombres que el usuario pone a cada aparato. */
public final class Apodos {
    static final int MAXIMO = 30;

    private Apodos() {}

    private static SharedPreferences datos(Context c) { return c.getSharedPreferences("apodos", Context.MODE_PRIVATE); }

    /** Cómo se presenta este móvil a los demás. */
    public static String propio(Context c) {
        String a = datos(c).getString("propio", "");
        if (!a.isEmpty()) return a;
        String s = Settings.Global.getString(c.getContentResolver(), Settings.Global.DEVICE_NAME);
        return s == null || s.isBlank() ? Build.MODEL : limpiar(s);
    }

    static String del(Context c, ComputerDetails pc) {
        String a = datos(c).getString("pc_" + pc.uuid, "");
        return !a.isEmpty() ? a : pc.name == null || pc.name.isBlank() ? "PC" : pc.name;
    }

    static void ponerPropio(Context c, String a) { datos(c).edit().putString("propio", limpiar(a)).apply(); }

    static void poner(Context c, ComputerDetails pc, String a) { datos(c).edit().putString("pc_" + pc.uuid, limpiar(a)).apply(); }

    static String limpiar(String a) {
        String s = a.replaceAll("\\p{Cntrl}", " ").strip().replaceAll("\\s+", " ");
        if (s.codePointCount(0, s.length()) <= MAXIMO) return s;
        return s.substring(0, s.offsetByCodePoints(0, MAXIMO)).strip();
    }
}
