package volantis;

import static com.limelight.binding.input.virtual_controller.VirtualControllerElement.*;

import android.content.SharedPreferences;

import java.util.ArrayList;
import java.util.Collections;
import java.util.Comparator;
import java.util.List;
import java.util.Locale;

/**
 * Dónde va cada botón del mando en pantalla. Todo son círculos. La medida es 1/72 del alto de la pantalla y cada
 * pieza cuenta desde su borde, así que una distribución sirve para cualquier móvil o tableta.
 */
public final class Distribucion {
    public static final String MODO = "mando_modo", PROPIO = "mando_propio", XBOX = "mando_xbox";
    static final String CLASICO = "clasico", ACCION = "accion", RETRO = "retro", A_MI_GUSTO = "propio";
    static final String[] MODOS = { CLASICO, ACCION, RETRO, A_MI_GUSTO };
    static final float ALTO = 72, MARGEN = 1.5f, HUECO = 1.2f, MINIMO = 7, MAXIMO = 42;
    /** El engranaje de la partida, arriba a la izquierda: «Equilibrar» le deja su sitio. */
    public static final float RUEDA_X = 6, RUEDA_Y = 66, RUEDA_D = 9;
    /** Todas las piezas que existen, en el orden en que se ofrecen para añadir. */
    static final int[] TODAS = { EID_LS, EID_RS, EID_DPAD, EID_A, EID_B, EID_X, EID_Y, EID_LB, EID_RB, EID_LT, EID_RT, EID_LSB, EID_RSB, EID_BACK, EID_START, EID_GDB };

    public static final class Pieza {
        public final int id;
        /** -1 cuenta desde la izquierda, 1 desde la derecha y 0 desde el centro. */
        int lado;
        float x, y, d;

        Pieza(int id, int lado, float x, float y, float d) { this.id = id; this.lado = lado; this.x = x; this.y = y; this.d = d; }
        Pieza copia() { return new Pieza(id, lado, x, y, d); }

        /** Centro en horizontal, desde la izquierda, en una pantalla de ese ancho. */
        public float desdeIzquierda(float ancho) { return lado < 0 ? x : lado > 0 ? ancho - x : ancho / 2 + x; }
        /** Centro en vertical, desde abajo. */
        public float desdeAbajo() { return y; }
        public float diametro() { return d; }

        void poner(float izquierda, float abajo, float ancho) {
            float r = d / 2;
            izquierda = Math.max(r + MARGEN, Math.min(ancho - r - MARGEN, izquierda));
            y = Math.max(r + MARGEN, Math.min(ALTO - r - MARGEN, abajo));
            lado = izquierda < ancho * .38f ? -1 : izquierda > ancho * .62f ? 1 : 0;
            x = lado < 0 ? izquierda : lado > 0 ? ancho - izquierda : izquierda - ancho / 2;
        }
    }

    public final List<Pieza> piezas = new ArrayList<>();

    /** Píxeles por unidad en una pantalla de ese tamaño. */
    public static float unidad(float ancho, float alto) { return Math.min(alto / ALTO, ancho / 128f); }

    Pieza de(int id) {
        for (Pieza p : piezas) if (p.id == id) return p;
        return null;
    }

    Distribucion copia() {
        Distribucion n = new Distribucion();
        for (Pieza p : piezas) n.piezas.add(p.copia());
        return n;
    }

    private void par(int izquierda, int derecha, float x, float y, float d) {
        piezas.add(new Pieza(izquierda, -1, x, y, d));
        piezas.add(new Pieza(derecha, 1, x, y, d));
    }

    /** Los cuatro botones en rombo, alrededor de un punto a x del borde derecho. */
    private void rombo(float x, float y, float radio, float d) {
        piezas.add(new Pieza(EID_Y, 1, x, y + radio, d));
        piezas.add(new Pieza(EID_B, 1, x - radio, y, d));
        piezas.add(new Pieza(EID_A, 1, x, y - radio, d));
        piezas.add(new Pieza(EID_X, 1, x + radio, y, d));
    }

    private void centro(float d) {
        piezas.add(new Pieza(EID_BACK, 0, -6, 7, d));
        piezas.add(new Pieza(EID_START, 0, 6, 7, d));
    }

