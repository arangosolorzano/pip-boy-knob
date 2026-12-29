package app.knobmanager.core

/** Directions of Google Maps, as its notification shows them. */
data class Route(
    val turnDistance: String, // or what Maps puts first, such as "Head north"
    val directions: String,
    val arrival: String,
    val distanceLeft: String,
    val timeLeft: String,
) {
    companion object {
        private val DISTANCE = Regex("""^[\d.,\s]+(m|km|ft|mi|yd|米|公里)$""", RegexOption.IGNORE_CASE)
        private val CLOCK = Regex("""\d{1,2}[:.]\d{2}""")

        /**
         * Maps writes "200 m" / "Turn left onto X" and, apart, "12 min · 5.4 km · 10:32 ETA", in that order or another.
         * Null when there is nothing to show.
         */
        fun parse(title: String, text: String, summary: String): Route? {
            var arrival = ""
            var distance = ""
            var time = ""
            for (part in summary.split('·', '•').map { it.trim().replace('\u00A0', ' ') }.filter { it.isNotEmpty() }) {
                when {
                    CLOCK.containsMatchIn(part) -> arrival = part
                    DISTANCE.matches(part) -> distance = part
                    time.isEmpty() -> time = part
                }
            }
            val head = title.trim()
            val body = text.trim()
            if (head.isEmpty() && body.isEmpty()) return null
            // Older versions put both in the title: "200 m - Turn left".
            val cut = head.split(" - ", " – ", limit = 2)
            if (cut.size == 2 && DISTANCE.matches(cut[0].trim().replace('\u00A0', ' ')) && body.isEmpty())
                return Route(cut[0].trim(), cut[1].trim(), arrival, distance, time)
            return Route(head, body, arrival, distance, time)
        }
    }

    fun message(arrow: ByteArray?): Message {
        val m = Message(ToKnob.ROUTE).put(1, true).put(2, turnDistance).put(3, directions).put(4, arrival)
            .put(5, distanceLeft).put(6, timeLeft)
        return if (arrow == null) m else m.put(7, arrow)
    }
}

object Arrow {
    const val SIZE = 48

    /**
     * Turns the picture of the turn (ARGB, [SIZE] x [SIZE]) into 1 bit per pixel, rows, high bit first. A picture with a
     * see-through background is drawn by its opacity; one on a solid background, by what differs from its corner.
     */
    fun bits(argb: IntArray): ByteArray? {
        require(argb.size == SIZE * SIZE)
        val solid = argb.count { (it ushr 24) > 200 } > argb.size * 9 / 10
        val out = ByteArray(SIZE * SIZE / 8)
        var on = 0
        for (i in argb.indices) {
            val set = if (solid) differs(argb[i], argb[0]) else (argb[i] ushr 24) > 127
            if (!set) continue
            out[i / 8] = (out[i / 8].toInt() or (0x80 shr i % 8)).toByte()
            ++on
        }
        return if (on == 0) null else out
    }

    private fun differs(a: Int, b: Int): Boolean {
        val part = { shift: Int -> kotlin.math.abs((a shr shift and 0xFF) - (b shr shift and 0xFF)) }
        return part(16) + part(8) + part(0) > 200
    }
}
