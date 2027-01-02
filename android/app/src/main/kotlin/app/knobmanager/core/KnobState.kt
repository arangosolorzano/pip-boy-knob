package app.knobmanager.core

/** How the knob is and what can be changed on it. Sizes in KB, except the card's, in MB. */
data class KnobState(
    val version: String,
    val uptimeMinutes: Long,
    val ramFree: Long, val ramTotal: Long,
    val bigRamFree: Long, val bigRamTotal: Long,
    val program: Long, val programRoom: Long,
    val cardUsed: Long, val cardTotal: Long,
    val network: String, val signal: Int,
    val pc: Boolean,
    val brightness: Int, val crt: Int, val amber: Boolean, val lights: Int, val language: Int,
    val quiet: Quiet,
) {
    /** Without the small changes of every second, so that the page is not drawn again for them. */
    fun calm() = copy(ramFree = ramFree / 4 * 4, bigRamFree = bigRamFree / 100 * 100, signal = signal / 5 * 5)

    companion object {
        fun parse(m: Message): KnobState? {
            if (m.text(1).isEmpty()) return null
            val n = { tag: Int -> m.number(tag) ?: 0 }
            return KnobState(
                m.text(1), n(2) / 60, n(3), n(4), n(5), n(6), n(7), n(8), n(9), n(10), m.text(11), n(12).toInt(), n(13) == 1L,
                n(14).toInt().coerceIn(5, 100), n(15).toInt().coerceIn(0, 128), n(16) == 1L, n(17).toInt().coerceIn(0, 3),
                n(18).toInt().coerceIn(0, 1), Quiet.parse(m.text(19)),
            )
        }
    }
}

/** Hours without notices on the knob's screen, in minutes of the day. */
data class Quiet(val on: Boolean = false, val from: Int = 22 * 60, val to: Int = 7 * 60) {
    fun text() = "${if (on) 1 else 0},$from,$to"

    companion object {
        fun parse(s: String): Quiet {
            val n = s.split(',').map { it.toIntOrNull() ?: return Quiet() }
            return if (n.size == 3 && n[1] in 0..1439 && n[2] in 0..1439) Quiet(n[0] == 1, n[1], n[2]) else Quiet()
        }
    }
}

data class Station(val name: String, val detail: String, val url: String) {
    companion object {
        const val MAX = 8

        /** The same rules as the knob: MP3 over plain http, because encryption does not fit in its memory. */
        fun canPlay(url: String) = url.length <= 160 && Regex("http://[A-Za-z0-9\\[][!-~]*").matches(url)

        fun parse(text: String) = text.lines().mapNotNull {
            val f = it.split('\t')
            if (f.size == 3) Station(f[0], f[1], f[2]) else null
        }

        fun text(list: List<Station>) = list.joinToString("") { s ->
            listOf(s.name, s.detail, s.url).joinToString("\t", postfix = "\n") { it.replace(Regex("\\s+"), " ").trim() }
        }
    }
}

/** What the knob says about its own update. */
data class Update(val phase: Phase, val percent: Int, val version: String) {
    enum class Phase { IDLE, CHECKING, LATEST, AVAILABLE, DOWNLOADING, INSTALLING, RESTARTING, FAILED }

    companion object {
        fun parse(m: Message) = Update(
            Phase.entries.getOrElse(m.number(1)?.toInt() ?: 0) { Phase.IDLE }, m.number(2)?.toInt()?.coerceIn(0, 100) ?: 0, m.text(3),
        )
    }
}
