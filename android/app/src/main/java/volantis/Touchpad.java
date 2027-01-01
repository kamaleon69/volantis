package volantis;

import android.view.MotionEvent;

/**
 * La pantalla como el touchpad de un portátil. Un dedo mueve, tocar hace clic, tocar y arrastrar mueve cosas;
 * dos dedos desplazan, hacen zoom o clic derecho; tres y cuatro dedos cambian de ventana y de escritorio.
 */
public final class Touchpad {
    public enum Atajo { VISTA_TAREAS, ESCRITORIO, VENTANA_SIGUIENTE, VENTANA_ANTERIOR, ESCRITORIO_IZQUIERDA, ESCRITORIO_DERECHA, TECLADO }

    public interface Salida {
        void mover(int dx, int dy);
        void boton(boolean derecho, boolean pulsado);
        void rueda(int vertical, int horizontal);
        void zoom(int cantidad);
        void atajo(Atajo a);
    }

    private enum Modo { NADA, MOVER, ARRASTRAR, DESPLAZAR, ZOOM, HECHO }

    static final long TOQUE_MS = 220, SEGUNDO_TOQUE_MS = 260;
    private static final float QUIETO_DP = 9, PELLIZCO_DP = 22, GESTO_DP = 45, CERCA_DP = 60;
    private static final float RUEDA_POR_DP = 2.4f, ZOOM_POR_DP = 2.2f;

    private final Salida salida;
    private final float densidad;
    private Modo modo = Modo.NADA;
    private int maximo;
    private long bajada, ultimoToque = -10000;
    private float toqueX, toqueY;
    private boolean puedeArrastrar, arrastrando;
    private float inicioX, inicioY, inicioAbierto, antesX, antesY, antesAbierto, restoX, restoY;

    public Touchpad(Salida salida, float densidad) {
        this.salida = salida;
        this.densidad = densidad;
    }

    public void evento(MotionEvent e) {
        int accion = e.getActionMasked();
        if (accion == MotionEvent.ACTION_MOVE) for (int h = 0; h < e.getHistorySize(); h++) leer(e, h, -1, accion);
        leer(e, -1, accion == MotionEvent.ACTION_POINTER_UP ? e.getActionIndex() : -1, accion);
    }

    private void leer(MotionEvent e, int historia, int fuera, int accion) {
        int n = e.getPointerCount(), k = 0;
        float[] x = new float[n], y = new float[n];
        for (int i = 0; i < n; i++) {
            if (i == fuera) continue;
            x[k] = historia < 0 ? e.getX(i) : e.getHistoricalX(i, historia);
            y[k++] = historia < 0 ? e.getY(i) : e.getHistoricalY(i, historia);
        }
        long t = historia < 0 ? e.getEventTime() : e.getHistoricalEventTime(historia);
        switch (accion) {
            case MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> baja(x, y, k, t);
            case MotionEvent.ACTION_MOVE -> mueve(x, y, k);
            case MotionEvent.ACTION_POINTER_UP -> referencia(x, y, k);
            case MotionEvent.ACTION_UP -> sube(t);
            case MotionEvent.ACTION_CANCEL -> cancelar();
            default -> { }
        }
    }

    void baja(float[] x, float[] y, int n, long t) {
        if (n == 1) {
            soltar();
            modo = Modo.NADA;
            maximo = 0;
            bajada = t;
            restoX = restoY = 0;
            puedeArrastrar = t - ultimoToque < SEGUNDO_TOQUE_MS && Math.hypot(x[0] - toqueX, y[0] - toqueY) < CERCA_DP * densidad;
        } else if (modo == Modo.MOVER) {
            modo = Modo.NADA; // otro dedo mientras se movía: empieza un gesto de dos
        }
        maximo = Math.max(maximo, n);
        referencia(x, y, n);
        inicioX = antesX; inicioY = antesY; inicioAbierto = antesAbierto;
    }

