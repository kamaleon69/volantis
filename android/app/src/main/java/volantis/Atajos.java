package volantis;

import android.content.SharedPreferences;
import android.view.KeyEvent;

import com.limelight.nvstream.input.ControllerPacket;

/** Los atajos del mando: dos botones a la vez que son para Volantis y no para el juego. */
public final class Atajos {
    public static final String MENU = "atajo_menu", TECLADO = "atajo_teclado", CORRER = "correr_doble";
    public static final int DE_SERIE = ControllerPacket.BACK_FLAG | ControllerPacket.PLAY_FLAG;

    private static final int[] TECLAS = {
        KeyEvent.KEYCODE_BUTTON_SELECT, KeyEvent.KEYCODE_BACK, KeyEvent.KEYCODE_BUTTON_START, KeyEvent.KEYCODE_MENU,
        KeyEvent.KEYCODE_BUTTON_L1, KeyEvent.KEYCODE_BUTTON_R1, KeyEvent.KEYCODE_BUTTON_THUMBL, KeyEvent.KEYCODE_BUTTON_THUMBR,
        KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_BUTTON_B, KeyEvent.KEYCODE_BUTTON_X, KeyEvent.KEYCODE_BUTTON_Y };
    private static final int[] BOTONES = {
        ControllerPacket.BACK_FLAG, ControllerPacket.BACK_FLAG, ControllerPacket.PLAY_FLAG, ControllerPacket.PLAY_FLAG,
        ControllerPacket.LB_FLAG, ControllerPacket.RB_FLAG, ControllerPacket.LS_CLK_FLAG, ControllerPacket.RS_CLK_FLAG,
        ControllerPacket.A_FLAG, ControllerPacket.B_FLAG, ControllerPacket.X_FLAG, ControllerPacket.Y_FLAG };
    private static final String[] NOMBRES = { "SELECT", null, "START", null, "L1", "R1", "L3", "R3", "A / ✕", "B / ○", "X / □", "Y / △" };

    private Atajos() {}

    /** El botón del mando que corresponde a una tecla de Android, o 0. */
    public static int boton(int tecla) {
        for (int i = 0; i < TECLAS.length; i++) if (TECLAS[i] == tecla) return BOTONES[i];
        return 0;
    }

    /** «SELECT + START», o vacío si no hay atajo. */
    static String nombre(int atajo) {
        StringBuilder s = new StringBuilder();
        for (int i = 0; i < BOTONES.length; i++) {
            if (NOMBRES[i] == null || (atajo & BOTONES[i]) == 0) continue;
            if (s.length() > 0) s.append(" + ");
            s.append(NOMBRES[i]);
        }
        return s.toString();
    }

    public static int leer(SharedPreferences p, String cual) { return p.getInt(cual, cual.equals(MENU) ? DE_SERIE : 0); }

    /** Guarda el atajo. Devuelve false si esos botones ya son del otro. */
    static boolean guardar(SharedPreferences p, String cual, int atajo) {
        if (atajo != 0 && atajo == leer(p, cual.equals(MENU) ? TECLADO : MENU)) return false;
        p.edit().putInt(cual, atajo).apply();
        return true;
    }

    /** Lee los dos botones que se pulsan a la vez para crear un atajo. */
    static final class Lectura {
        private int pulsados;
        /** Devuelve el atajo en cuanto hay dos botones pulsados; si no, 0. */
        int tecla(int boton, boolean abajo) {
            pulsados = abajo ? pulsados | boton : pulsados & ~boton;
            return Integer.bitCount(pulsados) == 2 ? pulsados : 0;
        }
    }

    /** Los botones de un atajo ya usado: no llegan al juego hasta que se sueltan. */
    public static final class Tragados {
        private int botones;
        public synchronized void tragar(int b) { botones |= b; }
        public synchronized boolean tiene(int b) { return (botones & b) != 0; }
        public synchronized void soltar(int b) { botones &= ~b; }
        public synchronized int quitar(int mapa) { return mapa & ~botones; }
        /** Con el estado completo del mando: olvida los que ya no están pulsados. */
        public synchronized int estado(int mapa) { botones &= mapa; return mapa & ~botones; }
    }
}
