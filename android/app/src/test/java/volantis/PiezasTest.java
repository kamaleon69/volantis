package volantis;

import static org.junit.Assert.*;

import org.junit.Rule;
import org.junit.Test;
import org.junit.rules.TemporaryFolder;

import java.io.ByteArrayInputStream;
import java.io.File;
import java.io.IOException;

public class PiezasTest {
    @Rule public TemporaryFolder carpeta = new TemporaryFolder();
    private static final String SHA = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"; // de «abc»
    private static final String BIEN = "version=1.1.0\npc.file=V.exe\nandroid.version=1.2.0\nandroid.file=Volantis-Android-1.2.0.apk\nandroid.size=3\nandroid.sha256=" + SHA + "\nnotes.es=Hola\n";

    @Test public void leeLaVersion() {
        Actualizador.Version v = Actualizador.leer(BIEN, "es");
        assertEquals("1.2.0", v.numero());
        assertEquals("Hola", v.notas());
        assertEquals("1.1.0", Actualizador.leer(BIEN.replace("android.version=1.2.0\n", ""), "es").numero());
    }

    @Test public void rechazaLoRaro() {
        assertNull(Actualizador.leer("version=1.1.0\npc.file=V.exe", "es")); // lo publicado hoy, sin Android
        assertNull(Actualizador.leer(BIEN.replace("Volantis-Android", "../Volantis"), "es"));
        assertNull(Actualizador.leer(BIEN.replace("size=3", "size=999999999"), "es"));
        assertNull(Actualizador.leer(BIEN.replace("sha256=b", "sha256=z"), "es"));
    }

    @Test public void comparaVersiones() {
        assertTrue(Actualizador.esNueva("1.10.0", "1.9.9"));
        assertFalse(Actualizador.esNueva("1.2.0", "1.2.0"));
        assertFalse(Actualizador.esNueva("1.1.9", "1.2.0"));
        assertFalse(Actualizador.esNueva("raro", "1.2.0"));
    }

    @Test public void soloGuardaLoQueCoincide() throws IOException {
        File f = new File(carpeta.getRoot(), "x.apk");
        Actualizador.guardar(new ByteArrayInputStream("abc".getBytes()), f, 3, SHA);
        assertEquals(3, f.length());
        for (String malo : new String[]{"abd", "abcd", "ab"}) {
            assertThrows(IOException.class, () -> Actualizador.guardar(new ByteArrayInputStream(malo.getBytes()), f, 3, SHA));
            assertFalse(f.exists());
        }
    }

    @Test public void limpiaApodos() {
        assertEquals("PC de camaleón", Apodos.limpiar("  PC de \n camaleón "));
        assertEquals(Apodos.MAXIMO, Apodos.limpiar("🦎".repeat(50)).codePointCount(0, Apodos.limpiar("🦎".repeat(50)).length()));
    }

    @Test public void distingueCasaDeInternet() {
        for (String a : new String[]{"192.168.1.20", "10.0.2.2", "172.20.0.1", "fe80::1", "fd12::1"}) assertTrue(a, Principal.enCasa(Principal.direccion(a)));
        for (String a : new String[]{"83.45.12.7", "172.32.0.1", "100.70.1.1", "2a02::1", "casa.ejemplo.es"}) assertFalse(a, Principal.enCasa(Principal.direccion(a)));
    }

    @Test public void entiendeDirecciones() {
        assertEquals("192.168.1.20:47989", Principal.direccion(" 192.168.1.20 ").toString());
        assertEquals("casa.ejemplo.es:5000", Principal.direccion("casa.ejemplo.es:5000").toString());
        assertEquals("[fe80::1]:47989", Principal.direccion("fe80::1").toString());
        assertNull(Principal.direccion("esto no vale"));
    }
}