    static Distribucion hecha(String modo) {
        Distribucion n = new Distribucion();
        switch (modo) {
            case ACCION: // sticks grandes abajo y todo lo demás en arco, a un dedo de distancia
                n.par(EID_LS, EID_RS, 21, 22, 32);
                n.par(EID_LT, EID_RT, 20, 62, 15);
                n.par(EID_LB, EID_RB, 37, 63, 12);
                arco(n, new int[]{ EID_B, EID_Y, EID_X, EID_A }, 21, 22, 24.5f, 92, 2, 11);
                n.piezas.add(new Pieza(EID_DPAD, -1, 45, 39, 22));
                n.par(EID_LSB, EID_RSB, 42, 11, 10);
                n.centro(10);
                break;
            case RETRO:
                n.piezas.add(new Pieza(EID_DPAD, -1, 23, 25, 34));
                n.rombo(23, 25, 12, 14);
                n.par(EID_LB, EID_RB, 23, 62, 14);
                n.centro(10);
                break;
            default: // como el mando de PlayStation: cruceta y botones fuera, sticks dentro
                n.piezas.add(new Pieza(EID_DPAD, -1, 20, 35, 29));
                n.rombo(20, 35, 10.5f, 11.5f);
                n.par(EID_LS, EID_RS, 42, 15, 23);
                n.par(EID_LT, EID_RT, 19, 64, 13);
                n.par(EID_LB, EID_RB, 34, 64, 13);
                n.par(EID_LSB, EID_RSB, 22, 9, 10);
                n.centro(10);
        }
        return n;
    }

    private static void arco(Distribucion n, int[] ids, float cx, float cy, float radio, float desde, float hasta, float d) {
        for (int i = 0; i < ids.length; i++) {
            double a = Math.toRadians(desde + (hasta - desde) * i / (ids.length - 1));
            n.piezas.add(new Pieza(ids[i], 1, cx + radio * (float) Math.cos(a), cy + radio * (float) Math.sin(a), d));
        }
    }

    // ---------- Guardar ----------

    String texto() {
        StringBuilder s = new StringBuilder();
        for (Pieza p : piezas) s.append(String.format(Locale.ROOT, "%d,%d,%.2f,%.2f,%.2f;", p.id, p.lado, p.x, p.y, p.d));
        return s.toString();
    }

    /** Lee lo guardado, o devuelve null si no se entiende. */
    static Distribucion deTexto(String s) {
        if (s == null || s.isEmpty()) return null;
        Distribucion n = new Distribucion();
        try {
            for (String t : s.split(";")) {
                String[] c = t.split(",");
                int id = Integer.parseInt(c[0]), lado = Integer.parseInt(c[1]);
                float x = Float.parseFloat(c[2]), y = Float.parseFloat(c[3]), d = Float.parseFloat(c[4]);
                boolean existe = false;
                for (int i : TODAS) existe |= i == id;
                if (!existe || n.de(id) != null || Math.abs(lado) > 1 || !(Math.abs(x) < 400) || !(y >= 0 && y <= ALTO) || !(d >= MINIMO && d <= MAXIMO)) return null;
                n.piezas.add(new Pieza(id, lado, x, y, d));
            }
        } catch (RuntimeException e) { return null; }
        return n;
    }

    static String modo(SharedPreferences p) {
        String m = p.getString(MODO, CLASICO);
        for (String x : MODOS) if (x.equals(m)) return m;
        return CLASICO;
    }

    static Distribucion propia(SharedPreferences p) {
        Distribucion n = deTexto(p.getString(PROPIO, null));
        return n != null ? n : hecha(CLASICO);
    }

    /** La que toca usar ahora. */
    public static Distribucion actual(SharedPreferences p) {
        String m = modo(p);
        return m.equals(A_MI_GUSTO) ? propia(p) : hecha(m);
    }

    // ---------- Equilibrar ----------

    /** Piezas que se mueven juntas. Las coordenadas van en espejo: x cuenta desde el borde de su propio lado. */
    private static final class Bloque {
        float x, y;
        final List<float[]> circulos = new ArrayList<>(); // dx, dy, radio
        final List<Pieza> dueñas = new ArrayList<>();
        boolean derecha;
        boolean fijo;
        Bloque gemelo; // su pareja del otro lado, que se mueve igual
        void meter(Pieza p, float dx, float dy) { circulos.add(new float[]{ dx, dy, p.d / 2 }); dueñas.add(p); }
    }

