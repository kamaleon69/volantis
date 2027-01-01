package volantis;

import com.limelight.nvstream.NvConnection;
import com.limelight.nvstream.input.KeyboardPacket;
import com.limelight.nvstream.input.MouseButtonPacket;

/** Traduce lo que hace el touchpad a ratón y teclas del PC. */
public final class Mando implements Touchpad.Salida {
    private static final int CTRL = 0xA2, ALT = 0xA4, WIN = 0x5B, TAB = 0x09, IZQUIERDA = 0x25, DERECHA = 0x27, D = 0x44, MAYUS = 0xA0;

    private final NvConnection conexion;
    private final Runnable teclado;

    public Mando(NvConnection conexion, Runnable teclado) { this.conexion = conexion; this.teclado = teclado; }

    @Override public void mover(int dx, int dy) { conexion.sendMouseMove((short) dx, (short) dy); }

    @Override public void boton(boolean derecho, boolean pulsado) {
        byte b = derecho ? MouseButtonPacket.BUTTON_RIGHT : MouseButtonPacket.BUTTON_LEFT;
        if (pulsado) conexion.sendMouseButtonDown(b); else conexion.sendMouseButtonUp(b);
    }

    @Override public void rueda(int vertical, int horizontal) {
        if (vertical != 0) conexion.sendMouseHighResScroll((short) vertical);
        if (horizontal != 0) conexion.sendMouseHighResHScroll((short) horizontal);
    }

    @Override public void zoom(int cantidad) {
        tecla(CTRL, true, KeyboardPacket.MODIFIER_CTRL);
        conexion.sendMouseHighResScroll((short) cantidad);
        tecla(CTRL, false, 0);
    }

    @Override public void atajo(Touchpad.Atajo a) {
        switch (a) {
            case TECLADO -> teclado.run();
            case VISTA_TAREAS -> combinar(KeyboardPacket.MODIFIER_META, TAB, WIN);
            case ESCRITORIO -> combinar(KeyboardPacket.MODIFIER_META, D, WIN);
            case VENTANA_SIGUIENTE -> combinar(KeyboardPacket.MODIFIER_ALT, TAB, ALT);
            case VENTANA_ANTERIOR -> combinar(KeyboardPacket.MODIFIER_ALT | KeyboardPacket.MODIFIER_SHIFT, TAB, ALT, MAYUS);
            case ESCRITORIO_IZQUIERDA -> combinar(KeyboardPacket.MODIFIER_META | KeyboardPacket.MODIFIER_CTRL, IZQUIERDA, WIN, CTRL);
            case ESCRITORIO_DERECHA -> combinar(KeyboardPacket.MODIFIER_META | KeyboardPacket.MODIFIER_CTRL, DERECHA, WIN, CTRL);
        }
    }

    private void combinar(int modificadores, int tecla, int... sujetas) {
        for (int s : sujetas) tecla(s, true, modificadores);
        tecla(tecla, true, modificadores);
        tecla(tecla, false, modificadores);
        for (int i = sujetas.length - 1; i >= 0; i--) tecla(sujetas[i], false, 0);
    }

    private void tecla(int codigo, boolean pulsada, int modificadores) {
        conexion.sendKeyboardInput((short) (0x8000 | codigo), pulsada ? KeyboardPacket.KEY_DOWN : KeyboardPacket.KEY_UP, (byte) modificadores, (byte) 0);
    }
}
