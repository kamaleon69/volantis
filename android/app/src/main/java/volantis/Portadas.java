package volantis;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.os.Handler;
import android.os.Looper;
import android.util.LruCache;

import com.limelight.LimeLog;
import com.limelight.binding.PlatformBinding;
import com.limelight.nvstream.http.ComputerDetails;
import com.limelight.nvstream.http.NvApp;
import com.limelight.nvstream.http.NvHTTP;
import com.limelight.utils.ServerHelper;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.function.Consumer;

/** Las portadas de los juegos: de la memoria, del móvil o del PC, en ese orden. */
final class Portadas {
    private final Context contexto;
    private final ExecutorService hilos = Executors.newFixedThreadPool(3);
    private final Handler pantalla = new Handler(Looper.getMainLooper());
    private final LruCache<String, Bitmap> memoria = new LruCache<>(40);

    Portadas(Context c) { contexto = c.getApplicationContext(); }

    Bitmap enMemoria(ComputerDetails pc, NvApp juego) { return memoria.get(clave(pc, juego)); }

    void pedir(ComputerDetails pc, NvApp juego, String idMovil, Consumer<Bitmap> listo) {
        String clave = clave(pc, juego);
        hilos.execute(() -> {
            File archivo = new File(new File(contexto.getCacheDir(), "portadas"), clave);
            Bitmap b = leer(archivo);
            if (b == null && idMovil != null && pc.activeAddress != null) {
                try {
                    bajar(pc, juego, idMovil, archivo);
                    b = leer(archivo);
                } catch (IOException e) {
                    LimeLog.warning("Sin portada de " + juego.getAppName() + ": " + e);
                }
            }
            if (b == null) return;
            memoria.put(clave, b);
            Bitmap lista = b;
            pantalla.post(() -> listo.accept(lista));
        });
    }

    void olvidar(ComputerDetails pc) {
        File[] todas = new File(contexto.getCacheDir(), "portadas").listFiles((d, n) -> n.startsWith(pc.uuid + "_"));
        if (todas != null) for (File f : todas) f.delete();
    }

    void cerrar() { hilos.shutdownNow(); }

    private static String clave(ComputerDetails pc, NvApp juego) { return pc.uuid + "_" + juego.getAppId(); }

    private void bajar(ComputerDetails pc, NvApp juego, String idMovil, File destino) throws IOException {
        NvHTTP http = new NvHTTP(ServerHelper.getCurrentAddressFromComputer(pc), pc.httpsPort, idMovil, pc.serverCert,
                PlatformBinding.getCryptoProvider(contexto), pc.isCaTrustedIdentity());
        File carpeta = destino.getParentFile();
        if (!carpeta.isDirectory() && !carpeta.mkdirs()) throw new IOException("no se puede guardar");
        File parcial = File.createTempFile("bajando", null, carpeta);
        try (InputStream in = http.getBoxArt(juego); FileOutputStream out = new FileOutputStream(parcial)) {
            byte[] trozo = new byte[16384];
            int n, total = 0;
            while ((n = in.read(trozo)) > 0) {
                if ((total += n) > 20 << 20) throw new IOException("portada demasiado grande");
                out.write(trozo, 0, n);
            }
        } catch (IOException e) {
            parcial.delete();
            throw e;
        }
        if (!parcial.renameTo(destino)) parcial.delete();
    }

    private static Bitmap leer(File f) {
        if (!f.isFile()) return null;
        BitmapFactory.Options o = new BitmapFactory.Options();
        o.inJustDecodeBounds = true;
        BitmapFactory.decodeFile(f.getPath(), o);
        o.inSampleSize = Math.max(1, Integer.highestOneBit(Math.max(1, o.outWidth / 400)));
        o.inJustDecodeBounds = false;
        return BitmapFactory.decodeFile(f.getPath(), o);
    }
}