    private static final int[][] TALLAS = { { EID_A, EID_B, EID_X, EID_Y }, { EID_LS, EID_RS }, { EID_LT, EID_RT }, { EID_LB, EID_RB }, { EID_LSB, EID_RSB }, { EID_BACK, EID_START } };
    private static final int[][] PAREJAS = { { EID_LT, EID_RT }, { EID_LB, EID_RB }, { EID_LSB, EID_RSB }, { EID_BACK, EID_START } };

    /**
     * La misma idea de mando, ordenada: los botones iguales miden lo mismo, los cuatro de acción forman un rombo o un
     * arco exacto, cada lado es el espejo del otro, lo que casi está alineado se alinea y nada se pisa.
     */
    Distribucion equilibrar(float ancho) {
        Distribucion n = copia();
        for (int[] talla : TALLAS) {
            float suma = 0; int cuantas = 0;
            for (int id : talla) { Pieza p = n.de(id); if (p != null) { suma += p.d; cuantas++; } }
            for (int id : talla) { Pieza p = n.de(id); if (p != null) p.d = Math.round(suma / cuantas * 2) / 2f; }
        }
        for (int intento = 0; intento < 40; intento++) {
            List<Bloque> b = n.bloques(ancho);
            if (colocar(b, ancho)) return n;
            for (Pieza p : n.piezas) p.d = Math.max(MINIMO, p.d * .95f); // no cabe todo: se encoge por igual
        }
        // Un montón sin orden posible: cada botón vuelve a su sitio del Clásico
        Distribucion clasico = hecha(CLASICO), m = new Distribucion();
        clasico.piezas.add(new Pieza(EID_GDB, 0, 0, 20, 10));
        for (Pieza p : piezas) m.piezas.add(clasico.de(p.id).copia());
        return m;
    }

    private List<Bloque> bloques(float ancho) {
        List<Bloque> todos = new ArrayList<>();
        List<Pieza> sueltas = new ArrayList<>(piezas);
        Pieza a = de(EID_A), b = de(EID_B), x = de(EID_X), y = de(EID_Y);
        if (a != null && b != null && x != null && y != null) {
            float ax = a.desdeIzquierda(ancho), bx = b.desdeIzquierda(ancho), xx = x.desdeIzquierda(ancho), yx = y.desdeIzquierda(ancho);
            float mx = (ax + bx + xx + yx) / 4, my = (a.y + b.y + x.y + y.y) / 4;
            float radio = (lejos(ax - mx, a.y - my) + lejos(bx - mx, b.y - my) + lejos(xx - mx, x.y - my) + lejos(yx - mx, y.y - my)) / 4;
            Bloque g = new Bloque();
            g.derecha = mx > ancho / 2;
            float s = g.derecha ? -1 : 1; // en espejo, la derecha de la pantalla queda hacia el borde
            Pieza stick = masCerca(mx, my, ancho);
            boolean rombo = y.y > Math.max(x.y, b.y) && a.y < Math.min(x.y, b.y) && bx > Math.max(ax, yx) && xx < Math.min(ax, yx);
            if (rombo || stick == null) {
                radio = Math.max(a.d * .85f, Math.min(a.d * 1.15f, radio));
                g.x = g.derecha ? ancho - mx : mx; g.y = my;
                g.meter(y, 0, radio); g.meter(a, 0, -radio); g.meter(b, radio * s, 0); g.meter(x, -radio * s, 0);
            } else { // alrededor de un stick: a la misma distancia de él y con la misma separación
                float sx = stick.desdeIzquierda(ancho), sy = stick.y;
                List<Pieza> orden = new ArrayList<>(List.of(a, b, x, y));
                float[] ang = new float[17];
                float giro = (float) Math.atan2(my - sy, (mx - sx) * s); // para no partir el arco en ±180°
                radio = 0;
                for (Pieza p : orden) {
                    float dx = (p.desdeIzquierda(ancho) - sx) * s, dy = p.y - sy;
                    radio += lejos(dx, dy) / 4;
                    ang[p.id] = (float) Math.IEEEremainder(Math.atan2(dy, dx) - giro, 2 * Math.PI);
                }
                Collections.sort(orden, Comparator.comparingDouble(p -> ang[p.id]));
                radio = Math.max((stick.d + a.d) / 2 + HUECO + .1f, radio);
                float desde = ang[orden.get(0).id], hasta = ang[orden.get(3).id];
                float paso = Math.max((hasta - desde) / 3, 2 * (float) Math.asin(Math.min(1, (a.d + HUECO + .1f) / 2 / radio)));
                float medio = (desde + hasta) / 2 + giro;
                g.x = g.derecha ? ancho - sx : sx; g.y = sy;
                g.meter(stick, 0, 0);
                for (int i = 0; i < 4; i++) {
                    double t = medio + (i - 1.5) * paso;
                    g.meter(orden.get(i), radio * (float) Math.cos(t), radio * (float) Math.sin(t));
                }
            }
            sueltas.removeAll(g.dueñas);
            todos.add(g);
        }
        for (Pieza p : sueltas) {
            Bloque g = new Bloque();
            float iz = p.desdeIzquierda(ancho);
            g.derecha = iz > ancho / 2;
            g.x = g.derecha ? ancho - iz : iz; g.y = p.y;
            g.meter(p, 0, 0);
            todos.add(g);
        }
        return todos;
    }

