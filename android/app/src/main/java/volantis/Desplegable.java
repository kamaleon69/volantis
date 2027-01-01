package volantis;

import android.content.Context;
import android.graphics.drawable.GradientDrawable;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

/** El menú pequeño que baja del engranaje, sin tapar la partida. Un toque fuera lo cierra. */
final class Desplegable extends FrameLayout {
    private final LinearLayout filas;
    private final Runnable alCerrar;

    Desplegable(Context c, Runnable alCerrar) {
        super(c);
        this.alCerrar = alCerrar;
        setOnClickListener(v -> cerrar());
        ScrollView s = new ScrollView(c);
        s.setVerticalScrollBarEnabled(false);
        GradientDrawable f = new GradientDrawable();
        f.setColor(0xF21C0A0B);
        f.setCornerRadius(Letra.dp(c, 16));
        s.setBackground(f);
        s.setClipToOutline(true);
        filas = new LinearLayout(c);
        filas.setOrientation(LinearLayout.VERTICAL);
        int v = Letra.dp(c, 8);
        filas.setPadding(0, v, 0, v);
        s.addView(filas);
        LayoutParams p = new LayoutParams(Letra.dp(c, 264), ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.TOP | Gravity.START);
        p.setMargins(Letra.dp(c, 12), Letra.dp(c, 12), 0, Letra.dp(c, 12));
        addView(s, p);
    }

    Desplegable rotulo(String texto) {
        TextView t = Letra.texto(getContext(), 14, 0xFFD0A98E);
        t.setText(texto);
        t.setPadding(Letra.dp(getContext(), 18), Letra.dp(getContext(), 8), Letra.dp(getContext(), 18), 0);
        filas.addView(t);
        return this;
    }

    Desplegable fila(String texto, boolean marcada, Runnable r) {
        TextView t = Letra.texto(getContext(), 18, Letra.CREMA);
        t.setText(texto);
        t.setGravity(Gravity.CENTER_VERTICAL);
        t.setMinHeight(Letra.dp(getContext(), 44));
        t.setPadding(Letra.dp(getContext(), 18), 0, Letra.dp(getContext(), 18), 0);
        t.setBackground(Hoja.fondo(getContext(), marcada));
        t.setFocusable(true);
        t.setSelected(marcada);
        t.setOnClickListener(v -> { cerrar(); r.run(); });
        filas.addView(t, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        return this;
    }

    void abrir(ViewGroup padre) {
        padre.addView(this, new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        for (int i = 0; i < filas.getChildCount(); i++) { View v = filas.getChildAt(i); if (v.isFocusable()) { v.requestFocus(); break; } }
    }

    void cerrar() {
        if (getParent() == null) return;
        ((ViewGroup) getParent()).removeView(this);
        alCerrar.run();
    }
}
