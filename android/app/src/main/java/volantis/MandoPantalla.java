package volantis;

import android.app.Activity;
import android.content.SharedPreferences;
import android.content.res.Configuration;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.LinearGradient;
import android.graphics.Outline;
import android.graphics.Paint;
import android.graphics.Shader;
import android.graphics.drawable.ColorDrawable;
import android.os.Build;
import android.os.Bundle;
import android.preference.PreferenceManager;
import android.util.DisplayMetrics;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.ViewOutlineProvider;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import com.limelight.R;

/** Elegir el mando en pantalla: a un lado las configuraciones y al otro cómo queda. */
public final class MandoPantalla extends Activity {
    static final int[] NOMBRES = { R.string.v_clasico, R.string.v_accion, R.string.v_retro, R.string.v_a_mi_gusto };
    private static final int[] DETALLES = { R.string.v_clasico_d, R.string.v_accion_d, R.string.v_retro_d, R.string.v_a_mi_gusto_d };

    private SharedPreferences datos;
    private FrameLayout raiz;
    private EditorMando editor;

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        datos = PreferenceManager.getDefaultSharedPreferences(this);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) getWindow().getAttributes().layoutInDisplayCutoutMode = android.view.WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU)
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(0, this::atras);
        montar();
    }

    @Override
    public void onWindowFocusChanged(boolean si) {
        super.onWindowFocusChanged(si);
        // A pantalla completa, como en la partida: así el editor mide lo mismo
        if (si) getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
    }

    @Override public void onConfigurationChanged(Configuration c) { super.onConfigurationChanged(c); if (editor == null) montar(); }
    @Override public void onBackPressed() { atras(); }
    private void atras() { if (editor != null) editor.atras(); else finish(); }

    void montar() {
        boolean alto = getResources().getConfiguration().screenHeightDp > getResources().getConfiguration().screenWidthDp;
        String modo = Distribucion.modo(datos);
        boolean mostrar = datos.getBoolean("checkbox_show_onscreen_controls", false), xbox = datos.getBoolean(Distribucion.XBOX, false);

        raiz = new FrameLayout(this);
        raiz.setBackgroundColor(Letra.NOCHE);
        LinearLayout partes = new LinearLayout(this);
        partes.setOrientation(alto ? LinearLayout.VERTICAL : LinearLayout.HORIZONTAL);
        int m = Letra.dp(this, 24);
        partes.setPadding(Letra.dp(this, 40), m, Letra.dp(this, 32), m);
        raiz.addView(partes);

        ScrollView s = new ScrollView(this);
        s.setVerticalScrollBarEnabled(false);
        LinearLayout lista = new LinearLayout(this);
        lista.setOrientation(LinearLayout.VERTICAL);
        s.addView(lista);
        TextView t = Letra.titulo(this, 34);
        t.setText(R.string.v_mando_pantalla);
        t.setAccessibilityHeading(true);
        t.setPadding(0, 0, 0, Letra.dp(this, 10));
        lista.addView(t);
        for (int i = 0; i < Distribucion.MODOS.length; i++) {
            String x = Distribucion.MODOS[i];
            lista.addView(opcion(getString(NOMBRES[i]), getString(DETALLES[i]), x.equals(modo), () -> elegir(x)));
        }

        LinearLayout derecha = new LinearLayout(this);
        derecha.setOrientation(LinearLayout.VERTICAL);
        derecha.setGravity(Gravity.CENTER);
        derecha.addView(new Vista(this, Distribucion.actual(datos)), new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        LinearLayout pie = new LinearLayout(this);
        pie.setPadding(0, Letra.dp(this, 6), 0, 0);
        if (modo.equals(Distribucion.A_MI_GUSTO)) pie(pie, accion(getString(R.string.v_editar), Letra.BRASA, this::editar));
        pie(pie, accion(getString(mostrar ? R.string.v_se_ve : R.string.v_no_se_ve), Letra.CREMA, () -> { datos.edit().putBoolean("checkbox_show_onscreen_controls", !mostrar).apply(); montar(); }));
        pie(pie, accion(getString(xbox ? R.string.v_botones_xbox : R.string.v_botones_ps), Letra.CREMA, () -> { datos.edit().putBoolean(Distribucion.XBOX, !xbox).apply(); montar(); }));
        derecha.addView(pie);

        if (alto) {
            partes.addView(derecha);
            partes.addView(s, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1));
        } else {
            partes.addView(s, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.MATCH_PARENT, 4));
            LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.MATCH_PARENT, 6);
            p.leftMargin = m;
            partes.addView(derecha, p);
        }
        setContentView(raiz);
    }

    /** Cada acción ocupa según lo que mide su texto, para que quepan las tres. */
    private static void pie(LinearLayout l, View v) { l.addView(v, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT, 1)); }

    private void elegir(String modo) {
        empezarPropio(datos, modo);
        datos.edit().putString(Distribucion.MODO, modo).apply();
        montar();
    }

    /** La primera vez, «A mi gusto» parte de la configuración que se estaba usando. */
    static void empezarPropio(SharedPreferences p, String modo) {
        if (modo.equals(Distribucion.A_MI_GUSTO) && !p.contains(Distribucion.PROPIO))
            p.edit().putString(Distribucion.PROPIO, Distribucion.actual(p).texto()).apply();
    }

    void editar() {
        editor = new EditorMando(this, Letra.NOCHE, () -> { editor = null; montar(); });
        raiz.addView(editor);
    }

    EditorMando editor() { return editor; }

    private View opcion(String nombre, String detalle, boolean elegida, Runnable r) {
        LinearLayout f = new LinearLayout(this);
        f.setOrientation(LinearLayout.VERTICAL);
        f.setGravity(Gravity.CENTER_VERTICAL);
        int v = Letra.dp(this, 5);
        f.setPadding(Letra.dp(this, 16), v, 0, v);
        f.setMinimumHeight(Letra.dp(this, 48));
        f.setBackground(Hoja.fondo(this, elegida));
        TextView t = Letra.titulo(this, elegida ? 30 : 23);
        if (!elegida) t.setTextColor(0xFFD0A98E);
        t.setText(nombre);
        f.addView(t);
        if (elegida) {
            TextView d = Letra.texto(this, 16, Letra.SUAVE);
            d.setText(detalle);
            f.addView(d);
        }
        f.setFocusable(true);
        f.setSelected(elegida);
        f.setOnClickListener(x -> r.run());
        return f;
    }

    private View accion(String texto, int color, Runnable r) {
        TextView t = Letra.texto(this, 17, color);
        t.setText(texto);
        t.setGravity(Gravity.CENTER);
        t.setMinHeight(Letra.dp(this, 48));
        t.setBackground(Hoja.fondo(this, false));
        t.setFocusable(true);
        t.setOnClickListener(x -> r.run());
        return t;
    }

    /** El móvil tumbado, con un grabado en lugar del juego. */
    private static final class Vista extends FrameLayout {
        private final float forma;

        Vista(Activity a, Distribucion d) {
            super(a);
            DisplayMetrics real = new DisplayMetrics();
            a.getWindowManager().getDefaultDisplay().getRealMetrics(real);
            forma = Math.max(real.widthPixels, real.heightPixels) / (float) Math.min(real.widthPixels, real.heightPixels);
            ImageView juego = new ImageView(a);
            juego.setImageResource(R.drawable.fondo_fuego);
            juego.setScaleType(ImageView.ScaleType.CENTER_CROP);
            juego.setColorFilter(0x66000000);
            addView(juego);
            LienzoMando l = new LienzoMando(a);
            l.poner(d);
            l.setContentDescription(a.getString(R.string.v_vista_previa));
            addView(l);
            int r = Letra.dp(a, 14);
            setOutlineProvider(new ViewOutlineProvider() { @Override public void getOutline(View v, Outline o) { o.setRoundRect(0, 0, v.getWidth(), v.getHeight(), r); } });
            setClipToOutline(true);
            android.graphics.drawable.GradientDrawable borde = new android.graphics.drawable.GradientDrawable();
            borde.setCornerRadius(r);
            borde.setStroke(Letra.dp(a, 1.5f), 0xB0F7E9D7);
            setForeground(borde);
        }

        @Override
        protected void onMeasure(int w, int h) {
            int an = MeasureSpec.getSize(w);
            super.onMeasure(MeasureSpec.makeMeasureSpec(an, MeasureSpec.EXACTLY), MeasureSpec.makeMeasureSpec(Math.round(an / forma), MeasureSpec.EXACTLY));
        }
    }
}
