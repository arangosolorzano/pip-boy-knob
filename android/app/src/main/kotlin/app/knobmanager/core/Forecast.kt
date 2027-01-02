package app.knobmanager.core

import java.time.LocalDate
import java.util.Locale
import kotlin.math.roundToInt

data class Place(val latitude: Double, val longitude: Double, val name: String) {
    /** To about 1 km: nobody needs to know more to give a forecast. */
    val lat: String get() = "%.2f".format(Locale.ROOT, latitude)
    val lon: String get() = "%.2f".format(Locale.ROOT, longitude)

    fun message() = Message(ToKnob.PLACE).put(1, lat).put(2, lon).put(3, name)
}

/** From Open-Meteo, in the same short text format the knob reads. */
data class Forecast(val days: List<Day>) {
    /** [weekday] 0 is Sunday; [icon] is the position in [SKIES]. */
    data class Day(val weekday: Int, val icon: Int, val now: Int, val high: Int, val low: Int)

    fun message(place: String) = Message(ToKnob.WEATHER).put(1, place)
        .put(2, text())

    fun text() = days.joinToString(";") { "${it.weekday},${it.icon},${it.now},${it.high},${it.low}" }

    companion object {
        const val SKIES = 9

        fun fromText(text: String): Forecast? {
            val days = text.split(';').map { day ->
                val n = day.split(',').map { it.toIntOrNull() ?: return null }
                if (n.size != 5 || n[0] !in 0..6 || n[1] !in 0 until SKIES) return null
                Day(n[0], n[1], n[2], n[3], n[4])
            }
            return Forecast(days)
        }

        fun url(p: Place) = "https://api.open-meteo.com/v1/forecast?latitude=${p.lat}&longitude=${p.lon}" +
            "&current=temperature_2m,weather_code,is_day&daily=weather_code,temperature_2m_max,temperature_2m_min" +
            "&forecast_days=7&timezone=auto&format=csv"

        /** The knob's icon for a WMO weather code. */
        fun icon(code: Int, day: Boolean = true) = when (code) {
            0, 1 -> if (day) 1 else 8
            2 -> 0
            3 -> 4
            45, 48 -> 7
            in 71..77, 85, 86 -> 2
            in 95..99 -> 5
            in 51..67, in 80..82 -> 3
            else -> 4
        }

        fun parse(csv: String): Forecast? {
            val tables = csv.replace("\r", "").split("\n\n").map { it.trim().lines() }
            val current = tables.firstOrNull { it[0].startsWith("time,temperature_2m") }?.getOrNull(1)?.split(",") ?: return null
            val daily = tables.firstOrNull { it[0].startsWith("time,weather_code") }?.drop(1) ?: return null
            val now = current.getOrNull(1)?.toDoubleOrNull()?.roundToInt() ?: return null
            val code = current.getOrNull(2)?.toDoubleOrNull()?.toInt() ?: return null
            val light = current.getOrNull(3)?.trim() != "0"
            val days = daily.take(7).mapIndexedNotNull { i, line ->
                val v = line.split(",")
                val date = runCatching { LocalDate.parse(v[0]) }.getOrNull() ?: return@mapIndexedNotNull null
                val high = v.getOrNull(2)?.toDoubleOrNull()?.roundToInt() ?: return@mapIndexedNotNull null
                val low = v.getOrNull(3)?.toDoubleOrNull()?.roundToInt() ?: return@mapIndexedNotNull null
                val dayCode = v.getOrNull(1)?.toDoubleOrNull()?.toInt() ?: return@mapIndexedNotNull null
                Day(date.dayOfWeek.value % 7, if (i == 0) icon(code, light) else icon(dayCode), if (i == 0) now else high, high, low)
            }
            return if (days.isEmpty()) null else Forecast(days)
        }
    }
}
