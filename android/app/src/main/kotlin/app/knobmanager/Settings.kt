package app.knobmanager

import android.content.Context
import app.knobmanager.core.Place

/** What the app remembers. No notices, keys or passwords. */
class Settings(context: Context) {
    private val prefs = context.getSharedPreferences("settings", Context.MODE_PRIVATE)

    var knob: String? // Bluetooth address
        get() = prefs.getString("knob", null)
        set(v) = prefs.edit().putString("knob", v).apply()

    /** Rounded to about 1 km. */
    var place: Place?
        get() {
            val v = prefs.getString("place", null)?.split('\n') ?: return null
            return Place(v[0].toDoubleOrNull() ?: return null, v.getOrNull(1)?.toDoubleOrNull() ?: return null, v.getOrNull(2) ?: "")
        }
        set(p) = prefs.edit().putString("place", p?.let { "${it.lat}\n${it.lon}\n${it.name}" }).apply()

    /** Apps that have notified, by package, and the ones that must not reach the knob. */
    val seen: Set<String> get() = prefs.getStringSet("seen", emptySet())!!.toSet()
    val muted: Set<String> get() = prefs.getStringSet("muted", emptySet())!!.toSet()

    fun saw(app: String) {
        if (app !in seen) prefs.edit().putStringSet("seen", seen + app).apply()
    }

    fun mute(app: String, on: Boolean) =
        prefs.edit().putStringSet("muted", if (on) muted + app else muted - app).apply()
}
