package volantis;

import android.content.Context;
import android.graphics.Typeface;
import android.widget.TextView;

import com.limelight.R;

/** Las dos letras de la app y sus colores. */
final class Letra {
    static final int CREMA = 0xFFF7E9D7;
    static final int SUAVE = 0xFFECD5BF;
    static final int BRASA = 0xFFF0662F;
    static final int HIELO = 0xFFA8D4E6;
    static final int NOCHE = 0xFF0E0406;

    private static Typeface titulos, textos;

    private Letra() {}

    static Typeface titulos(Context c) {
        if (titulos == null) titulos = c.getResources().getFont(R.font.bodoni);
        return titulos;
    }

    static Typeface textos(Context c) {
        if (textos == null) textos = c.getResources().getFont(R.font.ysabeau);
        return textos;
    }

    static TextView texto(Context c, float sp, int color) {
        TextView t = new TextView(c);
        t.setTypeface(textos(c));
        t.setTextSize(sp);
        t.setTextColor(color);
        t.setFontVariationSettings("'wght' 400");
        t.setFontFeatureSettings("'lnum'");
        return t;
    }

    static TextView titulo(Context c, float sp) {
        TextView t = new TextView(c);
        t.setTypeface(titulos(c));
        t.setTextSize(sp);
        t.setTextColor(CREMA);
        t.setLetterSpacing(-0.03f);
        t.setFontFeatureSettings("'lnum'");
        return t;
    }

    static int dp(Context c, float v) {
        return Math.round(v * c.getResources().getDisplayMetrics().density);
    }
}
