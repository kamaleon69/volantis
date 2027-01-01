package volantis;

import android.app.Activity;
import android.view.ViewGroup;

import com.limelight.R;

/** El menú que sale al volver atrás durante la partida. */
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

    public MenuPartida(Activity a, Partida p) { actividad = a; partida = p; }

    public boolean abierto() { return hoja != null; }

    /** Abre el menú, o lo cierra si ya estaba. */
    public void alternar() {
        if (hoja != null) { hoja.cerrar(); return; }
        boolean touchpad = partida.tactilComoTouchpad(), mando = partida.mandoEnPantalla();
        partida.soltarMandos();
        hoja = new Hoja(actividad, actividad.getString(R.string.v_partida)).alCerrar(() -> hoja = null);
        hoja.fila(s(R.string.v_seguir), "", () -> hoja.cerrar())
            .fila(s(R.string.v_desconectar), s(R.string.v_desconectar_d), partida::salir)
            .fila(s(R.string.v_teclado), s(R.string.v_teclado_d), () -> { hoja.cerrar(); partida.toggleKeyboard(); })
            .fila(s(mando ? R.string.v_quitar_mando : R.string.v_poner_mando), s(R.string.v_mando_d), () -> { hoja.cerrar(); partida.mandoEnPantalla(!mando); })
            .fila(s(touchpad ? R.string.v_usar_directo : R.string.v_usar_touchpad), s(touchpad ? R.string.v_directo_d : R.string.v_touchpad_d), () -> { hoja.cerrar(); partida.tactilComoTouchpad(!touchpad); });
        hoja.abrir((ViewGroup) actividad.findViewById(android.R.id.content));
    }

    private String s(int id) { return actividad.getString(id); }
}
