package app.knobmanager.core

/**
 * What waits to be sent, one piece at a time. The newest state replaces one that has not left yet (nobody needs an
 * old song); notices and settings all go. Not thread safe: use it from one thread.
 */
class Outbox(private val maxWaiting: Int = 40) {
    private val waiting = ArrayDeque<Message>()
    private var pieces = ArrayDeque<ByteArray>()

    fun add(m: Message) {
        if (m.type in STATES) waiting.removeAll { it.type == m.type }
        if (waiting.size >= maxWaiting) waiting.removeFirst()
        waiting.addLast(m)
    }

    /** The next piece to write, or null. [max] is what fits in one write. */
    fun next(max: Int): ByteArray? {
        if (pieces.isEmpty()) pieces = ArrayDeque(waiting.removeFirstOrNull()?.pieces(max) ?: return null)
        return pieces.removeFirst()
    }

    fun clear() {
        waiting.clear()
        pieces.clear()
    }

    private companion object {
        val STATES = setOf(ToKnob.HELLO, ToKnob.TIME, ToKnob.MUSIC, ToKnob.ROUTE, ToKnob.WEATHER, ToKnob.PLACE, ToKnob.HEALTH)
    }
}
