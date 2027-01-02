package app.knobmanager.core

import java.time.LocalDate

/** What the knob counts. [setting] is the name that changes it; the steps cannot be changed. */
enum class Counter(val setting: String?) { WATER("water"), COFFEE("coffee"), BEER("beer"), STEPS(null) }

/** The knob's counters for seven days, the last one today. */
data class Week(val days: List<Day>) {
    data class Day(val date: LocalDate, val counts: List<Int>)

    val today get() = days.last()
    fun of(c: Counter) = days.map { it.counts[c.ordinal] }

    /** As it will be when the knob has heard of it. */
    fun add(c: Counter, delta: Int) = Week(days.dropLast(1) + today.copy(
        counts = today.counts.mapIndexed { i, n -> if (i == c.ordinal) (n + delta).coerceIn(0, 99) else n },
    ))

    companion object {
        /** Null while the knob does not know what day it is. */
        fun parse(text: String): Week? {
            val days = text.split(';').map { d ->
                val n = d.split(',').map { it.toIntOrNull() ?: return null }
                if (n.size != 1 + Counter.entries.size) return null
                Day(LocalDate.ofEpochDay(n[0].toLong()), n.drop(1))
            }
            return if (days.size == 7) Week(days) else null
        }
    }
}
