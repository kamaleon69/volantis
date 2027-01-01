package volantis;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertTrue;

import org.junit.Test;

import java.util.ArrayList;
import java.util.List;

public class TouchpadTest {
    private final List<String> hecho = new ArrayList<>();
    private int mx, my, rueda, ruedaH, zoom;
    private final Touchpad t = new Touchpad(new Touchpad.Salida() {
        @Override public void mover(int dx, int dy) { mx += dx; my += dy; }
        @Override public void boton(boolean d, boolean p) { hecho.add((d ? "der" : "izq") + (p ? "+" : "-")); }
        @Override public void rueda(int v, int h) { rueda += v; ruedaH += h; }
        @Override public void zoom(int c) { zoom += c; }
        @Override public void atajo(Touchpad.Atajo a) { hecho.add(a.name()); }
    }, 1);

    private static float[] a(float... v) { return v; }
    private void unDedo(float x, long ms) { t.baja(a(x), a(100), 1, ms); }

    /** Baja n dedos separados 40, los arrastra en pasos y los levanta. */
    private void gesto(int n, float dx, float dy, long dura) {
        float[] x = new float[n], y = new float[n];
        for (int i = 0; i < n; i++) { x[i] = 200 + i * 40; y[i] = 200; t.baja(x, y, i + 1, 1000 + i * 5); }
        for (int p = 0; p < 20 && (dx != 0 || dy != 0); p++) {
            for (int i = 0; i < n; i++) { x[i] += dx / 20; y[i] += dy / 20; }
            t.mueve(x, y, n);
        }
        t.sube(1000 + dura);
    }

    @Test public void tocarHaceClic() { gesto(1, 0, 0, 80); assertEquals(List.of("izq+", "izq-"), hecho); assertEquals(0, mx); }
    @Test public void tocarConDosEsClicDerecho() { gesto(2, 0, 0, 90); assertEquals(List.of("der+", "der-"), hecho); }
    @Test public void tocarConTresAbreElTeclado() { gesto(3, 0, 0, 90); assertEquals(List.of("TECLADO"), hecho); }
    @Test public void mantenerNoHaceClic() { gesto(1, 0, 0, 900); assertTrue(hecho.isEmpty()); }
    @Test public void moverNoHaceClic() { gesto(1, 100, -50, 120); assertTrue(hecho.isEmpty()); assertTrue(mx > 90 && my < -40); }

    @Test public void tocarYArrastrar() {
        gesto(1, 0, 0, 80);
        hecho.clear();
        unDedo(205, 1200);
        t.mueve(a(240), a(100), 1); // lejos en vertical del toque, pero cerca del umbral
        t.mueve(a(300), a(100), 1);
        t.sube(1600);
        assertTrue(hecho.isEmpty()); // empezó a 100 px del toque: es mover, no arrastrar
        gesto(1, 0, 0, 80);
        hecho.clear();
        t.baja(a(205), a(205), 1, 1200);
        t.mueve(a(240), a(205), 1);
        t.mueve(a(300), a(205), 1);
        t.sube(1600);
        assertEquals(List.of("izq+", "izq-"), hecho);
        assertTrue(mx > 50);
    }

    @Test public void dosToquesSeguidosSonDobleClic() {
        gesto(1, 0, 0, 80);
        t.baja(a(201), a(201), 1, 1180);
        t.sube(1240);
        assertEquals(List.of("izq+", "izq-", "izq+", "izq-"), hecho);
    }

    @Test public void cancelarSueltaLoArrastrado() {
        gesto(1, 0, 0, 80);
        hecho.clear();
        t.baja(a(205), a(205), 1, 1200);
        t.mueve(a(240), a(205), 1);
        t.cancelar();
        assertEquals(List.of("izq+", "izq-"), hecho);
    }

    @Test public void dosDedosDesplazanSinMoverElCursor() {
        gesto(2, 0, 100, 300);
        assertTrue(rueda > 150);
        assertEquals(0, my);
        gesto(2, 100, 0, 300);
        assertTrue(ruedaH < -150);
        assertTrue(hecho.isEmpty());
    }

    @Test public void pellizcarHaceZoom() {
        t.baja(a(200), a(200), 1, 0);
        t.baja(a(200, 260), a(200, 200), 2, 10);
        for (int i = 1; i <= 20; i++) t.mueve(a(200 - i * 4, 260 + i * 4), a(200, 200), 2);
        t.sube(500);
        assertTrue(zoom > 150);
        assertEquals(0, rueda);
    }

    @Test public void levantarUnDedoNoMueveElCursor() {
        t.baja(a(200), a(200), 1, 0);
        t.baja(a(200, 260), a(200, 200), 2, 10);
        for (int i = 1; i <= 10; i++) t.mueve(a(200, 260), a(200 + i * 4, 200 + i * 4), 2);
        for (int i = 1; i <= 10; i++) t.mueve(a(200 + i * 8), a(240), 1);
        t.sube(500);
        assertEquals(0, mx);
    }

    @Test public void tresYCuatroDedos() {
        gesto(3, 0, -90, 300); gesto(3, 0, 90, 300); gesto(3, 90, 0, 300); gesto(3, -90, 0, 300); gesto(4, 90, 0, 300); gesto(4, -90, 0, 300);
        assertEquals(List.of("VISTA_TAREAS", "ESCRITORIO", "VENTANA_SIGUIENTE", "VENTANA_ANTERIOR", "ESCRITORIO_IZQUIERDA", "ESCRITORIO_DERECHA"), hecho);
    }
}
