package volantis;

import android.content.Context;
import android.content.pm.PackageManager;
import android.content.res.ColorStateList;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.InsetDrawable;
import android.os.Build;
import android.preference.PreferenceManager;
import android.view.Gravity;
import android.view.View;
import android.view.WindowInsets;
import android.widget.FrameLayout;
import android.widget.ImageView;

import com.limelight.R;

/** Un teclado pequeño y tenue, arriba en el centro, para escribir mientras se juega. */
public final class BotonTeclado extends ImageView {
    public static final String AJUSTE = "boton_teclado";

    private BotonTeclado(Context c, Runnable alPulsar) {
        super(c);
        setImageResource(R.drawable.v_teclado);
        setImageTintList(ColorStateList.valueOf(Letra.CREMA));
        // La zona que se toca es mayor que el dibujo
        int x = Letra.dp(c, 8), arriba = Letra.dp(c, 4), abajo = Letra.dp(c, 18), aire = Letra.dp(c, 3);
        GradientDrawable base = new GradientDrawable();
        base.setColor(0xA00E0406);
        base.setCornerRadius(Letra.dp(c, 13));
        setBackground(new InsetDrawable(base, x, arriba, x, abajo));
        setPadding(x, arriba + aire, x, abajo + aire);
        setAlpha(.7f);
        setFocusable(false);
        setContentDescription(c.getString(R.string.v_teclado));
        setOnClickListener(v -> alPulsar.run());
    }

    /** Lo pone justo encima del juego, para que los botones del mando queden por delante. Nulo si no hace falta. */
    public static BotonTeclado poner(FrameLayout capa, View juego, Runnable alPulsar) {
        Context c = capa.getContext();
        if (!c.getPackageManager().hasSystemFeature(PackageManager.FEATURE_TOUCHSCREEN)
                || !PreferenceManager.getDefaultSharedPreferences(c).getBoolean(AJUSTE, true)) return null;
        BotonTeclado b = new BotonTeclado(c, alPulsar);
        capa.addView(b, capa.indexOfChild(juego) + 1, new FrameLayout.LayoutParams(Letra.dp(c, 56), Letra.dp(c, 48), Gravity.TOP | Gravity.CENTER_HORIZONTAL));
        return b;
    }

    /** Con el móvil de pie, la cámara está justo ahí: baja lo necesario. */
    @Override
    protected void onAttachedToWindow() {
        super.onAttachedToWindow();
        WindowInsets i = getRootWindowInsets();
        if (Build.VERSION.SDK_INT >= 28 && i != null && i.getDisplayCutout() != null) setTranslationY(i.getDisplayCutout().getSafeInsetTop());
    }

    @Override
    public WindowInsets onApplyWindowInsets(WindowInsets i) {
        if (Build.VERSION.SDK_INT >= 28) setTranslationY(i.getDisplayCutout() == null ? 0 : i.getDisplayCutout().getSafeInsetTop());
        return super.onApplyWindowInsets(i);
    }
}
