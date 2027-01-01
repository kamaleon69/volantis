package volantis;

/** Dos empujones seguidos del joystick hacia delante pulsan L3, y queda pulsado mientras siga adelante. */
public final class Correr {
    static final long ENTRE = 300;
    private static final int EMPUJAR = (int) (.65f * 0x7FFE), SOLTAR = (int) (.35f * 0x7FFE);

    private boolean delante, corriendo;
    private long anterior = Long.MIN_VALUE / 2;

    /** x e y del joystick izquierdo (y positiva hacia delante) y la hora en ms. Dice si L3 va pulsado. */
    public synchronized boolean mover(int x, int y, long ahora) {
        if (delante) {
            if (y < SOLTAR) delante = corriendo = false;
        }
        else if (y > EMPUJAR && y > Math.abs(x)) {
            delante = true;
            corriendo = ahora - anterior <= ENTRE;
            anterior = ahora;
        }
        return corriendo;
    }
}
