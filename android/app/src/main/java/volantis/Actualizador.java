package volantis;

import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageInstaller;
import android.os.Build;

import com.limelight.BuildConfig;
import com.limelight.LimeLog;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.security.DigestInputStream;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.HashMap;
import java.util.Map;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicBoolean;

import okhttp3.OkHttpClient;
import okhttp3.Request;
import okhttp3.Response;

/**
 * Se actualiza sola. Baja la versión nueva de donde se publica el código, comprueba su huella y la instala
 * al salir de la app, para no cortar una partida.
 */
public final class Actualizador {
    private static final String ORIGEN = "https://raw.githubusercontent.com/kamaleon69/volantis/versiones/";
    private static final long CADA = TimeUnit.HOURS.toMillis(6), MAXIMO = 200L << 20;
    private static final AtomicBoolean ocupado = new AtomicBoolean();

    record Version(String numero, String archivo, String sha256, long tamano, String notas) {}

    enum Resultado { AL_DIA, LISTA, FALLO }

    private Actualizador() {}

    /** Líneas «clave=valor», las mismas que leen el PC y la Vita. Null si falta algo o no cuadra. */
    static Version leer(String texto, String idioma) {
        Map<String, String> v = new HashMap<>();
        for (String l : texto.split("\\r?\\n")) {
            int i = l.indexOf('=');
            if (i > 0) v.put(l.substring(0, i), l.substring(i + 1).trim());
        }
        // La de Android puede salir antes o después que las otras dos.
        String numero = v.getOrDefault("android.version", v.getOrDefault("version", ""));
        String archivo = v.getOrDefault("android.file", ""), sha = v.getOrDefault("android.sha256", ""), tamano = v.getOrDefault("android.size", "");
        if (partes(numero) == null || !archivo.matches("[\\w-][\\w.-]*\\.apk") || !sha.matches("[0-9a-f]{64}") || !tamano.matches("[1-9]\\d{0,9}")) return null;
        long t = Long.parseLong(tamano);
        return t > MAXIMO ? null : new Version(numero, archivo, sha, t, v.getOrDefault("notes." + idioma, ""));
    }

    static boolean esNueva(String candidata, String actual) {
        int[] a = partes(candidata), b = partes(actual);
        if (a == null || b == null) return false;
        for (int i = 0; i < 3; i++) if (a[i] != b[i]) return a[i] > b[i];
        return false;
    }

    private static int[] partes(String v) {
        if (!v.matches("\\d{1,4}\\.\\d{1,4}\\.\\d{1,4}")) return null;
        String[] p = v.split("\\.");
        return new int[]{Integer.parseInt(p[0]), Integer.parseInt(p[1]), Integer.parseInt(p[2])};
    }

    private static SharedPreferences datos(Context c) { return c.getSharedPreferences("actualizar", Context.MODE_PRIVATE); }
    private static File apk(Context c) { return new File(c.getFilesDir(), "volantis-nueva.apk"); }

    static void repasar(Context c) {
        long ahora = System.currentTimeMillis(), antes = datos(c).getLong("mirado", 0);
        if (ahora >= antes && ahora - antes < CADA) return;
        new Thread(() -> buscar(c.getApplicationContext()), "Actualizar").start();
    }

    /** Bloquea: llamar fuera del hilo de la pantalla. */
    static Resultado buscar(Context c) {
        if (!ocupado.compareAndSet(false, true)) return Resultado.FALLO;
        try {
            OkHttpClient http = new OkHttpClient.Builder().connectTimeout(15, TimeUnit.SECONDS).readTimeout(30, TimeUnit.SECONDS).build();
            Version v;
            try (Response r = http.newCall(new Request.Builder().url(ORIGEN + "volantis.txt").build()).execute()) {
                if (!r.isSuccessful()) return Resultado.FALLO;
                v = leer(r.peekBody(65536).string(), c.getResources().getConfiguration().getLocales().get(0).getLanguage());
            }
            datos(c).edit().putLong("mirado", System.currentTimeMillis()).apply();
            if (v == null || !esNueva(v.numero(), BuildConfig.VERSION_NAME)) { apk(c).delete(); return Resultado.AL_DIA; }
            if (v.numero().equals(datos(c).getString("lista", "")) && apk(c).length() == v.tamano()) return Resultado.LISTA;
            File parcial = new File(c.getFilesDir(), "volantis-bajando.apk");
            try (Response r = http.newCall(new Request.Builder().url(ORIGEN + v.archivo()).build()).execute()) {
                if (!r.isSuccessful()) return Resultado.FALLO;
                guardar(r.body().byteStream(), parcial, v.tamano(), v.sha256());
            }
            if (!parcial.renameTo(apk(c))) return Resultado.FALLO;
            datos(c).edit().putString("lista", v.numero()).apply();
            return Resultado.LISTA;
        } catch (IOException | RuntimeException e) {
            LimeLog.warning("No se pudo actualizar: " + e);
            return Resultado.FALLO;
        } finally {
            ocupado.set(false);
        }
    }

