package volantis;

import static org.junit.Assert.*;

import org.junit.Test;

public class MandoFisicoTest {
    private static final int ALANTE = 0x7FFE;

    @Test public void dosEmpujonesCorrenMientrasSigaDelante() {
        Correr c = new Correr();
        assertFalse(c.mover(0, ALANTE, 1000));
        assertFalse(c.mover(0, 0, 1100));
        assertTrue(c.mover(0, ALANTE, 1250));
        assertTrue(c.mover(20000, 20000, 9000)); // gira sin dejar de ir hacia delante
        assertFalse(c.mover(0, 0, 9100));
        assertFalse(c.mover(0, ALANTE, 9200));
    }

    @Test public void andarNormalNoCorre() {
        Correr c = new Correr();
        assertFalse(c.mover(0, ALANTE, 0));
        assertFalse(c.mover(0, 0, 200));
        assertFalse(c.mover(0, ALANTE, 301)); // tarde
        assertFalse(c.mover(0, 15000, 350)); // no llega a soltarlo
        assertFalse(c.mover(0, ALANTE, 400));
        Correr lado = new Correr();
        for (int t = 0; t < 4; t++) assertFalse(lado.mover(ALANTE, t % 2 == 0 ? 100 : 0, t * 50));
        Correr atras = new Correr();
        for (int t = 0; t < 4; t++) assertFalse(atras.mover(0, t % 2 == 0 ? -ALANTE : 0, t * 50));
    }

    @Test public void elAtajoNoLlegaAlJuegoHastaSoltarlo() {
        Atajos.Tragados t = new Atajos.Tragados();
        t.tragar(Atajos.DE_SERIE);
        assertEquals(0, t.estado(Atajos.DE_SERIE));
        int start = com.limelight.nvstream.input.ControllerPacket.PLAY_FLAG;
        assertEquals(0, t.estado(start));
        assertEquals(0, t.estado(0));
        assertEquals(start, t.estado(start));
    }
}
