package app.knobmanager.core

import java.io.File

/** [time] in seconds since 1970; 0 if the knob did not know it. */
data class Chat(val time: Long, val question: String, val answer: String)

/** What was said to the AI on the knob. It lives in one file of this app, on this phone, until the user deletes it. */
class ChatLog(private val file: File) {
    private val list = ArrayList<Chat>()

    init {
        runCatching { if (file.exists()) file.readLines().mapNotNullTo(list, ::parse) }
    }

    /** The newest first. */
    val chats: List<Chat> get() = list.asReversed().toList()

    /** False if it could not be stored: the knob keeps it and sends it again. */
    fun add(c: Chat): Boolean {
        if (c in list.takeLast(MAX_REPEATED)) return true // the knob did not hear that it had arrived
        list += c
        while (list.size > MAX) list.removeAt(0)
        return save().also { if (!it) list.remove(c) }
    }

    fun clear() {
        list.clear()
        file.delete()
    }

    private fun save() = runCatching {
        val next = File(file.path + ".new")
        next.writeText(list.joinToString("") { "${it.time}\t${escape(it.question)}\t${escape(it.answer)}\n" })
        check(next.renameTo(file) || (file.delete() && next.renameTo(file)))
    }.isSuccess

    private companion object {
        const val MAX = 300
        const val MAX_REPEATED = 10

        fun escape(s: String) = s.replace("\\", "\\\\").replace("\n", "\\n").replace("\r", "\\r").replace("\t", "\\t")
        fun unescape(s: String) = Regex("\\\\(.)").replace(s) {
            when (val c = it.groupValues[1]) { "n" -> "\n"; "r" -> "\r"; "t" -> "\t"; else -> c }
        }

        fun parse(line: String): Chat? {
            val f = line.split('\t')
            return if (f.size == 3) Chat(f[0].toLongOrNull() ?: return null, unescape(f[1]), unescape(f[2])) else null
        }
    }
}
