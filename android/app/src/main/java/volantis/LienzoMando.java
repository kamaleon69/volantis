package volantis;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.view.View;

/** Una pantalla con su mando encima. */
class LienzoMando extends View {
    protected Distribucion mando = new Distribucion();
    /** Lo que se dibuja mientras los botones viajan a su sitio. */
    protected Distribucion enCamino;
    protected final DibujoMando dibujo;
    private final Paint rueda = new Paint(Paint.ANTI_ALIAS_FLAG);

    LienzoMando(Context c) {
        super(c);
        dibujo = new DibujoMando(c);
        rueda.setStyle(Paint.Style.STROKE);
        rueda.setColor(0x80F7E9D7);
    }

    void poner(Distribucion d) { mando = d; invalidate(); }

    protected float unidad() { return Distribucion.unidad(getWidth(), getHeight()); }
    protected float ancho() { return getWidth() / unidad(); }
    protected float px(Distribucion.Pieza p) { return p.desdeIzquierda(ancho()) * unidad(); }
    protected float py(Distribucion.Pieza p) { return getHeight() - p.y * unidad(); }

    @Override
    protected void onDraw(Canvas c) {
        float u = unidad();
        // El sitio del engranaje
        rueda.setStrokeWidth(u * .9f);
        c.drawCircle(Distribucion.RUEDA_X * u, getHeight() - Distribucion.RUEDA_Y * u, u * 1.9f, rueda);
        for (Distribucion.Pieza p : (enCamino != null ? enCamino : mando).piezas) dibujo.pieza(c, p.id, px(p), py(p), p.d / 2 * u);
    }
}
