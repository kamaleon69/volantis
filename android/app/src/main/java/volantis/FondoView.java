package volantis;

import android.animation.ValueAnimator;
import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Matrix;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RadialGradient;
import android.graphics.Shader;
import android.os.SystemClock;
import android.view.View;
import android.view.animation.AccelerateDecelerateInterpolator;

import com.limelight.R;

import java.util.Random;

/** El grabado del fondo: hielo con el PC dormido, fuego con el PC despierto, y el paso de uno a otro. */
final class FondoView extends View {
    private static final int BRASAS = 46, COPOS = 110;
    // Qué parte del grabado queda centrada cuando no cabe entero: el arco.
    private static final float FOCO_FUEGO = 0.72f, FOCO_HIELO = 0.55f;

    private final Bitmap fuego, hielo;
    private final Paint imagen = new Paint(Paint.FILTER_BITMAP_FLAG);
    private final Paint pincel = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint sombraFuego = new Paint(), sombraHielo = new Paint(), halo = new Paint();
    private final Matrix matriz = new Matrix();
    private final Path recorte = new Path();
    private final float[] azar = new float[(BRASAS + COPOS) * 4];
    private final boolean animado = ValueAnimator.areAnimatorsEnabled();
    private final long inicio = SystemClock.uptimeMillis();
    private ValueAnimator paso;
    private float calor;
    private float desplazado;

    FondoView(Context c) {
        super(c);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
        fuego = BitmapFactory.decodeResource(getResources(), R.drawable.fondo_fuego);
        hielo = BitmapFactory.decodeResource(getResources(), R.drawable.fondo_hielo);
        Random r = new Random(7);
        for (int i = 0; i < azar.length; i++) azar[i] = r.nextFloat();
    }

    void encender(boolean si, boolean deGolpe) {
        float hasta = si ? 1 : 0;
        if (paso != null) paso.cancel();
        if (deGolpe || !animado || !isAttachedToWindow()) { calor = hasta; invalidate(); return; }
        paso = ValueAnimator.ofFloat(calor, hasta);
        paso.setDuration(1100);
        paso.setInterpolator(new AccelerateDecelerateInterpolator());
        paso.addUpdateListener(a -> { calor = (float) a.getAnimatedValue(); invalidate(); });
        paso.start();
    }

    /** El fondo se mueve un poco al pasar de un arco a otro. */
    void desplazar(float arcos) {
        desplazado = arcos;
        if (!animado) invalidate();
    }

    @Override
    protected void onSizeChanged(int w, int h, int ow, int oh) {
        boolean alto = h > w;
        sombraFuego.setShader(sombra(h, 0x0A0304, alto));
        sombraHielo.setShader(sombra(h, 0x03070A, alto));
        halo.setShader(new RadialGradient(w * .78f, h * .55f, Math.max(w, h) * .45f, 0x55FF7A3A, 0x00FF7A3A, Shader.TileMode.CLAMP));
    }

    private static Shader sombra(int h, int color, boolean alto) {
        float subida = alto ? .28f : .38f;
        return new LinearGradient(0, 0, 0, h,
                new int[]{0xB0000000 | color, 0x30000000 | color, 0x60000000 | color, 0xEA000000 | color, 0xFF000000 | color},
                new float[]{0, .18f, subida, .82f, 1}, Shader.TileMode.CLAMP);
    }

    private void grabado(Canvas c, Bitmap b, float foco, float t) {
        float w = getWidth(), h = getHeight();
        float e = Math.max(w * 1.08f / b.getWidth(), h * 1.08f / b.getHeight());
        float an = b.getWidth() * e, al = b.getHeight() * e, margen = w * .03f;
        float x = Math.min(-margen, Math.max(w - an + margen, w / 2 - an * foco));
        float y = (h - al) * .3f;
        float d = getResources().getDisplayMetrics().density;
        float mx = Math.max(-margen, Math.min(margen, -desplazado * 4 * d - (float) Math.sin(t * .35) * 4 * d));
        matriz.setScale(e, e);
        matriz.postTranslate(x + mx, y + (float) Math.sin(t * .27) * 3 * d);
        c.drawBitmap(b, matriz, imagen);
    }

    @Override
    protected void onDraw(Canvas c) {
        int w = getWidth(), h = getHeight();
        if (w == 0 || h == 0) return;
        float t = animado ? (SystemClock.uptimeMillis() - inicio) / 1000f : 1;
        float ox = w * .14f, oy = h * .72f;
        float radio = calor * (float) Math.hypot(w, h);

        if (calor < 1) {
            grabado(c, hielo, FOCO_HIELO, t);
            c.drawRect(0, 0, w, h, sombraHielo);
            copos(c, t, 1 - calor);
        }
        if (calor > 0) {
            c.save();
            if (calor < 1) {
                recorte.rewind();
                recorte.addCircle(ox, oy, radio, Path.Direction.CW);
                c.clipPath(recorte);
            }
            grabado(c, fuego, FOCO_FUEGO, t);
            halo.setAlpha((int) (200 + 30 * Math.sin(t * 5.1) + 20 * Math.sin(t * 8.7 + 1)));
            c.drawRect(0, 0, w, h, halo);
            c.drawRect(0, 0, w, h, sombraFuego);
            brasas(c, t, calor);
            c.restore();
        }
        if (calor > 0 && calor < 1) {
            float ancho = 90 * getResources().getDisplayMetrics().density;
            pincel.setShader(new RadialGradient(ox, oy, radio + ancho / 2, new int[]{0, 0, 0xCCFF8A3A, 0xFFFFE2A8, 0x88FF7A30, 0},
                    new float[]{0, Math.max(0, (radio - ancho) / (radio + ancho / 2)), .88f, .93f, .96f, 1}, Shader.TileMode.CLAMP));
            pincel.setAlpha(255);
            c.drawRect(0, 0, w, h, pincel);
            pincel.setShader(null);
        }
        // El movimiento de fondo es lento: con 30 dibujos por segundo basta y gasta menos batería.
        if (animado && isShown()) postInvalidateDelayed(33);
    }

    private void copos(Canvas c, float t, float fuerza) {
        float w = getWidth(), h = getHeight(), d = getResources().getDisplayMetrics().density;
        for (int i = 0; i < COPOS; i++) {
            int k = i * 4;
            float y = (azar[k] + t * (.05f + azar[k + 1] * .08f)) % 1;
            float x = ((azar[k + 2] * w - t * 14 * d) % w + w + (float) Math.sin(t + azar[k + 3] * 6) * 8 * d) % w;
            pincel.setColor(0xFFE6F2F7);
            pincel.setAlpha((int) (180 * fuerza));
            c.drawCircle(x, y * h, (.4f + azar[k + 3]) * d, pincel);
        }
    }

    private void brasas(Canvas c, float t, float fuerza) {
        float w = getWidth(), h = getHeight(), d = getResources().getDisplayMetrics().density;
        for (int i = 0; i < BRASAS; i++) {
            int k = (COPOS + i) * 4;
            float y = 1 - (azar[k] + t * (.03f + azar[k + 1] * .05f)) % 1;
            float x = w * (.25f + .75f * azar[k + 2]) + (float) Math.sin(t * 1.1 + azar[k + 3] * 6) * 10 * d;
            pincel.setColor(0xFFFFA05A);
            pincel.setAlpha((int) (215 * fuerza * Math.min(1, y * 3) * (1 - y * .4f)));
            c.drawCircle(x, y * h * .85f, (.5f + azar[k + 3]) * d, pincel);
        }
    }
}