    void mueve(float[] x, float[] y, int n) {
        if (modo == Modo.HECHO) return;
        float cx = media(x, n), cy = media(y, n), abierto = abierto(x, y, n);
        float lejos = (float) Math.hypot(cx - inicioX, cy - inicioY) / densidad;
        if (modo == Modo.NADA) {
            if (maximo >= 3) {
                if (n == maximo && lejos > GESTO_DP) { gesto(cx - inicioX, cy - inicioY); modo = Modo.HECHO; }
                return;
            }
            if (maximo == 2) {
                if (n < 2) return;
                if (Math.abs(abierto - inicioAbierto) / densidad > PELLIZCO_DP && lejos < PELLIZCO_DP) modo = Modo.ZOOM;
                else if (lejos > QUIETO_DP) modo = Modo.DESPLAZAR;
                else return;
            } else {
                if (lejos < QUIETO_DP) return;
                if (puedeArrastrar) { modo = Modo.ARRASTRAR; arrastrando = true; salida.boton(false, true); }
                else modo = Modo.MOVER;
            }
            antesX = cx; antesY = cy; antesAbierto = abierto;
            return;
        }
        float dx = (cx - antesX) / densidad, dy = (cy - antesY) / densidad;
        switch (modo) {
            case MOVER, ARRASTRAR -> { float a = aceleracion(dx, dy); enviar(dx * a, dy * a, false); }
            case DESPLAZAR -> { if (n == 2) enviar(-dx * RUEDA_POR_DP, dy * RUEDA_POR_DP, true); }
            case ZOOM -> {
                if (n == 2) {
                    restoY += (abierto - antesAbierto) / densidad * ZOOM_POR_DP;
                    int z = (int) restoY;
                    if (z != 0) { restoY -= z; salida.zoom(z); }
                }
            }
            default -> { }
        }
        antesX = cx; antesY = cy; antesAbierto = abierto;
    }

    void sube(long t) {
        boolean toque = modo == Modo.NADA && t - bajada < TOQUE_MS;
        soltar();
        if (toque) {
            if (maximo == 1) {
                clic(false);
                ultimoToque = t; toqueX = antesX; toqueY = antesY;
            } else if (maximo == 2) clic(true);
            else if (maximo == 3) salida.atajo(Atajo.TECLADO);
        }
        modo = Modo.NADA;
        maximo = 0;
    }

    public void cancelar() {
        soltar();
        modo = Modo.HECHO;
    }

    private void clic(boolean derecho) { salida.boton(derecho, true); salida.boton(derecho, false); }

    private void soltar() {
        if (arrastrando) { arrastrando = false; salida.boton(false, false); }
    }

    private void gesto(float dx, float dy) {
        boolean lado = Math.abs(dx) > Math.abs(dy);
        if (!lado) salida.atajo(dy < 0 ? Atajo.VISTA_TAREAS : Atajo.ESCRITORIO);
        else if (maximo == 3) salida.atajo(dx > 0 ? Atajo.VENTANA_SIGUIENTE : Atajo.VENTANA_ANTERIOR);
        else salida.atajo(dx > 0 ? Atajo.ESCRITORIO_IZQUIERDA : Atajo.ESCRITORIO_DERECHA);
    }

    /** Despacio es preciso; deprisa cruza la pantalla. */
    private static float aceleracion(float dx, float dy) {
        float v = (float) Math.hypot(dx, dy);
        return Math.min(3.2f, 1.1f + v * .16f);
    }

    // Lo que no llega a un punto entero se guarda, o los movimientos lentos se perderían.
    private void enviar(float dx, float dy, boolean rueda) {
        restoX += dx; restoY += dy;
        int ex = (int) restoX, ey = (int) restoY;
        if (ex == 0 && ey == 0) return;
        restoX -= ex; restoY -= ey;
        if (rueda) salida.rueda(ey, ex); else salida.mover(ex, ey);
    }

    private void referencia(float[] x, float[] y, int n) {
        antesX = media(x, n); antesY = media(y, n); antesAbierto = abierto(x, y, n);
    }

    private static float media(float[] v, int n) {
        float s = 0;
        for (int i = 0; i < n; i++) s += v[i];
        return s / Math.max(1, n);
    }

    private static float abierto(float[] x, float[] y, int n) {
        return n < 2 ? 0 : (float) Math.hypot(x[0] - x[1], y[0] - y[1]);
    }
}
