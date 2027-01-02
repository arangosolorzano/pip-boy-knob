package app.knobmanager.core

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.File
import java.time.LocalDate

class ControlTest {
    @get:Rule val folder = TemporaryFolder()

    @Test fun `state of the knob`() {
        var m = Message(FromKnob.STATE).put(1, "0.2").put(2, 3661L)
        for (tag in 3..10) m = m.put(tag, tag * 100L)
        m = m.put(11, "Vault").put(12, -61L).put(13, 1L).put(14, 70L).put(15, 64L).put(16, 1L).put(17, 2L).put(18, 0L).put(19, "1,1320,420")
        val s = KnobState.parse(m)!!
        assertEquals(61, s.uptimeMinutes)
        assertEquals(300, s.ramFree)
        assertEquals(1000, s.cardTotal)
        assertEquals("Vault", s.network)
        assertEquals(-61, s.signal)
        assertTrue(s.pc && s.amber && s.quiet.on)
        assertEquals(70, s.brightness)
        assertNull(KnobState.parse(Message(FromKnob.STATE)))
        assertEquals(5, KnobState.parse(Message(FromKnob.STATE).put(1, "0.2"))!!.brightness)
    }

    @Test fun `quiet hours`() {
        assertEquals("1,1320,420", Quiet.parse("1,1320,420").text())
        for (bad in listOf("", "1", "1,2000,0", "a,b,c")) assertEquals(Quiet(), Quiet.parse(bad))
    }

    @Test fun `stations as the knob reads them`() {
        val list = listOf(Station("JAZZ", "SWISS", "http://a.ch/mp3"), Station("NEWS", "", "http://b.com:80/x"))
        assertEquals("JAZZ\tSWISS\thttp://a.ch/mp3\nNEWS\t\thttp://b.com:80/x\n", Station.text(list))
        assertEquals(list, Station.parse(Station.text(list)))
        assertEquals("a b\t\thttp://a.ch\n", Station.text(listOf(Station("a\tb\n", "", " http://a.ch"))))
        assertTrue(Station.canPlay("http://a.com/x"))
        for (bad in listOf("https://a.com/x", "http://", "http:///x", "http://a.com/x y", "a.com", "http://a.com/" + "x".repeat(200)))
            assertFalse(bad, Station.canPlay(bad))
    }

    @Test fun `update of the knob`() {
        val u = Update.parse(Message(FromKnob.UPDATE).put(1, 4L).put(2, 45L).put(3, "0.3"))
        assertEquals(Update(Update.Phase.DOWNLOADING, 45, "0.3"), u)
        assertEquals(Update.Phase.IDLE, Update.parse(Message(FromKnob.UPDATE).put(1, 99L)).phase)
    }

    @Test fun `chats stay on the phone until they are deleted`() {
        val file = File(folder.root, "chats")
        val odd = Chat(200, "two\nlines\tand \\n a \$1 slash\\", "ñ 📻")
        ChatLog(file).apply {
            assertTrue(add(Chat(100, "one?", "yes")))
            assertTrue(add(odd))
            assertTrue(add(odd)) // the knob repeats it if it did not hear the answer
        }
        val again = ChatLog(file)
        assertEquals(listOf(odd, Chat(100, "one?", "yes")), again.chats)
        again.clear()
        assertTrue(ChatLog(file).chats.isEmpty())
        assertFalse(file.exists())
    }

    @Test fun `too many chats, or a broken file`() {
        val file = File(folder.root, "chats")
        file.writeText("garbage\nx\ty\tz\n5\tq\ta\n")
        val log = ChatLog(file)
        assertEquals(listOf(Chat(5, "q", "a")), log.chats)
        for (i in 10L..330L) log.add(Chat(i, "q", "a"))
        assertEquals(300, log.chats.size)
        assertEquals(330, log.chats.first().time)
        assertFalse(ChatLog(File(folder.root, "no/such/folder")).add(Chat(1, "q", "a")))
    }

    @Test fun `the last forecast is remembered`() {
        val f = Forecast(listOf(Forecast.Day(4, 8, 21, 32, 21), Forecast.Day(5, 4, 27, 27, -1)))
        assertEquals(f, Forecast.fromText(f.text()))
        assertNull(Forecast.fromText(""))
        assertNull(Forecast.fromText("4,99,1,1,1"))
    }
}
