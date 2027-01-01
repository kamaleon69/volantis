package volantis;

import static com.limelight.binding.input.virtual_controller.VirtualControllerElement.*;

import android.animation.ValueAnimator;
import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.content.res.ColorStateList;
import android.preference.PreferenceManager;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;

import com.limelight.R;

import java.util.ArrayDeque;
import java.util.Deque;

/** «A mi gusto»: se arrastran los botones por la pantalla real y «Equilibrar» lo deja todo en orden. */
final class EditorMando extends FrameLayout {
    private final SharedPreferences datos;
    private final Mesa mesa;
    private final LinearLayout barra;
    private final TextView cual, menos, mas, quitar, deshacer;
    private final Runnable alTerminar;
    private final Deque<String> antes = new ArrayDeque<>();
    private Hoja hoja;

    EditorMando(Context c, int fondo, Runnable alTerminar) {
        super(c);
        this.alTerminar = alTerminar;
        datos = PreferenceManager.getDefaultSharedPreferences(c);
        setBackgroundColor(fondo);
        setClickable(true);
        mesa = new Mesa(c);
        mesa.poner(Distribucion.propia(datos));
        addView(mesa);

        barra = new LinearLayout(c);
        barra.setOrientation(LinearLayout.VERTICAL);
        int m = Letra.dp(c, 8);
        barra.setPadding(m, m, m, m);
        GradientDrawable f = new GradientDrawable();
        f.setColor(0xF01C0A0B);
        f.setCornerRadius(Letra.dp(c, 16));
        barra.setBackground(f);
        barra.setClickable(true);
        addView(barra, new LayoutParams(Letra.dp(c, 276), ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.CENTER_HORIZONTAL | Gravity.TOP));
        ((LayoutParams) barra.getLayoutParams()).topMargin = Letra.dp(c, 8);

        barra.addView(boton(R.string.v_equilibrar, true, this::equilibrar), new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, Letra.dp(c, 48)));
        LinearLayout talla = fila();
        menos = boton(0, false, () -> crecer(-1));
        menos.setTextSize(26);
        menos.setText("−");
        menos.setContentDescription(c.getString(R.string.v_menor));
        mas = boton(0, false, () -> crecer(1));
        mas.setTextSize(26);
        mas.setText("+");
        mas.setContentDescription(c.getString(R.string.v_mayor));
        cual = Letra.texto(c, 15, Letra.SUAVE);
        cual.setGravity(Gravity.CENTER);
        cual.setMaxLines(2);
        quitar = boton(R.string.v_quitar, false, this::quitar);
        talla.addView(menos, peso(c, .8f));
        talla.addView(cual, peso(c, 1.7f));
        talla.addView(mas, peso(c, .8f));
        talla.addView(quitar, peso(c, 1.3f));
        LinearLayout fin = fila();
        deshacer = boton(R.string.v_deshacer, false, this::deshacer);
        fin.addView(boton(R.string.v_anadir_boton, false, this::anadir), peso(c, 1));
        fin.addView(deshacer, peso(c, 1.2f));
        fin.addView(boton(R.string.v_listo, false, this::terminar), peso(c, 1));
        elegir(null);
    }

    private LinearLayout fila() {
        LinearLayout l = new LinearLayout(getContext());
        l.setGravity(Gravity.CENTER_VERTICAL);
        barra.addView(l);
        return l;
    }

    private static LinearLayout.LayoutParams peso(Context c, float p) { return new LinearLayout.LayoutParams(0, Letra.dp(c, 48), p); }

    private TextView boton(int texto, boolean principal, Runnable r) {
        TextView t = Letra.texto(getContext(), 18, principal ? Letra.NOCHE : Letra.CREMA);
        if (principal) t.setFontVariationSettings("'wght' 600");
        if (texto != 0) t.setText(texto);
        t.setGravity(Gravity.CENTER);
        t.setMaxLines(1);
        GradientDrawable f = new GradientDrawable();
        f.setColor(principal ? Letra.BRASA : 0);
        f.setCornerRadius(Letra.dp(getContext(), 10));
        t.setBackground(new RippleDrawable(ColorStateList.valueOf(0x40F7E9D7), f, principal ? null : new android.graphics.drawable.ColorDrawable(-1)));
        t.setFocusable(true);
        t.setOnClickListener(v -> r.run());
        return t;
    }

    private static void activo(View v, boolean si) { v.setEnabled(si); v.setAlpha(si ? 1 : .35f); }

    private void elegir(Distribucion.Pieza p) {
        mesa.elegida = p;
        cual.setText(p == null ? getContext().getString(R.string.v_toca_uno) : nombre(getContext(), p.id));
        activo(menos, p != null && p.d > Distribucion.MINIMO);
        activo(mas, p != null && p.d < Distribucion.MAXIMO);
        activo(quitar, p != null);
        activo(deshacer, !antes.isEmpty());
        mesa.invalidate();
    }

    static String nombre(Context c, int id) {
        if (id == EID_LS) return c.getString(R.string.v_stick_i);
        if (id == EID_RS) return c.getString(R.string.v_stick_d);
        if (id == EID_DPAD) return c.getString(R.string.v_cruceta);
        return DibujoMando.rotulo(id, PreferenceManager.getDefaultSharedPreferences(c).getBoolean(Distribucion.XBOX, false));
    }

    private void apuntar() {
        antes.push(mesa.mando.texto());
        if (antes.size() > 50) antes.removeLast();
    }

    private void guardar() { datos.edit().putString(Distribucion.PROPIO, mesa.mando.texto()).putString(Distribucion.MODO, Distribucion.A_MI_GUSTO).apply(); }

    void equilibrar() {
        apuntar();
        mesa.llevar(mesa.mando.equilibrar(mesa.ancho()));
        guardar();
        elegir(null);
    }

    private void crecer(int cuanto) {
        Distribucion.Pieza p = mesa.elegida;
        if (p == null) return;
        apuntar();
        float w = mesa.ancho(), x = p.desdeIzquierda(w), y = p.y;
        p.d = Math.max(Distribucion.MINIMO, Math.min(Distribucion.MAXIMO, p.d + cuanto));
        p.poner(x, y, w);
        guardar();
        elegir(p);
    }

    private void quitar() {
        if (mesa.elegida == null) return;
        apuntar();
        mesa.mando.piezas.remove(mesa.elegida);
        guardar();
        elegir(null);
    }

    private void deshacer() {
        if (antes.isEmpty()) return;
        Distribucion d = Distribucion.deTexto(antes.pop());
        mesa.llevar(d != null ? d : new Distribucion());
        guardar();
        elegir(null);
    }

    private void anadir() {
        Hoja h = new Hoja(getContext(), getContext().getString(R.string.v_anadir_boton));
        boolean falta = false;
        for (int id : Distribucion.TODAS) {
            if (mesa.mando.de(id) != null) continue;
            falta = true;
            h.fila(nombre(getContext(), id), "", () -> {
                h.cerrar();
                apuntar();
                Distribucion.Pieza p = new Distribucion.Pieza(id, 0, 0, 24, id == EID_LS || id == EID_RS || id == EID_DPAD ? 25 : 12);
                mesa.mando.piezas.add(p);
                guardar();
                elegir(p);
            });
        }
        if (!falta) h.nota(getContext().getString(R.string.v_estan_todos));
        h.fila(getContext().getString(R.string.v_cancelar), "", h::cerrar);
        hoja = h.alCerrar(() -> hoja = null);
        h.abrir(this);
    }

    /** Atrás: cierra lo que haya encima, o termina. */
    void atras() { if (hoja != null) hoja.cerrar(); else terminar(); }

    private void terminar() {
        guardar();
        if (getParent() != null) ((ViewGroup) getParent()).removeView(this);
        alTerminar.run();
    }

    /** Donde se arrastran los botones. */
    private final class Mesa extends LienzoMando {
        Distribucion.Pieza elegida;
        private final Paint marca = new Paint(Paint.ANTI_ALIAS_FLAG);
        private float dx, dy, guiaX = -1, guiaY = -1, bajoX, bajoY;
        private boolean arrastra;
        private String alBajar;
        private ValueAnimator viaje;

        Mesa(Context c) { super(c); marca.setColor(Letra.BRASA); marca.setStyle(Paint.Style.STROKE); marca.setStrokeWidth(Letra.dp(c, 1.5f)); }

        /** Lleva cada botón a su sitio nuevo a la vista, para que se entienda qué ha cambiado. */
        void llevar(Distribucion fin) {
            if (viaje != null) viaje.end();
            elegida = null;
            Distribucion inicio = mando;
            if (!ValueAnimator.areAnimatorsEnabled() || getWidth() == 0) { poner(fin); return; }
            float w = ancho();
            viaje = ValueAnimator.ofFloat(0, 1).setDuration(320);
            viaje.setInterpolator(new android.view.animation.DecelerateInterpolator(2));
            viaje.addUpdateListener(v -> {
                float t = (float) v.getAnimatedValue();
                Distribucion d = fin.copia();
                for (Distribucion.Pieza p : d.piezas) {
                    Distribucion.Pieza a = inicio.de(p.id);
                    if (a == null || t >= 1) continue;
                    float x = p.desdeIzquierda(w);
                    p.d = a.d + (p.d - a.d) * t;
                    p.y = a.y + (p.y - a.y) * t;
                    p.lado = -1;
                    p.x = a.desdeIzquierda(w) + (x - a.desdeIzquierda(w)) * t;
                }
                enCamino = t < 1 ? d : null;
                invalidate();
            });
            mando = fin; // lo que se guarda ya es lo definitivo
            viaje.start();
        }

        @Override
        protected void onDraw(Canvas c) {
            super.onDraw(c);
            float u = unidad();
            if (guiaX >= 0) c.drawLine(guiaX * u, 0, guiaX * u, getHeight(), marca);
            if (guiaY >= 0) c.drawLine(0, getHeight() - guiaY * u, getWidth(), getHeight() - guiaY * u, marca);
            if (elegida != null) c.drawCircle(px(elegida), py(elegida), elegida.d / 2 * u + marca.getStrokeWidth() * 2, marca);
        }

        @Override
        public boolean onTouchEvent(MotionEvent e) {
            if (e.getActionIndex() != 0) return true;
            float u = unidad(), w = ancho(), x = e.getX() / u, y = (getHeight() - e.getY()) / u;
            switch (e.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    if (viaje != null) viaje.end();
                    Distribucion.Pieza p = null;
                    float mejor = 1.5f;
                    for (Distribucion.Pieza q : mando.piezas) {
                        float l = (float) Math.hypot(q.desdeIzquierda(w) - x, q.y - y) - q.d / 2;
                        if (l < mejor) { mejor = l; p = q; }
                    }
                    if (p == null && elegida == null) barra.setVisibility(barra.getVisibility() == VISIBLE ? INVISIBLE : VISIBLE);
                    elegir(p);
                    arrastra = false;
                    if (p != null) { dx = p.desdeIzquierda(w) - x; dy = p.y - y; bajoX = e.getX(); bajoY = e.getY(); alBajar = mando.texto(); }
                    return true;
                case MotionEvent.ACTION_MOVE:
                    if (elegida == null) return true;
                    if (!arrastra) {
                        if (Math.hypot(e.getX() - bajoX, e.getY() - bajoY) < Letra.dp(getContext(), 6)) return true;
                        arrastra = true;
                        antes.push(alBajar);
                        barra.setVisibility(INVISIBLE);
                    }
                    iman(x + dx, y + dy, w);
                    return true;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_CANCEL:
                    guiaX = guiaY = -1;
                    if (arrastra) { arrastra = false; barra.setVisibility(VISIBLE); guardar(); elegir(elegida); }
                    invalidate();
                    return true;
            }
            return true;
        }

        /** Se pega a la altura o a la vertical de otro botón, a su espejo y al centro, y enseña la línea. */
        private void iman(float x, float y, float w) {
            guiaX = guiaY = -1;
            float cx = 1.3f, cy = 1.3f, qx = x, qy = y;
            for (Distribucion.Pieza q : mando.piezas) {
                if (q == elegida) continue;
                float ox = q.desdeIzquierda(w);
                for (float v : new float[]{ ox, w - ox, w / 2 }) if (Math.abs(v - x) < cx) { cx = Math.abs(v - x); qx = guiaX = v; }
                if (Math.abs(q.y - y) < cy) { cy = Math.abs(q.y - y); qy = guiaY = q.y; }
            }
            elegida.poner(qx, qy, w);
            invalidate();
        }
    }
}
