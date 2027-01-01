package volantis;

import android.content.Context;
import android.graphics.Bitmap;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;

import java.util.List;

/** La fila de arcos. El elegido se queda a la izquierda, junto al título. */
final class FilaArcos extends HorizontalScrollView {
    /** Una opción de la pantalla principal. */
    record Opcion(String clave, String titulo, String detalle, Bitmap dibujo, Runnable accion) {}

    interface AlMover { void mover(float posicion); }

    private final LinearLayout fila;
    private final AlMover alMover;
    private final int margen, hueco;
    private int ancho, alto;
    private List<Opcion> opciones = List.of();
    private boolean lanzado;

    FilaArcos(Context c, AlMover alMover) {
        super(c);
        this.alMover = alMover;
        margen = Letra.dp(c, 28);
        hueco = Letra.dp(c, 18);
        fila = new LinearLayout(c);
        fila.setClipChildren(false);
        fila.setClipToPadding(false);
        addView(fila);
        setClipChildren(false);
        setClipToPadding(false);
        setHorizontalScrollBarEnabled(false);
        setOverScrollMode(OVER_SCROLL_NEVER);
        setFocusable(true);
        setDefaultFocusHighlightEnabled(false);
    }

    void medidas(int ancho, int alto) { this.ancho = ancho; this.alto = alto; }

    void poner(List<Opcion> nuevas, int colorLinea, int elegida) {
        opciones = nuevas;
        fila.removeAllViews();
        // Sitio para que crezca el elegido, y a la derecha para que el último también llegue a su lugar.
        int crece = Math.round(alto * .16f);
        fila.setPadding(margen + Math.round(ancho * .08f), crece, Math.max(margen, pantalla() - margen - ancho), 0);
        for (int i = 0; i < nuevas.size(); i++) {
            Opcion o = nuevas.get(i);
            ArcoView a = new ArcoView(getContext(), colorLinea);
            a.dibujo(o.dibujo());
            a.setContentDescription(o.titulo() + ". " + o.detalle());
            a.setFocusable(false);
            a.setOnClickListener(v -> o.accion().run());
            LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(ancho, alto);
            if (i > 0) p.leftMargin = hueco;
            fila.addView(a, p);
        }
        int meta = Math.max(0, Math.min(elegida, nuevas.size() - 1));
        pintar(meta);
        post(() -> { scrollTo(meta * paso(), 0); pintar(posicion()); });
    }

    void dibujo(String clave, Bitmap b) {
        for (int i = 0; i < opciones.size(); i++)
            if (opciones.get(i).clave().equals(clave)) ((ArcoView) fila.getChildAt(i)).dibujo(b);
    }

    int elegida() { return Math.max(0, Math.min(Math.round(posicion()), opciones.size() - 1)); }

    private int pantalla() { return getResources().getDisplayMetrics().widthPixels; }
    private int paso() { return ancho + hueco; }
    private float posicion() { return paso() == 0 ? 0 : getScrollX() / (float) paso(); }

    private void irA(int i) {
        smoothScrollTo(Math.max(0, Math.min(i, opciones.size() - 1)) * paso(), 0);
    }

    private void pintar(float f) {
        for (int i = 0; i < fila.getChildCount(); i++) ((ArcoView) fila.getChildAt(i)).foco(Math.max(0, 1 - Math.abs(i - f)));
        alMover.mover(f);
    }

    @Override
    protected void onScrollChanged(int x, int y, int ax, int ay) {
        super.onScrollChanged(x, y, ax, ay);
        pintar(posicion());
    }

    @Override
    public void fling(int velocidad) {
        lanzado = true;
        float salto = velocidad / (paso() * 5f);
        int meta = Math.round(posicion() + salto);
        if (meta == elegida() && Math.abs(velocidad) > paso()) meta += velocidad > 0 ? 1 : -1;
        irA(meta);
    }

    @Override
    public boolean onTouchEvent(MotionEvent e) {
        lanzado = false;
        boolean r = super.onTouchEvent(e);
        int a = e.getActionMasked();
        if ((a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_CANCEL) && !lanzado) irA(elegida());
        return r;
    }

    @Override
    public boolean onKeyDown(int tecla, KeyEvent e) {
        switch (tecla) {
            case KeyEvent.KEYCODE_DPAD_LEFT: irA(elegida() - 1); return true;
            case KeyEvent.KEYCODE_DPAD_RIGHT: irA(elegida() + 1); return true;
            case KeyEvent.KEYCODE_DPAD_CENTER: case KeyEvent.KEYCODE_ENTER: case KeyEvent.KEYCODE_BUTTON_A:
                if (e.getRepeatCount() == 0 && !opciones.isEmpty()) opciones.get(elegida()).accion().run();
                return true;
            default: return super.onKeyDown(tecla, e);
        }
    }
}
