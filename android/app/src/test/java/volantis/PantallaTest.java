package volantis;

import static org.junit.Assert.assertEquals;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.os.Looper;
import android.view.View;

import com.limelight.nvstream.http.ComputerDetails;
import com.limelight.nvstream.http.PairingManager;

import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.Shadows;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.GraphicsMode;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;

/** Abre la pantalla principal en cada estado y deja una captura en build/capturas. */
@RunWith(RobolectricTestRunner.class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
@Config(sdk = 35, application = android.app.Application.class)
public class PantallaTest {
    private static final String ALTO = "es-w393dp-h852dp-xhdpi", ANCHO = "es-w852dp-h393dp-land-xhdpi";

    private static ComputerDetails pc(ComputerDetails.State e) {
        ComputerDetails d = new ComputerDetails();
        d.uuid = "u1"; d.name = "DESKTOP-7F3K2"; d.macAddress = "aa:bb:cc:dd:ee:ff"; d.state = e;
        d.localAddress = d.activeAddress = new ComputerDetails.AddressTuple("192.168.1.20", 47989);
        d.pairState = PairingManager.PairState.PAIRED;
        StringBuilder x = new StringBuilder("<root status_code=\"200\">");
        int i = 1;
        for (String n : new String[]{"Modo Steam", "Escritorio del PC", "Cyberpunk 2077", "Hollow Knight"}) x.append("<App><AppTitle>").append(n).append("</AppTitle><ID>").append(i++).append("</ID><IsHdrSupported>0</IsHdrSupported></App>");
        d.rawAppList = x + "</root>";
        d.runningGameId = 3;
        return d;
    }

    private static void captura(Principal p, String nombre) throws IOException {
        Shadows.shadowOf(Looper.getMainLooper()).idle();
        View v = p.getWindow().getDecorView();
        Bitmap b = Bitmap.createBitmap(v.getWidth(), v.getHeight(), Bitmap.Config.ARGB_8888);
        v.draw(new Canvas(b));
        File f = new File("build/capturas");
        f.mkdirs();
        try (FileOutputStream o = new FileOutputStream(new File(f, nombre + ".png"))) { b.compress(Bitmap.CompressFormat.PNG, 100, o); }
    }

    private static Principal abrir(String forma, ComputerDetails d) {
        RuntimeEnvironment.setQualifiers(forma);
        Principal p = Robolectric.buildActivity(Principal.class).setup().get();
        if (d != null) {
            Apodos.poner(p, d, "PC de camaleón");
            p.pcs.put(d.uuid, d);
            p.refrescar();
            assertEquals(d.state == ComputerDetails.State.ONLINE ? "Cyberpunk 2077" : "Despertar", p.titulo());
        }
        return p;
    }

    @Test public void fuegoAlto() throws IOException { captura(abrir(ALTO, pc(ComputerDetails.State.ONLINE)), "fuego-alto"); }
    @Test public void fuegoAncho() throws IOException { captura(abrir(ANCHO, pc(ComputerDetails.State.ONLINE)), "fuego-ancho"); }
    @Test public void hieloAlto() throws IOException { captura(abrir(ALTO, pc(ComputerDetails.State.OFFLINE)), "hielo-alto"); }
    @Test public void sinPc() throws IOException { captura(abrir(ANCHO, null), "sin-pc"); }
    @Test public void ajustes() throws IOException { Principal p = abrir(ALTO, pc(ComputerDetails.State.ONLINE)); p.ajustes(); captura(p, "ajustes"); }

    private static void boton(Principal p, int accion, int tecla) {
        p.dispatchKeyEvent(new android.view.KeyEvent(0, 0, accion, tecla, 0, 0, 1, 0, 0, android.view.InputDevice.SOURCE_GAMEPAD));
    }

    @Test public void creaUnAtajoPulsandoDosBotones() throws IOException {
        Principal p = abrir(ALTO, pc(ComputerDetails.State.ONLINE));
        android.content.SharedPreferences s = android.preference.PreferenceManager.getDefaultSharedPreferences(p);
        p.atajo(Atajos.TECLADO, com.limelight.R.string.v_atajo_teclado);
        captura(p, "atajo");
        boton(p, 0, android.view.KeyEvent.KEYCODE_BUTTON_START);
        boton(p, 0, android.view.KeyEvent.KEYCODE_BUTTON_SELECT); // el del menú: no lo deja repetir
        assertEquals(0, Atajos.leer(s, Atajos.TECLADO));
        boton(p, 1, android.view.KeyEvent.KEYCODE_BUTTON_START);
        boton(p, 0, android.view.KeyEvent.KEYCODE_BUTTON_THUMBR);
        assertEquals("SELECT + R3", Atajos.nombre(Atajos.leer(s, Atajos.TECLADO)));
        captura(p, "mandos");
    }
}
