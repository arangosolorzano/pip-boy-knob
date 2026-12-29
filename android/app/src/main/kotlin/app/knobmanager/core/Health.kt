package app.knobmanager.core

import java.time.LocalDate

/** Null: not known, or not allowed by the user. */
data class Health(
    val day: LocalDate,
    val steps: Map<LocalDate, Long> = emptyMap(),
    val metres: Long? = null,
    val kcal: Long? = null,
    val heart: Long? = null,
    val sleepMinutes: Long? = null,
) {
    fun message(): Message {
        var m = Message(ToKnob.HEALTH)
        if (steps.isNotEmpty()) m = m.put(1, steps.toSortedMap().entries.joinToString(";") { "${it.key.toEpochDay()},${it.value}" })
        m = m.put(2, day.toEpochDay())
        metres?.let { m = m.put(3, it) }
        kcal?.let { m = m.put(4, it) }
        heart?.let { m = m.put(5, it) }
        sleepMinutes?.let { m = m.put(6, it) }
        return m
    }
}
