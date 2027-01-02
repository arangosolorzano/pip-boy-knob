package app.knobmanager.core

import java.io.ByteArrayOutputStream

/** Messages between the phone and the knob. The format is in docs/android-app.md. */
object Link {
    const val SERVICE = "50697042-6f79-4b6e-6f62-000000000001"
    const val RX = "50697042-6f79-4b6e-6f62-000000000002" // the phone writes here
    const val TX = "50697042-6f79-4b6e-6f62-000000000003" // the knob answers here
    const val PROTOCOL = 3
    const val MAX_MESSAGE = 4096
    const val MORE = 0x80
}

object ToKnob {
    const val HELLO = 1
    const val TIME = 2
    const val ALERT = 3
    const val CALL_OVER = 4
    const val MUSIC = 5
    const val ROUTE = 6
    const val WEATHER = 7
    const val PLACE = 8
    const val HEALTH = 9
    const val SETTING = 10
    const val ASK = 11
    const val CHAT_KEPT = 12
}

object FromKnob {
    const val STATUS = 1
    const val KEY = 2
    const val VOLUME = 3
    const val RESULT = 4
    const val FIND = 5
    const val STATE = 6
    const val STATIONS = 7
    const val CHAT = 8
    const val UPDATE = 9
    const val WEEK = 10
}

class Message(val type: Int, private val fields: List<Pair<Int, ByteArray>> = emptyList()) {
    fun put(tag: Int, value: ByteArray) = Message(type, fields + (tag to value))
    fun put(tag: Int, value: String) = put(tag, value.toByteArray())
    fun put(tag: Int, value: Long) = put(tag, value.toString())
    fun put(tag: Int, value: Boolean) = put(tag, if (value) "1" else "0")

    fun bytes(tag: Int): ByteArray? = fields.lastOrNull { it.first == tag }?.second
    fun text(tag: Int): String = bytes(tag)?.toString(Charsets.UTF_8) ?: ""
    fun number(tag: Int): Long? = text(tag).toLongOrNull()

    /** Cut to fit writes of [max] bytes. */
    fun pieces(max: Int): List<ByteArray> {
        val body = ByteArrayOutputStream()
        for ((tag, value) in fields) {
            body.write(tag)
            body.write(value.size and 0xFF)
            body.write(value.size shr 8)
            body.write(value)
        }
        val all = body.toByteArray()
        require(all.size <= Link.MAX_MESSAGE) { "message too long" }
        val room = max - 1
        val count = maxOf(1, (all.size + room - 1) / room)
        return List(count) { i ->
            val head = if (i < count - 1) type or Link.MORE else type
            byteArrayOf(head.toByte()) + all.copyOfRange(i * room, minOf(all.size, (i + 1) * room))
        }
    }

    companion object {
        /** Null if the fields do not fill the body exactly. */
        fun parse(type: Int, body: ByteArray): Message? {
            val fields = mutableListOf<Pair<Int, ByteArray>>()
            var i = 0
            while (i < body.size) {
                if (body.size - i < 3) return null
                val len = (body[i + 1].toInt() and 0xFF) or ((body[i + 2].toInt() and 0xFF) shl 8)
                if (body.size - i - 3 < len) return null
                fields += (body[i].toInt() and 0xFF) to body.copyOfRange(i + 3, i + 3 + len)
                i += 3 + len
            }
            return Message(type, fields)
        }
    }
}

/** Joins the pieces again. */
class Receiver {
    private var type = 0
    private var body = ByteArrayOutputStream()

    fun reset() {
        type = 0
        body = ByteArrayOutputStream()
    }

    fun feed(piece: ByteArray): Message? {
        if (piece.isEmpty()) return null
        val head = piece[0].toInt() and 0xFF
        val t = head and Link.MORE.inv()
        if (t != type) reset()
        type = t
        if (body.size() <= Link.MAX_MESSAGE) body.write(piece, 1, piece.size - 1)
        if (head and Link.MORE != 0) return null
        val all = body.toByteArray()
        reset()
        return if (all.size > Link.MAX_MESSAGE) null else Message.parse(t, all)
    }
}