    static void guardar(InputStream entrada, File destino, long tamano, String sha256) throws IOException {
        MessageDigest huella;
        try { huella = MessageDigest.getInstance("SHA-256"); } catch (NoSuchAlgorithmException e) { throw new IOException(e); }
        long total = 0;
        try (InputStream in = new DigestInputStream(entrada, huella); OutputStream out = new FileOutputStream(destino)) {
            byte[] b = new byte[65536];
            for (int n; (n = in.read(b)) > 0; ) {
                if ((total += n) > tamano) break;
                out.write(b, 0, n);
            }
        }
        StringBuilder s = new StringBuilder();
        for (byte b : huella.digest()) s.append(String.format("%02x", b));
        if (total != tamano || !s.toString().equals(sha256)) {
            destino.delete();
            throw new IOException("la descarga no coincide con lo publicado");
        }
    }

    static boolean hayLista(Context c) { return apk(c).isFile() && esNueva(datos(c).getString("lista", ""), BuildConfig.VERSION_NAME); }

    /** Desde Android 12 puede hacerse sin preguntar; antes, Android enseña su propia pregunta. */
    static boolean sinPreguntar() { return Build.VERSION.SDK_INT >= Build.VERSION_CODES.S; }

    static void instalar(Context c) {
        if (!hayLista(c) || !ocupado.compareAndSet(false, true)) return;
        try {
            PackageInstaller instalador = c.getPackageManager().getPackageInstaller();
            PackageInstaller.SessionParams p = new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
            p.setAppPackageName(c.getPackageName());
            p.setSize(apk(c).length());
            if (sinPreguntar()) p.setRequireUserAction(PackageInstaller.SessionParams.USER_ACTION_NOT_REQUIRED);
            int id = instalador.createSession(p);
            try (PackageInstaller.Session s = instalador.openSession(id)) {
                try (InputStream in = new FileInputStream(apk(c)); OutputStream out = s.openWrite("volantis", 0, apk(c).length())) {
                    byte[] b = new byte[65536];
                    for (int n; (n = in.read(b)) > 0; ) out.write(b, 0, n);
                    s.fsync(out);
                }
                Intent i = new Intent(c, Aviso.class);
                int f = PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S ? PendingIntent.FLAG_MUTABLE : 0);
                s.commit(PendingIntent.getBroadcast(c, id, i, f).getIntentSender());
            }
        } catch (IOException | RuntimeException e) {
            LimeLog.warning("No se pudo instalar: " + e);
        } finally {
            ocupado.set(false);
        }
    }

    /** La respuesta de Android a la instalación. */
    public static final class Aviso extends BroadcastReceiver {
        @Override
        public void onReceive(Context c, Intent i) {
            int estado = i.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
            if (estado == PackageInstaller.STATUS_PENDING_USER_ACTION) {
                Intent pregunta = Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU
                        ? i.getParcelableExtra(Intent.EXTRA_INTENT, Intent.class) : i.getParcelableExtra(Intent.EXTRA_INTENT);
                if (pregunta == null) return;
                try { c.startActivity(pregunta.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)); } catch (RuntimeException e) { LimeLog.warning("Sin permiso para preguntar: " + e); }
            } else if (estado != PackageInstaller.STATUS_SUCCESS) {
                LimeLog.warning("Instalación: " + estado + " " + i.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE));
                if (estado == PackageInstaller.STATUS_FAILURE_INVALID || estado == PackageInstaller.STATUS_FAILURE_CONFLICT) apk(c).delete();
            }
        }
    }
}
