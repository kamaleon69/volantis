package volantis;

import android.content.Context;
import android.graphics.Color;
import android.graphics.drawable.ColorDrawable;
import android.graphics.drawable.RippleDrawable;
import android.content.res.ColorStateList;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

/** Un menú a pantalla completa: título y filas. Lo usan la pantalla principal y la partida. */
final class Hoja extends FrameLayout {
    private final LinearLayout filas;
    private Runnable alCerrar = () -> {};

    Hoja(Context c, String titulo) {
        super(c);
        setBackgroundColor(0xFF0A0304);
        setClickable(true);
        ScrollView s = new ScrollView(c);
        s.setVerticalScrollBarEnabled(false);
        filas = new LinearLayout(c);
        filas.setOrientation(LinearLayout.VERTICAL);
        int m = Letra.dp(c, 28);
        filas.setPadding(m, Letra.dp(c, 30), m, m);
        LayoutParams p = new LayoutParams(Math.min(Letra.dp(c, 560), c.getResources().getDisplayMetrics().widthPixels), ViewGroup.LayoutParams.WRAP_CONTENT);
        s.addView(filas, p);
        addView(s);
        TextView t = Letra.titulo(c, 44);
        t.setText(titulo);
        t.setAccessibilityHeading(true);
        t.setPadding(0, 0, 0, Letra.dp(c, 16));
        filas.addView(t);
        setOnApplyWindowInsetsListener((v, i) -> {
            v.setPadding(i.getSystemWindowInsetLeft(), i.getSystemWindowInsetTop(), i.getSystemWindowInsetRight(), i.getSystemWindowInsetBottom());
            return i;
        });
    }

    Hoja alCerrar(Runnable r) { alCerrar = r; return this; }

    /** Texto suelto, sin acción. */
    Hoja nota(String texto) {
        TextView t = Letra.texto(getContext(), 18, Letra.SUAVE);
        t.setText(texto);
        t.setPadding(0, Letra.dp(getContext(), 4), 0, Letra.dp(getContext(), 12));
        filas.addView(t);
        return this;
    }

    /** Un código para copiar a mano en el otro aparato. */
    Hoja codigo(String digitos) {
        TextView t = Letra.titulo(getContext(), 84);
        t.setLetterSpacing(.12f);
        t.setText(digitos);
        t.setContentDescription(String.join(" ", digitos.split("")));
        filas.addView(t);
        return this;
    }

    static RippleDrawable fondo(Context c, boolean marcada) { return new RippleDrawable(ColorStateList.valueOf(0x40F0662F), marcada ? new Filo(c) : null, new ColorDrawable(Color.WHITE)); }

    Hoja fila(String titulo, String detalle, Runnable accion) { return fila(titulo, detalle, false, accion); }

    Hoja fila(String titulo, String detalle, boolean marcada, Runnable accion) {
        Context c = getContext();
        LinearLayout f = new LinearLayout(c);
        f.setOrientation(LinearLayout.VERTICAL);
        f.setGravity(Gravity.CENTER_VERTICAL);
        int v = Letra.dp(c, 12);
        f.setPadding(Letra.dp(c, marcada ? 14 : 0), v, 0, v);
        f.setMinimumHeight(Letra.dp(c, 60));
        f.setBackground(fondo(c, marcada));
        TextView t = Letra.titulo(c, 25);
        t.setLetterSpacing(-.01f);
        t.setText(titulo);
        f.addView(t);
        if (detalle != null && !detalle.isEmpty()) {
            TextView d = Letra.texto(c, 17, Letra.SUAVE);
            d.setText(detalle);
            f.addView(d);
        }
        f.setFocusable(true);
        f.setSelected(marcada);
        f.setOnClickListener(x -> accion.run());
        filas.addView(f, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        return this;
    }

    void abrir(ViewGroup padre) {
        padre.addView(this, new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        WindowInsets i = padre.getRootWindowInsets();
        if (i != null) dispatchApplyWindowInsets(i);
        for (int k = 0; k < filas.getChildCount(); k++) {
            View v = filas.getChildAt(k);
            if (v.isFocusable()) { v.requestFocus(); break; }
        }
    }

    void cerrar() {
        if (getParent() == null) return;
        ((ViewGroup) getParent()).removeView(this);
        alCerrar.run();
    }

    /** La raya de brasa de la fila elegida. */
    private static final class Filo extends ColorDrawable {
        private final int ancho;
        Filo(Context c) { super(Letra.BRASA); ancho = Letra.dp(c, 3); }
        @Override public void setBounds(int l, int t, int r, int b) { super.setBounds(l, t, l + ancho, b); }
    }
}
