package volantis;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapShader;
import android.graphics.Canvas;
import android.graphics.ColorMatrix;
import android.graphics.ColorMatrixColorFilter;
import android.graphics.Matrix;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Shader;
import android.view.View;

/** Un arco de la muralla con su dibujo o la portada de un juego. */
final class ArcoView extends View {
    private final Paint relleno = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Paint linea = new Paint();
    private final Path forma = new Path();
    private final int alturaLinea;
    private Bitmap dibujo;
    private float foco = -1;

    ArcoView(Context c, int colorLinea) {
        super(c);
        linea.setColor(colorLinea);
        alturaLinea = Letra.dp(c, 10);
    }

    void dibujo(Bitmap b) {
        dibujo = b;
        encajar();
        invalidate();
    }

    /** 1 = elegido, 0 = apagado. */
    void foco(float f) {
        if (f == foco) return;
        foco = f;
        float brillo = .55f + .45f * f;
        ColorMatrix m = new ColorMatrix();
        m.setScale(brillo, brillo, brillo, 1);
        relleno.setColorFilter(new ColorMatrixColorFilter(m));
        float e = 1 + .16f * f;
        setScaleX(e);
        setScaleY(e);
        invalidate();
    }

    @Override
    protected void onSizeChanged(int w, int h, int ow, int oh) {
        setPivotX(w / 2f);
        setPivotY(h - alturaLinea);
        float r = w / 2f, suelo = h - alturaLinea;
        forma.rewind();
        forma.moveTo(0, suelo);
        forma.lineTo(0, r);
        forma.arcTo(0, 0, w, w, 180, 180, false);
        forma.lineTo(w, suelo);
        forma.close();
        encajar();
    }

    private void encajar() {
        float w = getWidth(), h = getHeight() - alturaLinea;
        if (dibujo == null || w <= 0 || h <= 0) return;
        float e = Math.max(w / dibujo.getWidth(), h / dibujo.getHeight());
        Matrix m = new Matrix();
        m.setScale(e, e);
        m.postTranslate((w - dibujo.getWidth() * e) / 2, (h - dibujo.getHeight() * e) / 2);
        BitmapShader s = new BitmapShader(dibujo, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP);
        s.setLocalMatrix(m);
        relleno.setShader(s);
    }

    @Override
    protected void onDraw(Canvas c) {
        if (dibujo != null) c.drawPath(forma, relleno);
        linea.setAlpha((int) (255 * Math.max(0, foco)));
        float g = Letra.dp(getContext(), 2);
        c.drawRect(0, getHeight() - g, getWidth(), getHeight(), linea);
    }
}
