package app.knobmanager.core

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import java.time.LocalDate

/** The same bytes are in the knob's tests (firmware/test/test_app). */
class CoreTest {
    private fun bytes(vararg b: Any) = b.map { if (it is Char) it.code.toByte() else (it as Int).toByte() }.toByteArray()

    @Test fun `bytes of a message`() {
        val p = Message(FromKnob.VOLUME).put(1, -2L).pieces(100)
        assertEquals(1, p.size)
        assertArrayEquals(bytes(3, 1, 2, 0, '-', '2'), p[0])
    }

    @Test fun `a long message is cut and joined`() {
        val text = "ñ".repeat(150)
        val p = Message(ToKnob.ALERT).put(1, "Mail").put(3, text).pieces(20)
        assertTrue(p.size > 10 && p.all { it.size <= 20 })
        val r = Receiver()
        p.dropLast(1).forEach { assertNull(r.feed(it)) }
        val m = r.feed(p.last())!!
        assertEquals(ToKnob.ALERT, m.type)
        assertEquals("Mail", m.text(1))
        assertEquals("", m.text(2))
        assertEquals(text, m.text(3))
    }

    @Test fun `exact fit does not leave an empty piece`() {
        val p = Message(1).put(1, "abcd").pieces(8) // 7 bytes of body
        assertEquals(1, p.size)
        assertEquals("abcd", Receiver().feed(p[0])!!.text(1))
    }

    @Test fun `broken messages are dropped`() {
        val r = Receiver()
        assertNull(r.feed(ByteArray(0)))
        assertNull(r.feed(bytes(3, 1, 5, 0, 'a', 'b')))
        assertNull(r.feed(bytes(0x83, 1, 5, 0, 'a')))
        assertEquals(1L, r.feed(bytes(1, 1, 1, 0, '1'))!!.number(1))
    }

    @Test fun `only the newest state waits, every notice does`() {
        val o = Outbox()
        o.add(Message(ToKnob.MUSIC).put(1, "old"))
        o.add(Message(ToKnob.ALERT).put(1, "a"))
        o.add(Message(ToKnob.ALERT).put(1, "b"))
        o.add(Message(ToKnob.MUSIC).put(1, "new"))
        val sent = generateSequence { o.next(100) }.map { Receiver().feed(it)!!.text(1) }.toList()
        assertEquals(listOf("a", "b", "new"), sent)
    }

    @Test fun `a message being sent is finished before the next`() {
        val o = Outbox()
        o.add(Message(ToKnob.ALERT).put(1, "x".repeat(30)))
        val first = o.next(20)!!
        o.add(Message(ToKnob.CALL_OVER))
        val r = Receiver()
        assertNull(r.feed(first))
        assertEquals("x".repeat(30), r.feed(o.next(20)!!)!!.text(1))
        assertEquals(ToKnob.CALL_OVER, r.feed(o.next(20)!!)!!.type)
        assertNull(o.next(20))
    }

    @Test fun `directions of Maps`() {
        assertEquals(
            Route("200 m", "Turn left onto Main St", "10:32 am ETA", "5.4 km", "12 min"),
            Route.parse("200 m", "Turn left onto Main St", "12 min · 5.4 km · 10:32 am ETA"),
        )
        assertEquals(
            Route("1,2 km", "Gira a la derecha", "Llegada: 18:05", "850 m", "1 h 3 min"),
            Route.parse("1,2 km", "Gira a la derecha", "Llegada: 18:05 · 1 h 3 min · 850 m"),
        )
        assertEquals("Turn left", Route.parse("200 m - Turn left", "", "")!!.directions)
        assertEquals("Head north", Route.parse("Head north", "", "")!!.turnDistance)
        assertNull(Route.parse(" ", "", "12 min"))
    }

    @Test fun `route message`() {
        val m = Route("200 m", "Left", "10:32", "5 km", "12 min").message(ByteArray(288))
        assertEquals(1L, m.number(1))
        assertEquals("5 km", m.text(5))
        assertEquals(288, m.bytes(7)!!.size)
    }

    @Test fun `arrow by opacity or by difference with the background`() {
        val n = Arrow.SIZE * Arrow.SIZE
        val clear = IntArray(n).also { it[0] = 0xFFFFFFFF.toInt(); it[9] = 0xFF000000.toInt() }
        val bits = Arrow.bits(clear)!!
        assertEquals(0x80.toByte(), bits[0])
        assertEquals(0x40.toByte(), bits[1])
        val solid = IntArray(n) { 0xFF1A73E8.toInt() }.also { it[8] = 0xFFFFFFFF.toInt() }
        assertEquals(0x80.toByte(), Arrow.bits(solid)!![1])
        assertNull(Arrow.bits(IntArray(n)))
    }

    private val answer = "latitude,longitude,elevation,utc_offset_seconds,timezone,timezone_abbreviation\n" +
        "40.0,-3.0,29.0,36000,Europe/Madrid,GMT+1\n\n" +
        "time,temperature_2m (°C),weather_code (wmo code),is_day ()\n2026-12-24T12:00,21.4,1,0\n\n" +
        "time,weather_code (wmo code),temperature_2m_max (°C),temperature_2m_min (°C)\n" +
        "2026-12-24,80,32.2,20.8\n2026-12-25,3,26.8,-0.6\n"

    @Test fun `forecast as the knob reads it`() {
        val f = Forecast.parse(answer)!!
        assertEquals("4,8,21,32,21;5,4,27,27,-1", f.message("Town").text(2))
        assertNull(Forecast.parse(""))
        assertNull(Forecast.parse("{\"error\":true}"))
    }

    @Test fun `every weather code has an icon of the knob`() {
        for (code in 0..99) assertTrue(Forecast.icon(code) in 0 until Forecast.SKIES)
        assertEquals(listOf(1, 0, 4, 7, 3, 2, 3, 2, 5), listOf(1, 2, 3, 45, 61, 73, 80, 85, 95).map { Forecast.icon(it) })
    }

    @Test fun `the forecast request only carries about 1 km`() {
        val p = Place(40.1234567, -3.9876543, "Town")
        assertTrue(Forecast.url(p).contains("latitude=40.12&longitude=-3.99&"))
        assertTrue("Town" !in Forecast.url(p))
        assertEquals("40.12", p.message().text(1))
    }

    @Test fun `health leaves out what is not known`() {
        val day = LocalDate.of(2026, 12, 28)
        val m = Health(day, mapOf(day to 13000L, day.minusDays(1) to 5000L), metres = 9100, sleepMinutes = 431).message()
        assertEquals("${day.toEpochDay() - 1},5000;${day.toEpochDay()},13000", m.text(1))
        assertEquals(9100L, m.number(3))
        assertNull(m.bytes(4))
        assertNotNull(m.bytes(6))
        assertNull(Health(day).message().bytes(1))
    }
}
