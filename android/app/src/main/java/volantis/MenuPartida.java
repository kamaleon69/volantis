package volantis;

import android.app.Activity;
import android.content.SharedPreferences;
import android.preference.PreferenceManager;
import android.view.ViewGroup;

import com.limelight.R;

/** Los menús de la partida: el completo (Atrás o SELECT + START) y el desplegable del engranaje. */
public final class MenuPartida {
    public interface Partida {
        boolean tactilComoTouchpad();
        void tactilComoTouchpad(boolean si);
        boolean mandoEnPantalla();
        void mandoEnPantalla(boolean si);
        void toggleKeyboard();
        void soltarMandos();
        void salir();
    }

    private final Activity actividad;
    private final Partida partida;
    private volatile Hoja hoja;
    private volatile Desplegable desplegable;
    private volatile EditorMando editor;

    public MenuPartida(Activity a, Partida p) { actividad = a; partida = p; }

    public boolean abierto() { return hoja != null || desplegable != null || editor != null; }

    private ViewGroup raiz() { return (ViewGroup) actividad.findViewById(android.R.id.content); }

    /** Abre el menú, o cierra el que haya abierto. */
    public void alternar() {
        if (editor != null) { editor.atras(); return; }
        if (desplegable != null) { desplegable.cerrar(); return; }
        if (hoja != null) { hoja.cerrar(); return; }
        boolean touchpad = partida.tactilComoTouchpad(), mando = partida.mandoEnPantalla();
        partida.soltarMandos();
        Hoja h = new Hoja(actividad, actividad.getString(R.string.v_partida));
        h.alCerrar(() -> hoja = null);
        h.fila(s(R.string.v_seguir), "", h::cerrar)
            .fila(s(R.string.v_desconectar), s(R.string.v_desconectar_d), partida::salir)
            .fila(s(R.string.v_teclado), s(R.string.v_teclado_d), () -> { h.cerrar(); partida.toggleKeyboard(); })
            .fila(s(mando ? R.string.v_quitar_mando : R.string.v_poner_mando), s(R.string.v_mando_d), () -> { h.cerrar(); partida.mandoEnPantalla(!mando); })
            .fila(s(touchpad ? R.string.v_usar_directo : R.string.v_usar_touchpad), s(touchpad ? R.string.v_directo_d : R.string.v_touchpad_d), () -> { h.cerrar(); partida.tactilComoTouchpad(!touchpad); });
        hoja = h;
        h.abrir(raiz());
    }

    /** El engranaje del mando en pantalla. */
    public void desplegar() {
        if (abierto()) return;
        partida.soltarMandos();
        SharedPreferences p = PreferenceManager.getDefaultSharedPreferences(actividad);
        String modo = Distribucion.modo(p);
        Desplegable d = new Desplegable(actividad, () -> desplegable = null);
        d.fila(s(R.string.v_teclado), false, partida::toggleKeyboard).rotulo(s(R.string.v_mando_pantalla));
        for (int i = 0; i < Distribucion.MODOS.length; i++) {
            String x = Distribucion.MODOS[i];
            d.fila(s(MandoPantalla.NOMBRES[i]), x.equals(modo), () -> {
                MandoPantalla.empezarPropio(p, x);
                p.edit().putString(Distribucion.MODO, x).apply();
                partida.mandoEnPantalla(true);
            });
        }
        d.fila(s(R.string.v_personalizar), false, this::editar)
            .fila(s(R.string.v_quitar_mando), false, () -> partida.mandoEnPantalla(false))
            .rotulo(s(R.string.v_partida))
            .fila(s(R.string.v_desconectar), false, partida::salir);
        desplegable = d;
        d.abrir(raiz());
    }

    private void editar() {
        SharedPreferences p = PreferenceManager.getDefaultSharedPreferences(actividad);
        MandoPantalla.empezarPropio(p, Distribucion.A_MI_GUSTO);
        partida.mandoEnPantalla(false);
        editor = new EditorMando(actividad, 0xB30E0406, () -> { editor = null; partida.mandoEnPantalla(true); });
        raiz().addView(editor);
    }

    private String s(int id) { return actividad.getString(id); }
}
