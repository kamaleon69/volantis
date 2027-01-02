package volantis;

import static org.junit.Assert.*;

import android.view.KeyCharacterMap;
import android.view.KeyEvent;
import android.view.View;
import android.view.inputmethod.EditorInfo;

import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.annotation.Config;

@RunWith(RobolectricTestRunner.class)
@Config(sdk = 35, application = android.app.Application.class)
public class TecladoMovilTest {
    private final StringBuilder pc = new StringBuilder();
    private final TecladoMovil t = new TecladoMovil(new View(RuntimeEnvironment.getApplication()), new EditorInfo(), new TecladoMovil.Salida() {
        public void texto(String s) { pc.append('"').append(s).append('"'); }
        public void tecla(short vk) { pc.append('<').append(Integer.toHexString(vk)).append('>'); }
    });

    private String tras(Runnable r) { pc.setLength(0); r.run(); return pc.toString(); }

    @Test public void losSimbolosVanTalCual() {
        for (String s : new String[]{ "@", "ñ", "Ñ", "á", "¿", "€", "\"", "/", "-", "_", "A", "😀" })
            assertEquals('"' + s + '"', tras(() -> t.commitText(s, 1)));
        assertEquals("\"roger@correo.es\"", tras(() -> t.commitText("roger@correo.es", 1)));
    }

    @Test public void lasLetrasSonTeclasParaLosJuegos() {
        assertEquals("<57>", tras(() -> t.commitText("w", 1)));
        assertEquals("<32>", tras(() -> t.commitText("2", 1)));
        assertEquals("<20>", tras(() -> t.commitText(" ", 1)));
        assertEquals("\"hola\"<d>\"ya\"", tras(() -> t.commitText("hola\nya", 1)));
        assertEquals("<d>", tras(() -> t.performEditorAction(0)));
    }

    @Test public void corregirYBorrar() {
        assertEquals("<48>", tras(() -> t.setComposingText("h", 1)));
        assertEquals("<4f>", tras(() -> t.setComposingText("ho", 1)));
        assertEquals("<8>\"as\"", tras(() -> t.setComposingText("has", 1)));
        assertEquals("<20>", tras(() -> t.commitText("has ", 1)));
        assertEquals("<8><8>", tras(() -> t.deleteSurroundingText(2, 0)));
        tras(() -> t.setComposingText("😀", 1));
        assertEquals("<8>\"😁\"", tras(() -> t.setComposingText("😁", 1)));
    }

    private static KeyEvent tecla(int k, int meta, int aparato, int marcas) { return new KeyEvent(0, 0, KeyEvent.ACTION_DOWN, k, 0, meta, aparato, 0, marcas); }

    /** Otros teclados mandan teclas en lugar de texto: la arroba llega como Mayús + 2. */
    @Test public void tecladosQueMandanTeclas() {
        int v = KeyCharacterMap.VIRTUAL_KEYBOARD, may = KeyEvent.META_SHIFT_ON | KeyEvent.META_SHIFT_LEFT_ON;
        assertEquals("@", TecladoMovil.textoDe(tecla(KeyEvent.KEYCODE_2, may, v, 0), false));
        assertEquals("@", TecladoMovil.textoDe(tecla(KeyEvent.KEYCODE_AT, 0, v, KeyEvent.FLAG_SOFT_KEYBOARD), false));
        assertEquals("/", TecladoMovil.textoDe(tecla(KeyEvent.KEYCODE_SLASH, 0, v, 0), false));
        assertNull(TecladoMovil.textoDe(tecla(KeyEvent.KEYCODE_W, 0, v, 0), false));
        assertNull(TecladoMovil.textoDe(tecla(KeyEvent.KEYCODE_ENTER, 0, v, 0), false));
        assertNull(TecladoMovil.textoDe(tecla(KeyEvent.KEYCODE_SLASH, 0, v, 0), true));
        assertNull("un teclado de verdad sigue igual", TecladoMovil.textoDe(tecla(KeyEvent.KEYCODE_2, may, 7, 0), false));
    }
}
