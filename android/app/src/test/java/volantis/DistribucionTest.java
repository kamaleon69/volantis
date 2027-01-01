package volantis;

import static com.limelight.binding.input.virtual_controller.VirtualControllerElement.*;
import static org.junit.Assert.*;

import org.junit.Test;

import java.util.Random;

public class DistribucionTest {
    private static final float[] ANCHOS = { 128, 156, 168 };

    private static void limpia(String que, Distribucion d, float ancho) {
        for (Distribucion.Pieza p : d.piezas) {
            float x = p.desdeIzquierda(ancho), r = p.d / 2;
            assertTrue(que + " fuera: " + p.id, x - r >= 0 && x + r <= ancho && p.y - r >= 0 && p.y + r <= 72);
            assertTrue(que + " tapa el engranaje: " + p.id, Math.hypot(x - 6, p.y - 66) >= r + 4.5 + .5);
            for (Distribucion.Pieza q : d.piezas)
                if (q.id > p.id) assertTrue(que + ": " + p.id + " pisa " + q.id + " a " + ancho, Math.hypot(q.desdeIzquierda(ancho) - x, q.y - p.y) >= r + q.d / 2 + .5);
        }
    }

    private static void espejo(String que, Distribucion d, int a, int b, float ancho) {
        Distribucion.Pieza p = d.de(a), q = d.de(b);
        assertEquals(que, p.desdeIzquierda(ancho), ancho - q.desdeIzquierda(ancho), .05);
        assertEquals(que, p.y, q.y, .05);
        assertEquals(que, p.d, q.d, .05);
    }

    @Test public void lasHechasNoSePisanEnNingunaPantalla() {
        for (String m : Distribucion.MODOS) for (float w : ANCHOS) limpia(m, Distribucion.hecha(m), w);
    }

    @Test public void equilibrarNoEstropeaLasHechas() {
        for (String m : Distribucion.MODOS) for (float w : ANCHOS) {
            Distribucion a = Distribucion.hecha(m), b = a.equilibrar(w);
            limpia(m, b, w);
            for (Distribucion.Pieza p : a.piezas)
                assertTrue(m + " mueve " + p.id, Math.hypot(p.desdeIzquierda(w) - b.de(p.id).desdeIzquierda(w), p.y - b.de(p.id).y) < 3.5);
        }
    }

    /** La de prueba de las capturas: el Clásico movido a mano sin cuidado. */
    static Distribucion torcida(String modo, long semilla, float cuanto, float ancho) {
        Distribucion d = Distribucion.hecha(modo);
        Random r = new Random(semilla);
        for (Distribucion.Pieza p : d.piezas) {
            p.d *= 1 + (r.nextFloat() - .5f) * .3f;
            p.poner(p.desdeIzquierda(ancho) + (r.nextFloat() - .5f) * 2 * cuanto, p.y + (r.nextFloat() - .5f) * 2 * cuanto, ancho);
        }
        return d;
    }

    @Test public void equilibrarOrdenaLoMovidoAMano() {
        for (String m : Distribucion.MODOS) for (float w : ANCHOS) for (int s = 0; s < 300; s++) {
            Distribucion d = torcida(m, s, 5, w).equilibrar(w);
            String que = m + " " + w + " " + s;
            limpia(que, d, w);
            espejo(que, d, EID_LB, EID_RB, w);
            espejo(que, d, EID_BACK, EID_START, w);
            if (d.de(EID_LT) != null) espejo(que, d, EID_LT, EID_RT, w);
            if (!m.equals(Distribucion.ACCION)) { // rombo exacto
                assertEquals(que, d.de(EID_A).desdeIzquierda(w), d.de(EID_Y).desdeIzquierda(w), .05);
                assertEquals(que, d.de(EID_X).y, d.de(EID_B).y, .05);
                assertEquals(que, d.de(EID_Y).y - d.de(EID_X).y, d.de(EID_B).desdeIzquierda(w) - d.de(EID_Y).desdeIzquierda(w), .05);
            }
        }
    }

    @Test public void equilibrarAguantaCualquierCosa() {
        int rendidas = 0;
        for (int s = 0; s < 500; s++) {
            Random r = new Random(s);
            Distribucion d = new Distribucion();
            for (int id : Distribucion.TODAS) if (r.nextInt(5) > 0) {
                Distribucion.Pieza p = new Distribucion.Pieza(id, 0, 0, 36, 8 + r.nextFloat() * 18);
                p.poner(r.nextFloat() * 156, r.nextFloat() * 72, 156);
                d.piezas.add(p);
            }
            Distribucion e = d.equilibrar(156);
            limpia("al azar " + s, e, 156);
            if (d.de(EID_A) != null && d.de(EID_DPAD) != null && e.de(EID_A).d == 11.5f && e.de(EID_DPAD).d == 29) rendidas++;
        }
        assertTrue("se rinde demasiado: " + rendidas, rendidas < 25);
    }

    @Test public void seGuardaYSeLee() {
        Distribucion d = Distribucion.hecha(Distribucion.ACCION);
        assertEquals(d.texto(), Distribucion.deTexto(d.texto()).texto());
        assertNull(Distribucion.deTexto("99,1,2,3,10;"));
        assertNull(Distribucion.deTexto("6,1,NaN,3,10;"));
        assertNull(Distribucion.deTexto("basura"));
    }
}
