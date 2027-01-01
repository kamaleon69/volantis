package volantis;

import android.app.Activity;
import android.app.AlertDialog;
import android.app.Service;
import android.content.ComponentName;
import android.content.Intent;
import android.content.ServiceConnection;
import android.content.SharedPreferences;
import android.content.res.Configuration;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.opengl.GLSurfaceView;
import android.os.Build;
import android.os.Bundle;
import android.os.IBinder;
import android.preference.PreferenceManager;
import android.text.InputFilter;
import android.text.InputType;
import android.util.TypedValue;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsetsController;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;

import com.limelight.BuildConfig;
import com.limelight.R;
import com.limelight.binding.PlatformBinding;
import com.limelight.binding.crypto.AndroidCryptoProvider;
import com.limelight.computers.ComputerManagerService;
import com.limelight.nvstream.http.ComputerDetails;
import com.limelight.nvstream.http.NvApp;
import com.limelight.nvstream.http.NvHTTP;
import com.limelight.nvstream.http.PairingManager;
import com.limelight.nvstream.http.PairingManager.PairState;
import com.limelight.nvstream.wol.WakeOnLanSender;
import com.limelight.preferences.GlPreferences;
import com.limelight.preferences.PreferenceConfiguration;
import com.limelight.preferences.StreamSettings;
import com.limelight.utils.CacheHelper;
import com.limelight.utils.ServerHelper;
import com.limelight.utils.UiHelper;

import org.xmlpull.v1.XmlPullParserException;

import java.io.IOException;
import java.io.StringReader;
import java.net.URI;
import java.net.URISyntaxException;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

/** La pantalla principal: la muralla, con hielo si el PC duerme y fuego si está despierto. */
public final class Principal extends Activity {
    final Map<String, ComputerDetails> pcs = new LinkedHashMap<>();
    private final Map<Integer, Bitmap> dibujos = new HashMap<>();
    private FrameLayout raiz;
    private FondoView fondo;
    private FilaArcos fila;
    private TextView titulo, detalle, estado;
    private List<FilaArcos.Opcion> opciones = List.of();
    private String firma = "", elegido = "", escena = "";
    private boolean recienAbierta = true;
    private Hoja hoja;
    private Portadas portadas;
    private SharedPreferences datos;

    private ComputerManagerService.ComputerManagerBinder servicio;
    private ComputerManagerService.ApplistPoller listas;
    private String listasDe = "";
    private boolean enlazado, preguntando, delante;
    private volatile boolean quieto;

    private final ServiceConnection conexion = new ServiceConnection() {
        @Override public void onServiceConnected(ComponentName n, IBinder b) {
            ComputerManagerService.ComputerManagerBinder local = (ComputerManagerService.ComputerManagerBinder) b;
            new Thread(() -> {
                local.waitForReady();
                new AndroidCryptoProvider(Principal.this).getClientCertificate(); // se crea ya, para no esperar al emparejar
                runOnUiThread(() -> { if (!isDestroyed()) { servicio = local; empezar(); } });
            }).start();
        }
        @Override public void onServiceDisconnected(ComponentName n) { servicio = null; }
    };

