package volantis;

import static com.limelight.binding.input.virtual_controller.VirtualControllerElement.*;

import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.preference.PreferenceManager;

/** Dibuja las piezas del mando en pantalla: igual en la partida, en la vista previa y en el editor. */
public final class DibujoMando {
    public static final int IZQUIERDA = 1, ARRIBA = 2, DERECHA = 4, ABAJO = 8; // como DigitalPad

    private final Paint linea = new Paint(Paint.ANTI_ALIAS_FLAG), relleno = new Paint(Paint.ANTI_ALIAS_FLAG), letra = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Path trazo = new Path();
    private final boolean xbox;
    private float opacidad = 1;

    public DibujoMando(Context c) {
        SharedPreferences p = PreferenceManager.getDefaultSharedPreferences(c);
        xbox = p.getBoolean(Distribucion.XBOX, false);
        linea.setStyle(Paint.Style.STROKE);
        linea.setStrokeJoin(Paint.Join.ROUND);
        linea.setStrokeCap(Paint.Cap.ROUND);
        letra.setTypeface(Letra.textos(c));
        letra.setTextAlign(Paint.Align.CENTER);
        letra.setFontVariationSettings("'wght' 600");
        letra.setFontFeatureSettings("'lnum'");
    }

    public void opacidad(int porcentaje) { opacidad = porcentaje / 100f; }

    private int color(int c, float a) { return (Math.round(a * opacidad * 255) << 24) | (c & 0xFFFFFF); }

    /** Lo que pone cada pieza. */
    static String rotulo(int id, boolean xbox) {
        switch (id) {
            case EID_A: return xbox ? "A" : "✕";
            case EID_B: return xbox ? "B" : "○";
            case EID_X: return xbox ? "X" : "□";
            case EID_Y: return xbox ? "Y" : "△";
            case EID_LB: return xbox ? "LB" : "L1";
            case EID_RB: return xbox ? "RB" : "R1";
            case EID_LT: return xbox ? "LT" : "L2";
            case EID_RT: return xbox ? "RT" : "R2";
            case EID_LSB: return xbox ? "LS" : "L3";
            case EID_RSB: return xbox ? "RS" : "R3";
            case EID_BACK: return xbox ? "BACK" : "SELECT";
            case EID_START: return "START";
            case EID_GDB: return xbox ? "GUIDE" : "PS";
            default: return "";
        }
    }

    public void stick(Canvas c, float cx, float cy, float r, float kx, float ky, boolean movido, boolean hundido) {
        disco(c, cx, cy, r, hundido);
        linea.setColor(color(movido ? Letra.BRASA : Letra.CREMA, .9f));
        relleno.setColor(color(movido ? Letra.BRASA : Letra.CREMA, movido ? .45f : .16f));
        c.drawCircle(kx, ky, r * .42f, relleno);
        c.drawCircle(kx, ky, r * .42f, linea);
    }

    public void cruceta(Canvas c, float cx, float cy, float r, int pulsada) {
        disco(c, cx, cy, r, false);
        float a = r * .23f, l = r * .72f, k = r * .07f;
        if (pulsada != 0) {
            relleno.setColor(color(Letra.BRASA, .75f));
            if ((pulsada & IZQUIERDA) != 0) c.drawRoundRect(cx - l, cy - a, cx - a, cy + a, k, k, relleno);
            if ((pulsada & DERECHA) != 0) c.drawRoundRect(cx + a, cy - a, cx + l, cy + a, k, k, relleno);
            if ((pulsada & ARRIBA) != 0) c.drawRoundRect(cx - a, cy - l, cx + a, cy - a, k, k, relleno);
            if ((pulsada & ABAJO) != 0) c.drawRoundRect(cx - a, cy + a, cx + a, cy + l, k, k, relleno);
        }
        trazo.rewind();
        float[][] v = { { -a, -l }, { a, -l }, { a, -a }, { l, -a }, { l, a }, { a, a }, { a, l }, { -a, l }, { -a, a }, { -l, a }, { -l, -a }, { -a, -a } };
        for (int i = 0; i < v.length; i++) if (i == 0) trazo.moveTo(cx + v[i][0], cy + v[i][1]); else trazo.lineTo(cx + v[i][0], cy + v[i][1]);
        trazo.close();
        linea.setColor(color(Letra.CREMA, .9f));
        c.drawPath(trazo, linea);
    }

    public void boton(Canvas c, int id, float cx, float cy, float r, boolean pulsado) {
        disco(c, cx, cy, r, pulsado);
        int tinta = color(pulsado ? Letra.NOCHE : Letra.CREMA, 1);
        boolean figura = !xbox && (id == EID_A || id == EID_B || id == EID_X || id == EID_Y);
        if (figura) {
            linea.setColor(tinta);
            linea.setStrokeWidth(r * .085f);
            float s = r * .36f;
            trazo.rewind();
            if (id == EID_A) { trazo.moveTo(cx - s, cy - s); trazo.lineTo(cx + s, cy + s); trazo.moveTo(cx + s, cy - s); trazo.lineTo(cx - s, cy + s); }
            else if (id == EID_B) trazo.addCircle(cx, cy, s * 1.12f, Path.Direction.CW);
            else if (id == EID_X) trazo.addRect(cx - s, cy - s, cx + s, cy + s, Path.Direction.CW);
            else { float h = s * 1.3f; trazo.moveTo(cx, cy - h); trazo.lineTo(cx + h * .866f, cy + h / 2); trazo.lineTo(cx - h * .866f, cy + h / 2); trazo.close(); }
            c.drawPath(trazo, linea);
            return;
        }
        String t = rotulo(id, xbox);
        letra.setColor(tinta);
        letra.setTextSize(t.length() > 3 ? r * .46f : r * .82f);
        c.drawText(t, cx, cy - (letra.ascent() + letra.descent()) / 2, letra);
    }

    void pieza(Canvas c, int id, float cx, float cy, float r) {
        if (id == EID_LS || id == EID_RS) stick(c, cx, cy, r, cx, cy, false, false);
        else if (id == EID_DPAD) cruceta(c, cx, cy, r, 0);
        else boton(c, id, cx, cy, r, false);
    }

    private void disco(Canvas c, float cx, float cy, float r, boolean pulsado) {
        linea.setStrokeWidth(Math.max(1.5f, r * .035f));
        float dentro = r - linea.getStrokeWidth();
        relleno.setColor(pulsado ? color(Letra.BRASA, .85f) : color(Letra.NOCHE, .42f));
        c.drawCircle(cx, cy, dentro, relleno);
        linea.setColor(color(pulsado ? Letra.BRASA : Letra.CREMA, .75f));
        c.drawCircle(cx, cy, dentro, linea);
    }
}
