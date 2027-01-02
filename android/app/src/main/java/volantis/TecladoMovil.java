package volantis;

import android.text.InputType;
import android.view.KeyCharacterMap;
import android.view.KeyEvent;
import android.view.View;
import android.view.inputmethod.BaseInputConnection;
import android.view.inputmethod.EditorInfo;

/**
 * Lo que se escribe con el teclado del móvil llega al PC tal cual, sea cual sea el idioma de su teclado.
 * Sin esto, Android convierte cada carácter en teclas de un teclado americano, y «@» acaba siendo comillas.
 */
public final class TecladoMovil extends BaseInputConnection {
    public static final short BORRAR = 0x08, TABULADOR = 0x09, INTRO = 0x0D, SUPRIMIR = 0x2E;

    public interface Salida {
        /** Caracteres ya escritos, sin pasar por ninguna distribución. */
        void texto(String t);
        /** Una tecla (código de Windows), pulsada y soltada. */
        void tecla(short vk);
    }

    private final Salida salida;
    private String aMedias = "";

    public TecladoMovil(View v, EditorInfo info, Salida s) {
        super(v, false);
        salida = s;
        // Sin corrector ni pantalla completa: cada letra sale en cuanto se pulsa
        info.inputType = InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS;
        info.imeOptions = EditorInfo.IME_ACTION_NONE | EditorInfo.IME_FLAG_NO_ENTER_ACTION | EditorInfo.IME_FLAG_NO_FULLSCREEN | EditorInfo.IME_FLAG_NO_EXTRACT_UI;
    }

    /** Estas van como tecla, porque muchos juegos no atienden al texto. Están en el mismo sitio en español y en inglés. */
    public static boolean esTecla(int c) { return c >= 'a' && c <= 'z' || c >= '0' && c <= '9' || c == ' '; }

    /** El texto que hay que mandar por una tecla de un teclado en pantalla, o nulo si tiene que ir como tecla. */
    public static String textoDe(KeyEvent e, boolean conAtajo) {
        boolean enPantalla = e.getDeviceId() == KeyCharacterMap.VIRTUAL_KEYBOARD || (e.getFlags() & KeyEvent.FLAG_SOFT_KEYBOARD) != 0;
        int k = e.getKeyCode();
        if (!enPantalla || conAtajo || k >= KeyEvent.KEYCODE_NUMPAD_0 && k <= KeyEvent.KEYCODE_NUMPAD_EQUALS) return null;
        int c = e.getUnicodeChar();
        return c <= ' ' || (c & KeyCharacterMap.COMBINING_ACCENT) != 0 || Character.isISOControl(c) || esTecla(c) ? null : new String(Character.toChars(c));
    }

    private void escribir(String t) {
        if (t.codePointCount(0, t.length()) == 1 && esTecla(t.codePointAt(0))) {
            salida.tecla((short) Character.toUpperCase(t.charAt(0))); // en Windows, el código de una letra es su mayúscula
            return;
        }
        StringBuilder b = new StringBuilder();
        for (int i = 0; i < t.length(); i++) {
            char c = t.charAt(i);
            if (c != '\n' && c != '\t') { if (c >= ' ') b.append(c); continue; }
            if (b.length() > 0) salida.texto(b.toString());
            b.setLength(0);
            salida.tecla(c == '\n' ? INTRO : TABULADOR);
        }
        if (b.length() > 0) salida.texto(b.toString());
    }

    /** Cambia lo que estaba a medias por lo nuevo, tocando solo lo que es distinto. */
    private void cambiar(String nuevo) {
        int igual = 0, tope = Math.min(aMedias.length(), nuevo.length());
        while (igual < tope && aMedias.charAt(igual) == nuevo.charAt(igual)) igual++;
        if (igual > 0 && Character.isHighSurrogate(aMedias.charAt(igual - 1))) igual--;
        teclas(BORRAR, aMedias.codePointCount(igual, aMedias.length()));
        if (igual < nuevo.length()) escribir(nuevo.substring(igual));
    }

    private void teclas(short vk, int veces) { for (int i = 0; i < Math.min(veces, 200); i++) salida.tecla(vk); }

    @Override public boolean commitText(CharSequence t, int cursor) { cambiar(t.toString()); aMedias = ""; return true; }
    @Override public boolean setComposingText(CharSequence t, int cursor) { cambiar(t.toString()); aMedias = t.toString(); return true; }
    @Override public boolean finishComposingText() { aMedias = ""; return true; }
    @Override public boolean setComposingRegion(int a, int b) { return true; }
    @Override public boolean deleteSurroundingText(int antes, int despues) { aMedias = ""; teclas(BORRAR, antes); teclas(SUPRIMIR, despues); return true; }
    @Override public boolean deleteSurroundingTextInCodePoints(int antes, int despues) { return deleteSurroundingText(antes, despues); }
    @Override public boolean performEditorAction(int accion) { salida.tecla(INTRO); return true; }
}