    /** El stick que tienen al lado, si son de verdad un arco alrededor de él. */
    private Pieza masCerca(float mx, float my, float ancho) {
        Pieza mejor = null;
        for (int id : new int[]{ EID_LS, EID_RS }) {
            Pieza p = de(id);
            if (p == null) continue;
            float l = lejos(p.desdeIzquierda(ancho) - mx, p.y - my);
            if (l < p.d * .95f && (mejor == null || l < lejos(mejor.desdeIzquierda(ancho) - mx, mejor.y - my))) mejor = p;
        }
        return mejor;
    }

    private static float lejos(float x, float y) { return (float) Math.hypot(x, y); }

    private static Bloque bloqueDe(List<Bloque> l, int id) {
        for (Bloque b : l) for (Pieza p : b.dueñas) if (p.id == id) return b;
        return null;
    }

    /** Empareja, alinea y separa. Devuelve false si no ha cabido. */
    private static boolean colocar(List<Bloque> b, float ancho) {
        for (int[] p : PAREJAS) {
            Bloque u = bloqueDe(b, p[0]), v = bloqueDe(b, p[1]);
            if (u != null && v != null && u.derecha != v.derecha) unir(u, v);
        }
        while (true) { // los demás, con el que tengan más enfrente
            Bloque mu = null, mv = null;
            float mejor = 26;
            for (Bloque u : b) for (Bloque v : b) {
                if (u.derecha || !v.derecha || u.gemelo != null || v.gemelo != null || pequeño(u) != pequeño(v)) continue;
                float l = lejos(u.x - v.x, u.y - v.y);
                if (l < mejor) { mejor = l; mu = u; mv = v; }
            }
            if (mu == null) break;
            unir(mu, mv);
        }
        List<Bloque> uno = new ArrayList<>(); // de cada pareja, solo uno: el otro lo copia
        for (Bloque g : b) if (g.gemelo == null || !g.derecha) uno.add(g);
        for (Bloque g : uno) if (g.gemelo == null && g.dueñas.get(0).id == EID_GDB && ancho / 2 - g.x < 8) g.x = ancho / 2;
        alinear(uno, true);
        alinear(uno, false);

        Bloque rueda = new Bloque();
        rueda.x = RUEDA_X; rueda.y = RUEDA_Y; rueda.fijo = true;
        rueda.circulos.add(new float[]{ 0, 0, RUEDA_D / 2 });
        uno.add(rueda);

        boolean bien = false;
        for (int vuelta = 0; vuelta < 400 && !bien; vuelta++) {
            bien = true;
            for (Bloque g : uno) encajar(g, ancho);
            for (int i = 0; i < uno.size(); i++) for (int j = i + 1; j < uno.size(); j++) bien &= separar(uno.get(i), uno.get(j), ancho);
        }
        for (Bloque g : uno) encajar(g, ancho);
        for (int i = 0; i < uno.size() && bien; i++) for (int j = i + 1; j < uno.size(); j++) bien &= pisan(uno.get(i), uno.get(j), ancho) == null;
        for (Bloque g : uno) { if (g.fijo) continue; escribir(g, ancho); if (g.gemelo != null) { g.gemelo.x = g.x; g.gemelo.y = g.y; escribir(g.gemelo, ancho); } }
        return bien;
    }

    private static boolean pequeño(Bloque b) { return b.dueñas.size() == 1 && b.dueñas.get(0).d < 17; }

    private static void unir(Bloque u, Bloque v) {
        u.gemelo = v; v.gemelo = u;
        u.x = v.x = (u.x + v.x) / 2;
        u.y = v.y = (u.y + v.y) / 2;
    }