    // ---------- Ciclo de vida ----------

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        datos = getSharedPreferences("volantis", MODE_PRIVATE);
        portadas = new Portadas(this);
        PreferenceManager.setDefaultValues(this, R.xml.preferences, false);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU)
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(0, this::atras);
        montar();
        mirarGrafica();
        enlazado = bindService(new Intent(this, ComputerManagerService.class), conexion, Service.BIND_AUTO_CREATE);
        refrescar();
    }

    @Override
    public void onConfigurationChanged(Configuration c) {
        super.onConfigurationChanged(c);
        if (hoja != null) hoja.cerrar();
        montar();
        firma = "";
        refrescar();
    }

    @Override
    protected void onResume() {
        super.onResume();
        UiHelper.showDecoderCrashDialog(this);
        delante = true;
        empezar();
        Actualizador.repasar(this);
    }

    @Override
    protected void onPause() {
        super.onPause();
        delante = false;
        parar(false);
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        if (enlazado) unbindService(conexion);
        portadas.cerrar();
    }

    @Override
    @SuppressWarnings("deprecation")
    public void onBackPressed() { atras(); }

    private void atras() {
        if (hoja != null) hoja.cerrar();
        else if (fila.elegida() > 0) fila.poner(opciones, colorLinea(), 0);
        else finish();
    }

    private void empezar() {
        if (servicio == null || preguntando || !delante) return;
        quieto = false;
        preguntando = true;
        servicio.startPolling(pc -> {
            // Se copia aquí: el servicio sigue cambiando el suyo desde otro hilo.
            ComputerDetails copia = new ComputerDetails(pc);
            if (!quieto) runOnUiThread(() -> { if (!isDestroyed() && copia.uuid != null) { pcs.put(copia.uuid, copia); refrescar(); } });
        });
        pedirListas();
    }

    private void parar(boolean esperar) {
        quieto = true;
        if (listas != null) { listas.stop(); listas = null; listasDe = ""; }
        if (servicio == null || !preguntando) return;
        servicio.stopPolling();
        if (esperar) servicio.waitForPollingStopped();
        preguntando = false;
    }

    private void pedirListas() {
        ComputerDetails pc = actual();
        String uuid = pc == null ? "" : pc.uuid;
        if (servicio == null || !preguntando || uuid.equals(listasDe)) return;
        if (listas != null) listas.stop();
        listas = null;
        listasDe = uuid;
        ComputerDetails vivo = pc == null ? null : servicio.getComputer(uuid);
        if (vivo == null) { listasDe = ""; return; }
        listas = servicio.createAppListPoller(vivo);
        listas.start();
    }

    // El nombre de la gráfica decide qué vídeo sabe abrir el móvil. Se mira una vez.
    private void mirarGrafica() {
        GlPreferences g = GlPreferences.readPreferences(this);
        if (g.savedFingerprint.equals(Build.FINGERPRINT) && !g.glRenderer.isEmpty()) return;
        GLSurfaceView v = new GLSurfaceView(this);
        v.setRenderer(new GLSurfaceView.Renderer() {
            @Override public void onSurfaceCreated(GL10 gl, EGLConfig c) {
                g.glRenderer = String.valueOf(gl.glGetString(GL10.GL_RENDERER));
                g.savedFingerprint = Build.FINGERPRINT;
                g.writePreferences();
                v.post(() -> ((ViewGroup) v.getParent()).removeView(v));
            }
            @Override public void onSurfaceChanged(GL10 gl, int w, int h) {}
            @Override public void onDrawFrame(GL10 gl) {}
        });
        raiz.addView(v, new FrameLayout.LayoutParams(1, 1));
    }

    // ---------- Pantalla ----------

    private void montar() {
        Configuration c = getResources().getConfiguration();
        float an = c.screenWidthDp, al = c.screenHeightDp;
        boolean alto = al > an;
        raiz = new FrameLayout(this);
        fondo = new FondoView(this);
        raiz.addView(fondo);

        FrameLayout capa = new FrameLayout(this);
        capa.setClipChildren(false);
        capa.setClipToPadding(false);
        raiz.addView(capa);
        capa.setOnApplyWindowInsetsListener((v, i) -> {
            v.setPadding(i.getSystemWindowInsetLeft(), i.getSystemWindowInsetTop(), i.getSystemWindowInsetRight(), i.getSystemWindowInsetBottom());
            return i;
        });

        int m = Letra.dp(this, 28);
        LinearLayout arriba = new LinearLayout(this);
        arriba.setGravity(Gravity.CENTER_VERTICAL);
        arriba.setPadding(m, Letra.dp(this, alto ? 18 : 12), m, 0);
        ImageView logo = new ImageView(this);
        logo.setImageResource(R.drawable.v_marca);
        arriba.addView(logo, new LinearLayout.LayoutParams(Letra.dp(this, 26), Letra.dp(this, 24)));
        TextView nombre = Letra.titulo(this, 22);
        nombre.setText(R.string.app_name_volantis);
        nombre.setPadding(Letra.dp(this, 10), 0, Letra.dp(this, 12), 0);
        arriba.addView(nombre);
        estado = Letra.texto(this, 17, Letra.SUAVE);
        estado.setGravity(Gravity.END);
        estado.setMaxLines(1);
        estado.setEllipsize(android.text.TextUtils.TruncateAt.END);
        estado.setMinHeight(Letra.dp(this, 48));
        estado.setGravity(Gravity.END | Gravity.CENTER_VERTICAL);
        estado.setOnClickListener(v -> elegirPc());
        arriba.addView(estado, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
        capa.addView(arriba, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.TOP));

        LinearLayout abajo = new LinearLayout(this);
        abajo.setOrientation(LinearLayout.VERTICAL);
        abajo.setClipChildren(false);
        abajo.setClipToPadding(false);
        float mayor = alto ? Math.min(58, an * .15f) : Math.min(64, al * .15f);
        titulo = Letra.titulo(this, mayor);
        titulo.setMaxLines(alto ? 3 : 1);
        titulo.setGravity(Gravity.BOTTOM);
        titulo.setLineSpacing(0, .95f);
        titulo.setAutoSizeTextTypeUniformWithConfiguration(24, Math.round(mayor), 1, TypedValue.COMPLEX_UNIT_SP);
        LinearLayout.LayoutParams pt = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, Letra.dp(this, mayor * getResources().getConfiguration().fontScale * (alto ? 2.6f : 1.35f)));
        pt.leftMargin = pt.rightMargin = m;
        abajo.addView(titulo, pt);
        detalle = Letra.texto(this, 19, Letra.SUAVE);
        detalle.setMaxLines(2);
        detalle.setPadding(m, Letra.dp(this, 2), m, 0);
        abajo.addView(detalle);

        fila = new FilaArcos(this, this::alMover);
        fila.setFocusedByDefault(true);
        float alturaArco = alto ? Math.min(al * .30f, an * .58f) : Math.min(al * .36f, 260);
        fila.medidas(Letra.dp(this, alturaArco * .71f), Letra.dp(this, alturaArco));
        LinearLayout.LayoutParams pf = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        pf.topMargin = Letra.dp(this, alto ? 14 : 0);
        pf.bottomMargin = Letra.dp(this, alto ? 36 : 16);
        abajo.addView(fila, pf);
        capa.addView(abajo, new FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.BOTTOM));
        setContentView(raiz);

        getWindow().setStatusBarColor(0);
        getWindow().setNavigationBarColor(0);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            getWindow().setDecorFitsSystemWindows(false);
            WindowInsetsController w = getWindow().getInsetsController();
            if (w != null) w.setSystemBarsAppearance(0, WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS | WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS);
        } else raiz.setSystemUiVisibility(View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
    }

    private void alMover(float f) {
        fondo.desplazar(f);
        int i = Math.max(0, Math.min(Math.round(f), opciones.size() - 1));
        if (opciones.isEmpty()) return;
        FilaArcos.Opcion o = opciones.get(i);
        elegido = o.clave();
        if (!o.titulo().contentEquals(titulo.getText())) titulo.setText(o.titulo());
        detalle.setText(o.detalle());
        float a = Math.max(0, 1 - Math.abs(f - i) * 2.2f);
        titulo.setAlpha(a);
        detalle.setAlpha(a);
        titulo.setTranslationX((i - f) * Letra.dp(this, 40));
    }

    String titulo() { return titulo.getText().toString(); }

    private int colorLinea() { return despierto(actual()) ? Letra.BRASA : Letra.HIELO; }

    private Bitmap dibujo(int id) { return dibujos.computeIfAbsent(id, i -> BitmapFactory.decodeResource(getResources(), i)); }

    private static boolean despierto(ComputerDetails pc) { return pc != null && pc.state == ComputerDetails.State.ONLINE && pc.pairState == PairState.PAIRED; }

    private ComputerDetails actual() {
        ComputerDetails pc = pcs.get(datos.getString("pc", ""));
        if (pc != null) return pc;
        for (ComputerDetails d : pcs.values()) if (d.pairState == PairState.PAIRED || d.serverCert != null) return d;
        return null; // los que aún no están enlazados salen en «Añadir PC»
    }

    private List<NvApp> juegos(ComputerDetails pc) {
        String xml = pc.rawAppList;
        try {
            if (xml == null) xml = CacheHelper.readInputStreamToString(CacheHelper.openCacheFileForInput(getCacheDir(), "applist", pc.uuid));
            return NvHTTP.getAppListByReader(new StringReader(xml));
        } catch (IOException | XmlPullParserException e) { return List.of(); }
    }

    void refrescar() {
        ComputerDetails pc = actual();
        pedirListas();
        boolean fuego = despierto(pc);
        List<NvApp> juegos = fuego ? juegos(pc) : List.of();
        StringBuilder f = new StringBuilder();
        if (pc != null) f.append(pc.uuid).append(pc.state).append(pc.runningGameId).append(pc.macAddress != null).append(pc.pairState).append(Apodos.del(this, pc));
        for (NvApp j : juegos) f.append('|').append(j.getAppId()).append(j.getAppName());
        estado.setText(textoEstado(pc));
        if (f.toString().equals(firma) && !opciones.isEmpty()) return;
        firma = f.toString();

        // Al cambiar de PC, o de hielo a fuego, se empieza por la primera opción.
        String ahora = (pc == null ? "" : pc.uuid) + fuego + juegos.isEmpty();
        String antes = ahora.equals(escena) ? elegido : "";
        escena = ahora;
        opciones = fuego ? deFuego(pc, juegos) : deHielo(pc);
        int i = 0;
        for (int k = 0; k < opciones.size(); k++) if (opciones.get(k).clave().equals(antes)) i = k;
        fondo.encender(fuego, recienAbierta);
        recienAbierta = pc == null || pc.state == ComputerDetails.State.UNKNOWN;
        fila.poner(opciones, colorLinea(), i);
        if (getCurrentFocus() == null && hoja == null) fila.requestFocus();
    }

    private String textoEstado(ComputerDetails pc) {
        if (pc == null) return "";
        String n = Apodos.del(this, pc);
        if (pc.state == ComputerDetails.State.UNKNOWN) return getString(R.string.v_buscando, n);
        if (pc.state == ComputerDetails.State.OFFLINE) return getString(R.string.v_dormido, n);
        return getString(enCasa(pc.activeAddress) ? R.string.v_en_casa : R.string.v_fuera, n);
    }

    /** Las direcciones de las redes de casa; las de Internet son las demás. */
    static boolean enCasa(ComputerDetails.AddressTuple a) {
        return a != null && a.address.matches("10\\..*|192\\.168\\..*|172\\.(1[6-9]|2\\d|3[01])\\..*|(?i)(169\\.254\\.|fe80:|f[cd]..:).*");
    }

    private FilaArcos.Opcion opcion(String clave, int t, int d, int arco, Runnable r) {
        return new FilaArcos.Opcion(clave, getString(t), getString(d), dibujo(arco), r);
    }

    private List<FilaArcos.Opcion> deHielo(ComputerDetails pc) {
        List<FilaArcos.Opcion> l = new ArrayList<>();
        if (pc != null && pc.state == ComputerDetails.State.ONLINE) l.add(opcion("enlazar", R.string.v_enlazar, R.string.v_enlazar_d, R.drawable.arco_despertar, () -> emparejar(pc)));
        else if (pc != null && pc.macAddress != null) l.add(opcion("despertar", R.string.v_despertar, R.string.v_despertar_d, R.drawable.arco_despertar, () -> despertar(pc)));
        l.add(opcion("anadir", R.string.v_anadir, R.string.v_anadir_d, R.drawable.arco_cuervo_hielo, this::anadir));
        l.add(opcion("ajustes", R.string.v_ajustes, R.string.v_ajustes_d, R.drawable.arco_fragua_hielo, this::ajustes));
        return l;
    }

    private List<FilaArcos.Opcion> deFuego(ComputerDetails pc, List<NvApp> juegos) {
        List<FilaArcos.Opcion> l = new ArrayList<>();
        NvApp steam = null, escritorio = null, ultimo = null;
        int idUltimo = datos.getInt("ultimo_" + pc.uuid, 0);
        List<NvApp> sueltos = new ArrayList<>();
        for (NvApp j : juegos) {
            String n = j.getAppName();
            if (n.equals("Modo Steam") || n.equals("Steam Big Picture")) steam = j;
            else if (n.equals("Escritorio del PC") || n.equals("Desktop")) escritorio = j;
            else sueltos.add(j);
            if (j.getAppId() == pc.runningGameId) ultimo = j;
            else if (ultimo == null && j.getAppId() == idUltimo) ultimo = j;
        }
        if (ultimo != null && ultimo != steam && ultimo != escritorio) {
            NvApp j = ultimo;
            boolean abierto = j.getAppId() == pc.runningGameId;
            l.add(new FilaArcos.Opcion("juego", j.getAppName(), getString(abierto ? R.string.v_continuar : R.string.v_jugar_d), portada(pc, j, "juego"), () -> jugar(pc, j)));
        }
        if (!sueltos.isEmpty()) l.add(opcion("juegos", R.string.v_juegos, R.string.v_juegos_d, R.drawable.arco_juegos, () -> verJuegos(pc, sueltos)));
        NvApp s = steam, e = escritorio;
        if (s != null) l.add(opcion("steam", R.string.v_steam, R.string.v_steam_d, R.drawable.arco_arena, () -> jugar(pc, s)));
        if (e != null) l.add(opcion("escritorio", R.string.v_escritorio, R.string.v_escritorio_d, R.drawable.arco_ciudadela, () -> jugar(pc, e)));
        l.add(opcion("mandos", R.string.v_mandos, R.string.v_mandos_d, R.drawable.arco_mandos, this::mandos));
        l.add(opcion("anadir", R.string.v_anadir, R.string.v_anadir_d, R.drawable.arco_cuervo, this::anadir));
        l.add(opcion("ajustes", R.string.v_ajustes, R.string.v_ajustes_d, R.drawable.arco_fragua, this::ajustes));
        return l;
    }

    private Bitmap portada(ComputerDetails pc, NvApp j, String clave) {
        Bitmap b = portadas.enMemoria(pc, j);
        if (b != null) return b;
        portadas.pedir(pc, j, servicio == null ? null : servicio.getUniqueId(), p -> fila.dibujo(clave, p));
        return dibujo(R.drawable.arco_relleno);
    }

    // ---------- Acciones ----------

    private void jugar(ComputerDetails pc, NvApp j) {
        if (servicio == null) return;
        datos.edit().putInt("ultimo_" + pc.uuid, j.getAppId()).apply();
        ComputerDetails con = new ComputerDetails(pc);
        con.name = Apodos.del(this, pc);
        ServerHelper.doStart(this, j, con, servicio);
    }

    private void verJuegos(ComputerDetails pc, List<NvApp> juegos) {
        Hoja h = nueva(R.string.v_juegos);
        for (NvApp j : juegos) h.fila(j.getAppName(), j.getAppId() == pc.runningGameId ? getString(R.string.v_abierto) : "", j.getAppId() == pc.runningGameId, () -> { h.cerrar(); jugar(pc, j); });
        mostrar(h);
    }

    private void despertar(ComputerDetails pc) {
        decir(R.string.v_despertando);
        new Thread(() -> {
            try { WakeOnLanSender.sendWolPacket(pc); } catch (IOException e) { runOnUiThread(() -> decir(R.string.v_no_despierta)); }
        }).start();
    }

    private void elegirPc() {
        List<ComputerDetails> mios = new ArrayList<>();
        for (ComputerDetails d : pcs.values()) if (d.pairState == PairState.PAIRED || d.serverCert != null) mios.add(d);
        ComputerDetails a = actual();
        Hoja h = nueva(R.string.v_mis_pc);
        for (ComputerDetails d : mios) h.fila(Apodos.del(this, d), textoEstado(d), a != null && d.uuid.equals(a.uuid), () -> { h.cerrar(); usar(d.uuid); });
        h.fila(getString(R.string.v_anadir), getString(R.string.v_anadir_d), () -> { h.cerrar(); anadir(); });
        mostrar(h);
    }

    private void usar(String uuid) {
        datos.edit().putString("pc", uuid).apply();
        elegido = "";
        firma = "";
        refrescar();
    }

    private void anadir() {
        Hoja h = nueva(R.string.v_anadir);
        int n = 0;
        for (ComputerDetails d : pcs.values()) {
            if (d.state != ComputerDetails.State.ONLINE || d.pairState == PairState.PAIRED) continue;
            h.fila(Apodos.del(this, d), getString(R.string.v_encontrado), () -> { h.cerrar(); emparejar(d); });
            n++;
        }
        h.nota(getString(n == 0 ? R.string.v_ninguno : R.string.v_elige));
        h.fila(getString(R.string.v_buscar_otra_vez), "", () -> { h.cerrar(); anadir(); });
        h.fila(getString(R.string.v_direccion), getString(R.string.v_direccion_d), () -> escribir(R.string.v_direccion, "", false, t -> { h.cerrar(); porDireccion(t); }));
        mostrar(h);
    }

    static ComputerDetails.AddressTuple direccion(String t) {
        for (String s : new String[]{t.strip(), "[" + t.strip() + "]"}) {
            try {
                URI u = new URI("volantis://" + s);
                if (u.getHost() != null && !u.getHost().isEmpty()) return new ComputerDetails.AddressTuple(u.getHost(), u.getPort() == -1 ? NvHTTP.DEFAULT_HTTP_PORT : u.getPort());
            } catch (URISyntaxException | IllegalArgumentException e) { /* se prueba como IPv6 */ }
        }
        return null;
    }

    private void porDireccion(String t) {
        ComputerDetails.AddressTuple a = direccion(t);
        if (a == null || servicio == null) { decir(R.string.v_direccion_mal); return; }
        decir(R.string.v_probando);
        ComputerManagerService.ComputerManagerBinder s = servicio;
        new Thread(() -> {
            ComputerDetails d = new ComputerDetails();
            d.manualAddress = a;
            boolean bien;
            try { bien = s.addComputerBlocking(d); } catch (InterruptedException | RuntimeException e) { bien = false; }
            boolean si = bien;
            runOnUiThread(() -> {
                if (isDestroyed()) return;
                if (!si) decir(R.string.v_no_contesta);
                else if (d.pairState == PairState.PAIRED) usar(d.uuid);
                else emparejar(d);
            });
        }).start();
    }

    private void emparejar(ComputerDetails pc) {
        if (servicio == null || pc.activeAddress == null) { decir(R.string.v_no_contesta); return; }
        PairingManager.nombreAparato = Apodos.propio(this);
        String pin = PairingManager.generatePinString();
        Hoja h = nueva(R.string.v_enlazar).codigo(pin).nota(getString(R.string.v_codigo_d, Apodos.del(this, pc)));
        h.fila(getString(R.string.v_cancelar), "", h::cerrar);
        mostrar(h);
        ComputerManagerService.ComputerManagerBinder s = servicio;
        new Thread(() -> {
            int fallo = R.string.v_no_contesta;
            try {
                parar(true); // mientras se empareja no se le pregunta nada más al PC
                NvHTTP http = new NvHTTP(ServerHelper.getCurrentAddressFromComputer(pc), pc.httpsPort, s.getUniqueId(), pc.serverCert, PlatformBinding.getCryptoProvider(this), pc.isCaTrustedIdentity());
                PairState r = http.getPairState();
                if (r != PairState.PAIRED) {
                    PairingManager pm = http.getPairingManager();
                    r = pm.pair(http.getServerInfo(true), pin, pc.serverId);
                    ComputerDetails suyo = s.getComputer(pc.uuid);
                    if (r == PairState.PAIRED && suyo != null) suyo.serverCert = pm.getPairedCert();
                }
                s.invalidateStateForComputer(pc.uuid);
                fallo = switch (r) {
                    case PAIRED -> 0;
                    case PIN_WRONG -> R.string.v_codigo_mal;
                    case ALREADY_IN_PROGRESS -> R.string.v_ocupado;
                    default -> R.string.v_no_enlazado;
                };
            } catch (IOException | XmlPullParserException e) { /* queda «no contesta» */ }
            int f = fallo;
            runOnUiThread(() -> {
                if (isDestroyed()) return;
                boolean visible = h.getParent() != null;
                h.cerrar();
                empezar();
                if (f == 0) usar(pc.uuid);
                else if (visible) decir(f);
            });
        }).start();
    }

    void mandos() {
        SharedPreferences p = PreferenceManager.getDefaultSharedPreferences(this);
        boolean pad = p.getBoolean("checkbox_touchscreen_trackpad", true), pantalla = p.getBoolean("checkbox_show_onscreen_controls", false);
        Hoja h = nueva(R.string.v_mandos);
        h.fila(getString(R.string.v_touchpad), getString(R.string.v_touchpad_d), pad, () -> { p.edit().putBoolean("checkbox_touchscreen_trackpad", true).apply(); h.cerrar(); mandos(); });
        h.fila(getString(R.string.v_directo), getString(R.string.v_directo_d), !pad, () -> { p.edit().putBoolean("checkbox_touchscreen_trackpad", false).apply(); h.cerrar(); mandos(); });
        int modo = java.util.Arrays.asList(Distribucion.MODOS).indexOf(Distribucion.modo(p));
        h.fila(getString(R.string.v_mando_pantalla), getString(pantalla ? R.string.v_mando_si : R.string.v_mando_no, getString(MandoPantalla.NOMBRES[modo])), () -> { h.cerrar(); startActivity(new Intent(this, MandoPantalla.class)); });
        boolean correr = p.getBoolean(Atajos.CORRER, true);
        int teclado = Atajos.leer(p, Atajos.TECLADO);
        h.fila(getString(R.string.v_atajo_menu), Atajos.nombre(Atajos.leer(p, Atajos.MENU)), () -> { h.cerrar(); atajo(Atajos.MENU, R.string.v_atajo_menu); });
        h.fila(getString(R.string.v_atajo_teclado), teclado == 0 ? getString(R.string.v_atajo_ninguno) : Atajos.nombre(teclado), () -> { h.cerrar(); atajo(Atajos.TECLADO, R.string.v_atajo_teclado); });
        h.fila(getString(R.string.v_correr), getString(R.string.v_correr_d), correr, () -> { p.edit().putBoolean(Atajos.CORRER, !correr).apply(); h.cerrar(); mandos(); });
        h.fila(getString(R.string.v_gestos), "", () -> { h.cerrar(); mostrar(nueva(R.string.v_gestos).nota(getString(R.string.v_gestos_d))); });
        h.nota(getString(R.string.v_mando_fisico));
        mostrar(h);
    }

    void ajustes() {
        ComputerDetails pc = actual();
        Hoja h = nueva(R.string.v_ajustes);
        h.fila(getString(R.string.v_imagen), calidad(), () -> { h.cerrar(); imagen(); });
        h.fila(getString(R.string.v_mandos), getString(R.string.v_mandos_a), () -> { h.cerrar(); mandos(); });
        h.fila(getString(R.string.v_apodo_movil), Apodos.propio(this), () -> escribir(R.string.v_apodo_movil, Apodos.propio(this), true, t -> { Apodos.ponerPropio(this, t); h.cerrar(); ajustes(); }));
        if (pc != null) {
            h.fila(getString(R.string.v_apodo_pc), Apodos.del(this, pc), () -> escribir(R.string.v_apodo_pc, Apodos.del(this, pc), true, t -> { Apodos.poner(this, pc, t); h.cerrar(); refrescar(); ajustes(); }));
            if (despierto(pc) && pc.runningGameId != 0) h.fila(getString(R.string.v_cerrar_juego), getString(R.string.v_cerrar_juego_d), () -> { h.cerrar(); cerrarJuego(pc); });
            h.fila(getString(R.string.v_olvidar, Apodos.del(this, pc)), getString(R.string.v_olvidar_d), () -> { h.cerrar(); olvidar(pc); });
        }
        h.fila(getString(R.string.v_version, BuildConfig.VERSION_NAME), getString(Actualizador.hayLista(this) ? R.string.v_nueva_lista : R.string.v_version_d), () -> { h.cerrar(); actualizar(); });
        h.fila(getString(R.string.v_avanzados), getString(R.string.v_avanzados_d), () -> { h.cerrar(); startActivity(new Intent(this, StreamSettings.class)); });
        h.fila(getString(R.string.v_creditos), "", () -> { h.cerrar(); mostrar(nueva(R.string.v_creditos).nota(getString(R.string.v_creditos_d))); });
        mostrar(h);
    }

    private static final String[][] CALIDADES = {{"1280x720", "60"}, {"1920x1080", "60"}, {"1920x1080", "120"}, {"2560x1440", "60"}};
    private static final int[] NOMBRES = {R.string.v_q_ligera, R.string.v_q_nitida, R.string.v_q_fluida, R.string.v_q_maxima};
    private static final int[] DETALLES = {R.string.v_q_ligera_d, R.string.v_q_nitida_d, R.string.v_q_fluida_d, R.string.v_q_maxima_d};

    private int calidadElegida() {
        SharedPreferences p = PreferenceManager.getDefaultSharedPreferences(this);
        String r = p.getString("list_resolution", "1280x720"), f = p.getString("list_fps", "60");
        for (int i = 0; i < CALIDADES.length; i++) if (CALIDADES[i][0].equals(r) && CALIDADES[i][1].equals(f)) return i;
        return -1;
    }

    private String calidad() {
        int i = calidadElegida();
        return getString(i < 0 ? R.string.v_a_medida : NOMBRES[i]);
    }

    private void imagen() {
        Hoja h = nueva(R.string.v_imagen);
        int a = calidadElegida();
        for (int i = 0; i < CALIDADES.length; i++) {
            String[] q = CALIDADES[i];
            h.fila(getString(NOMBRES[i]), getString(DETALLES[i]), i == a, () -> {
                PreferenceManager.getDefaultSharedPreferences(this).edit().putString("list_resolution", q[0]).putString("list_fps", q[1])
                        .putInt("seekbar_bitrate_kbps", PreferenceConfiguration.getDefaultBitrate(q[0], q[1])).apply();
                h.cerrar();
                ajustes();
            });
        }
        mostrar(h);
    }

    private void cerrarJuego(ComputerDetails pc) {
        confirmar(R.string.v_cerrar_juego, R.string.v_cerrar_juego_d, () -> {
            if (servicio == null) return;
            String n = "";
            for (NvApp j : juegos(pc)) if (j.getAppId() == pc.runningGameId) n = j.getAppName();
            ServerHelper.doQuit(this, pc, new NvApp(n, pc.runningGameId, false), servicio, null);
        });
    }

    private void olvidar(ComputerDetails pc) {
        confirmar(R.string.v_olvidar_t, R.string.v_olvidar_d, () -> {
            if (servicio == null) return;
            servicio.removeComputer(pc);
            portadas.olvidar(pc);
            pcs.remove(pc.uuid);
            usar("");
        });
    }

    private void actualizar() {
        if (Actualizador.hayLista(this)) { new Thread(() -> Actualizador.instalar(getApplicationContext())).start(); return; }
        decir(R.string.v_mirando);
        new Thread(() -> {
            Actualizador.Resultado r = Actualizador.buscar(getApplicationContext());
            runOnUiThread(() -> {
                if (isDestroyed()) return;
                switch (r) {
                    case AL_DIA -> decir(R.string.v_al_dia);
                    case FALLO -> decir(R.string.v_sin_red);
                    case LISTA -> { decir(R.string.v_instalando); new Thread(() -> Actualizador.instalar(getApplicationContext())).start(); }
                }
            });
        }).start();
    }

    // ---------- Piezas ----------

    // Crear un atajo: se leen los dos botones que se pulsen a la vez
    private Atajos.Lectura lectura;
    private String leyendo;

    void atajo(String cual, int titulo) {
        SharedPreferences p = PreferenceManager.getDefaultSharedPreferences(this);
        Hoja h = nueva(titulo);
        h.nota(getString(R.string.v_atajo_pulsa));
        if (cual.equals(Atajos.MENU)) h.fila(Atajos.nombre(Atajos.DE_SERIE), getString(R.string.v_atajo_serie), () -> { if (Atajos.guardar(p, cual, Atajos.DE_SERIE)) { h.cerrar(); mandos(); } else decir(R.string.v_atajo_usado); });
        else if (Atajos.leer(p, cual) != 0) h.fila(getString(R.string.v_atajo_quitar), "", () -> { Atajos.guardar(p, cual, 0); h.cerrar(); mandos(); });
        h.fila(getString(R.string.v_cancelar), "", () -> { h.cerrar(); mandos(); });
        mostrar(h);
        h.alCerrar(() -> { lectura = null; if (hoja == h) hoja = null; fila.requestFocus(); });
        lectura = new Atajos.Lectura();
        leyendo = cual;
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent e) {
        int b = lectura != null && (e.getSource() & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD ? Atajos.boton(e.getKeyCode()) : 0;
        if (b == 0) return super.dispatchKeyEvent(e);
        int a = e.getRepeatCount() > 0 ? 0 : lectura.tecla(b, e.getAction() == KeyEvent.ACTION_DOWN);
        if (a != 0) {
            if (Atajos.guardar(PreferenceManager.getDefaultSharedPreferences(this), leyendo, a)) { hoja.cerrar(); mandos(); }
            else decir(R.string.v_atajo_usado);
        }
        return true;
    }

    private Hoja nueva(int t) {
        if (hoja != null) hoja.cerrar();
        return new Hoja(this, getString(t));
    }

    private void mostrar(Hoja h) {
        if (hoja != null) hoja.cerrar();
        hoja = h;
        h.alCerrar(() -> { if (hoja == h) hoja = null; fila.requestFocus(); });
        h.abrir(raiz);
    }

    private interface AlEscribir { void escrito(String t); }

    private void escribir(int t, String valor, boolean nombre, AlEscribir r) {
        EditText e = new EditText(this);
        e.setSingleLine();
        e.setText(valor);
        e.setSelectAllOnFocus(true);
        e.setInputType(nombre ? InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_CAP_SENTENCES : InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_URI);
        if (nombre) e.setFilters(new InputFilter[]{new InputFilter.LengthFilter(Apodos.MAXIMO)});
        FrameLayout m = new FrameLayout(this);
        int p = Letra.dp(this, 20);
        m.setPadding(p, p / 2, p, 0);
        m.addView(e);
        new AlertDialog.Builder(this).setTitle(t).setView(m)
                .setPositiveButton(R.string.v_guardar, (d, w) -> r.escrito(e.getText().toString()))
                .setNegativeButton(R.string.v_cancelar, null).show();
        e.requestFocus();
    }

    private void confirmar(int t, int d, Runnable si) {
        new AlertDialog.Builder(this).setTitle(t).setMessage(d).setPositiveButton(R.string.v_si, (x, w) -> si.run()).setNegativeButton(R.string.v_cancelar, null).show();
    }

    private void decir(int t) { Toast.makeText(this, t, Toast.LENGTH_LONG).show(); }
}
