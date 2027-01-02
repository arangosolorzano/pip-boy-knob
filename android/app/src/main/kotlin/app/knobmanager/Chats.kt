package app.knobmanager

import android.content.Context
import app.knobmanager.core.ChatLog
import java.io.File

/** The only history of chats of the app, in a folder that Android leaves out of its backups. Main thread only. */
object Chats {
    private var log: ChatLog? = null

    fun of(c: Context) = log ?: ChatLog(File(c.noBackupFilesDir, "chats")).also { log = it }

    /** For the tests: each one starts an app again. */
    fun close() {
        log = null
    }
}
