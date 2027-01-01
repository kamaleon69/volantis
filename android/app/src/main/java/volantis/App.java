package volantis;

import android.app.Activity;
import android.app.Application;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;

/** Sabe si la app está a la vista: la versión nueva se instala cuando deja de estarlo. */
public final class App extends Application implements Application.ActivityLifecycleCallbacks {
    private final Handler pantalla = new Handler(Looper.getMainLooper());
    private final Runnable alSalir = () -> { if (Actualizador.sinPreguntar() && Actualizador.hayLista(this)) new Thread(() -> Actualizador.instalar(this), "Instalar").start(); };
    private int visibles;

    @Override public void onCreate() { super.onCreate(); registerActivityLifecycleCallbacks(this); }
    @Override public void onActivityStarted(Activity a) { visibles++; pantalla.removeCallbacks(alSalir); }
    @Override public void onActivityStopped(Activity a) { if (--visibles == 0) pantalla.postDelayed(alSalir, 3000); }
    @Override public void onActivityCreated(Activity a, Bundle b) {}
    @Override public void onActivityResumed(Activity a) {}
    @Override public void onActivityPaused(Activity a) {}
    @Override public void onActivitySaveInstanceState(Activity a, Bundle b) {}
    @Override public void onActivityDestroyed(Activity a) {}
}
