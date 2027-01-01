package volantis;

import static org.junit.Assert.*;

import android.content.SharedPreferences;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.os.Looper;
import android.preference.PreferenceManager;
import android.view.View;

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

/** Las pantallas del mando en pantalla, con una captura de cada una en build/capturas. */
@RunWith(RobolectricTestRunner.class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
@Config(sdk = 35, application = android.app.Application.class, qualifiers = "es-w832dp-h384dp-land-xhdpi") // el A55, tumbado
public class MandoPantallaTest {
    private final SharedPreferences datos = PreferenceManager.getDefaultSharedPreferences(RuntimeEnvironment.getApplication());

    private static void captura(MandoPantalla p, String nombre) throws IOException {
        Shadows.shadowOf(Looper.getMainLooper()).idle();
        View v = p.getWindow().getDecorView();
        Bitmap b = Bitmap.createBitmap(v.getWidth(), v.getHeight(), Bitmap.Config.ARGB_8888);
        v.draw(new Canvas(b));
        File f = new File("build/capturas");
        f.mkdirs();
        try (FileOutputStream o = new FileOutputStream(new File(f, nombre + ".png"))) { b.compress(Bitmap.CompressFormat.PNG, 100, o); }
    }

    private MandoPantalla abrir(String modo) {
        datos.edit().putString(Distribucion.MODO, modo).putBoolean("checkbox_show_onscreen_controls", true).commit();
        return Robolectric.buildActivity(MandoPantalla.class).setup().get();
    }

    @Test public void lasHechas() throws IOException {
        for (String m : new String[]{ Distribucion.CLASICO, Distribucion.ACCION, Distribucion.RETRO }) captura(abrir(m), "mando-" + m);
    }

    @Test public void equilibrar() throws IOException {
        datos.edit().putString(Distribucion.PROPIO, DistribucionTest.torcida(Distribucion.CLASICO, 4, 5, 156).texto()).commit();
        MandoPantalla p = abrir(Distribucion.A_MI_GUSTO);
        captura(p, "mando-propio");
        p.editar();
        captura(p, "editor-antes");
        p.editor().equilibrar();
        captura(p, "editor-despues");
        assertEquals(Distribucion.propia(datos).texto(), Distribucion.propia(datos).equilibrar(156).texto(), Distribucion.propia(datos).texto());
    }

    /** El desplegable del engranaje, con una partida de mentira debajo. */
    @Test public void engranaje() throws IOException {
        MandoPantalla p = abrir(Distribucion.CLASICO);
        android.widget.FrameLayout juego = new android.widget.FrameLayout(p);
        android.widget.ImageView i = new android.widget.ImageView(p);
        i.setImageResource(com.limelight.R.drawable.fondo_hielo);
        i.setScaleType(android.widget.ImageView.ScaleType.CENTER_CROP);
        juego.addView(i);
        LienzoMando l = new LienzoMando(p);
        l.poner(Distribucion.actual(datos));
        juego.addView(l);
        p.setContentView(juego);
        String[] hecho = { "" };
        MenuPartida m = new MenuPartida(p, new MenuPartida.Partida() {
            public boolean tactilComoTouchpad() { return true; }
            public void tactilComoTouchpad(boolean si) {}
            public boolean mandoEnPantalla() { return true; }
            public void mandoEnPantalla(boolean si) { hecho[0] += si ? "+" : "-"; }
            public void toggleKeyboard() { hecho[0] += "teclado"; }
            public void soltarMandos() { hecho[0] += "suelta "; }
            public void salir() {}
        });
        captura(p, "partida");
        m.desplegar();
        assertTrue(m.abierto());
        captura(p, "engranaje");
        pulsar(p, "Retro");
        assertFalse(m.abierto());
        assertEquals(Distribucion.RETRO, Distribucion.modo(datos));
        m.desplegar();
        pulsar(p, "Teclado");
        assertEquals("suelta +suelta teclado", hecho[0]);
        m.desplegar();
        pulsar(p, "Personalizar");
        assertTrue(m.abierto());
        m.alternar(); // Atrás: guarda y vuelve a la partida con el mando puesto
        assertFalse(m.abierto());
        assertTrue(hecho[0].endsWith("-+"));
        assertEquals(Distribucion.A_MI_GUSTO, Distribucion.modo(datos));
    }

    /** El botón discreto: saca el teclado, no tapa el mando y se puede quitar. */
    @Test public void botonTeclado() throws IOException {
        Shadows.shadowOf(RuntimeEnvironment.getApplication().getPackageManager()).setSystemFeature(android.content.pm.PackageManager.FEATURE_TOUCHSCREEN, true);
        for (String modo : new String[]{ Distribucion.CLASICO, Distribucion.ACCION, Distribucion.RETRO }) {
            MandoPantalla p = abrir(modo);
            android.widget.FrameLayout capa = new android.widget.FrameLayout(p);
            android.widget.ImageView juego = new android.widget.ImageView(p);
            juego.setImageResource(com.limelight.R.drawable.fondo_hielo);
            juego.setScaleType(android.widget.ImageView.ScaleType.CENTER_CROP);
            capa.addView(juego);
            int[] veces = { 0 };
            BotonTeclado b = BotonTeclado.poner(capa, juego, () -> veces[0]++);
            assertEquals(1, capa.indexOfChild(b));
            p.setContentView(capa);
            captura(p, "teclado-solo");
            LienzoMando l = new LienzoMando(p);
            l.poner(Distribucion.actual(datos));
            capa.addView(l);
            captura(p, "teclado-" + modo);
            assertEquals(capa.getWidth() / 2f, b.getLeft() + b.getWidth() / 2f, 1);
            b.performClick();
            assertEquals(1, veces[0]);
            datos.edit().putBoolean(BotonTeclado.AJUSTE, false).commit();
            assertNull(BotonTeclado.poner(capa, juego, () -> {}));
            datos.edit().remove(BotonTeclado.AJUSTE).commit();
        }
    }

    private static void pulsar(MandoPantalla p, String texto) {
        java.util.ArrayList<View> v = new java.util.ArrayList<>();
        p.getWindow().getDecorView().findViewsWithText(v, texto, View.FIND_VIEWS_WITH_TEXT);
        v.get(0).performClick();
    }
}