    /** Los centros que casi coinciden en un eje pasan a coincidir. */
    private static void alinear(List<Bloque> l, boolean enY) {
        List<Bloque> o = new ArrayList<>(l);
        Collections.sort(o, Comparator.comparingDouble(g -> enY ? g.y : g.x));
        for (int i = 0; i < o.size(); ) {
            int j = i;
            float suma = 0, primero = enY ? o.get(i).y : o.get(i).x;
            while (j < o.size() && (enY ? o.get(j).y : o.get(j).x) - primero <= 4) { suma += enY ? o.get(j).y : o.get(j).x; j++; }
            for (int k = i; k < j; k++) if (enY) o.get(k).y = suma / (j - i); else o.get(k).x = suma / (j - i);
            i = j;
        }
    }

    /** Los círculos del bloque y los de su pareja: dx, dy, radio y 1 si están en la derecha. */
    private static List<float[]> circulos(Bloque b) {
        List<float[]> t = new ArrayList<>();
        for (float[] c : b.circulos) t.add(new float[]{ c[0], c[1], c[2], b.derecha ? 1 : 0 });
        if (b.gemelo != null) for (float[] c : b.gemelo.circulos) t.add(new float[]{ c[0], c[1], c[2], b.gemelo.derecha ? 1 : 0 });
        return t;
    }

    private static void encajar(Bloque b, float ancho) {
        if (b.fijo) return;
        float iz = 999, de = 999, ab = 999, ar = 999;
        for (float[] c : circulos(b)) {
            iz = Math.min(iz, b.x + c[0] - c[2] - MARGEN);
            de = Math.min(de, (b.gemelo != null ? ancho / 2 - HUECO / 2 : ancho - MARGEN) - b.x - c[0] - c[2]);
            ab = Math.min(ab, b.y + c[1] - c[2] - MARGEN);
            ar = Math.min(ar, ALTO - MARGEN - b.y - c[1] - c[2]);
        }
        if (de < 0) b.x += de;
        if (iz < 0) b.x -= iz;
        if (ar < 0) b.y += ar;
        if (ab < 0) b.y -= ab;
    }

    /** El choque más grande entre dos bloques: dx, dy de sus centros, cuánto se pisan, qué distancia necesitan y si están en lados distintos. */
    private static float[] pisan(Bloque u, Bloque v, float ancho) {
        float[] peor = null;
        for (float[] c : circulos(u)) for (float[] e : circulos(v)) {
            boolean cruzados = c[3] != e[3];
            float ux = u.x + c[0], vx = v.x + e[0], dx = cruzados ? ancho - ux - vx : vx - ux, dy = v.y + e[1] - u.y - c[1];
            float falta = c[2] + e[2] + HUECO - lejos(dx, dy);
            if (falta > .02f && (peor == null || falta > peor[2])) peor = new float[]{ dx, dy, falta, c[2] + e[2] + HUECO, cruzados ? 1 : 0 };
        }
        return peor;
    }

    /** Los aparta por el eje en el que ya están más lejos, para no perder la alineación en el otro. */
    private static boolean separar(Bloque u, Bloque v, float ancho) {
        float[] p = pisan(u, v, ancho);
        if (p == null) return true;
        boolean enX = Math.abs(p[0]) >= Math.abs(p[1]);
        float otro = enX ? p[1] : p[0], este = enX ? p[0] : p[1];
        float mueve = ((float) Math.sqrt(Math.max(0, p[3] * p[3] - otro * otro)) - Math.abs(este)) / 2 + .02f;
        if (este < 0) mueve = -mueve;
        if (u.fijo || v.fijo) { // solo se aparta el otro
            Bloque m = u.fijo ? v : u;
            if (v.fijo) mueve = -mueve;
            if (enX) m.x += p[4] == 1 ? -2 * Math.abs(mueve) : 2 * mueve; else m.y += 2 * mueve;
            return false;
        }
        if (enX) { u.x -= mueve; v.x += p[4] == 1 ? -mueve : mueve; } else { u.y -= mueve; v.y += mueve; }
        return false;
    }

    private static void escribir(Bloque b, float ancho) {
        for (int i = 0; i < b.dueñas.size(); i++) {
            float x = b.x + b.circulos.get(i)[0];
            b.dueñas.get(i).poner(b.derecha ? ancho - x : x, b.y + b.circulos.get(i)[1], ancho);
        }
    }
}
