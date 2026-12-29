package app.knobmanager

import android.annotation.TargetApi
import android.content.Context
import android.content.pm.PackageManager
import android.health.connect.AggregateRecordsGroupedByPeriodResponse
import android.health.connect.AggregateRecordsRequest
import android.health.connect.AggregateRecordsResponse
import android.health.connect.HealthConnectException
import android.health.connect.HealthConnectManager
import android.health.connect.LocalTimeRangeFilter
import android.health.connect.ReadRecordsRequestUsingFilters
import android.health.connect.ReadRecordsResponse
import android.health.connect.datatypes.AggregationType
import android.health.connect.datatypes.DistanceRecord
import android.health.connect.datatypes.HeartRateRecord
import android.health.connect.datatypes.SleepSessionRecord
import android.health.connect.datatypes.StepsRecord
import android.health.connect.datatypes.TotalCaloriesBurnedRecord
import android.os.Build
import android.os.OutcomeReceiver
import app.knobmanager.core.Health
import java.time.LocalDate
import java.time.LocalDateTime
import java.time.Period
import java.util.concurrent.CompletableFuture
import java.util.concurrent.Executors
import java.util.concurrent.TimeUnit

/** Steps of 14 days and today's figures, from Health Connect. Each one is optional: the user chooses what to allow. */
object HealthReader {
    val supported get() = Build.VERSION.SDK_INT >= 34
    private const val PREFIX = "android.permission.health."
    val figures = listOf("READ_STEPS", "READ_DISTANCE", "READ_TOTAL_CALORIES_BURNED", "READ_HEART_RATE", "READ_SLEEP").map { PREFIX + it }
    const val BACKGROUND = PREFIX + "READ_HEALTH_DATA_IN_BACKGROUND" // Android 15; on 14 it only reads with the app open
    private const val DAYS = 14

    private val worker = Executors.newSingleThreadExecutor()

    fun allowed(c: Context, permission: String) = c.checkSelfPermission(permission) == PackageManager.PERMISSION_GRANTED
    fun any(c: Context) = supported && figures.any { allowed(c, it) }

    fun refresh(c: Context) {
        if (!any(c)) return
        val app = c.applicationContext
        worker.execute {
            val h = runCatching { read(app) }.getOrNull() ?: return@execute
            Hub.post { health(h) }
        }
    }

    @TargetApi(34)
    private fun read(c: Context): Health? {
        val hc = c.getSystemService(HealthConnectManager::class.java) ?: return null
        val now = LocalDateTime.now()
        val today = LocalDate.now()
        val midnight = today.atStartOfDay()
        // In the background without permission everything fails: then nothing is sent, rather than zeros.
        val steps = steps(hc, midnight.minusDays(DAYS - 1L), midnight.plusDays(1))
        val metres = total(hc, DistanceRecord.DISTANCE_TOTAL, midnight, now)?.inMeters?.toLong()
        val kcal = total(hc, TotalCaloriesBurnedRecord.ENERGY_TOTAL, midnight, now)?.let { (it.inCalories / 1000).toLong() }
        val sleep = total(hc, SleepSessionRecord.SLEEP_DURATION_TOTAL, midnight.minusHours(6), now)?.let { it / 60_000 }
        val heart = lastBeat(hc, midnight, now)
        if (steps.isEmpty() && metres == null && kcal == null && sleep == null && heart == null) return null
        return Health(today, steps, metres, kcal, heart, sleep)
    }

    @TargetApi(34)
    private fun range(from: LocalDateTime, to: LocalDateTime) = LocalTimeRangeFilter.Builder().setStartTime(from).setEndTime(to).build()

    @TargetApi(34)
    private fun steps(hc: HealthConnectManager, from: LocalDateTime, to: LocalDateTime): Map<LocalDate, Long> {
        val type = StepsRecord.STEPS_COUNT_TOTAL
        val request = AggregateRecordsRequest.Builder<Long>(range(from, to)).addAggregationType(type).build()
        val answer = Answer<List<AggregateRecordsGroupedByPeriodResponse<Long>>>()
        return ask(answer) { hc.aggregateGroupByPeriod(request, Period.ofDays(1), Runnable::run, answer) }.orEmpty()
            .mapNotNull { day -> day.get(type)?.let { day.startTime.toLocalDate() to it } }.toMap()
    }

    @TargetApi(34)
    private fun <T : Any> total(hc: HealthConnectManager, type: AggregationType<T>, from: LocalDateTime, to: LocalDateTime): T? {
        val request = AggregateRecordsRequest.Builder<T>(range(from, to)).addAggregationType(type).build()
        val answer = Answer<AggregateRecordsResponse<T>>()
        return ask(answer) { hc.aggregate(request, Runnable::run, answer) }?.get(type)
    }

    @TargetApi(34)
    private fun lastBeat(hc: HealthConnectManager, from: LocalDateTime, to: LocalDateTime): Long? {
        val request = ReadRecordsRequestUsingFilters.Builder(HeartRateRecord::class.java)
            .setTimeRangeFilter(range(from, to)).setAscending(false).setPageSize(1).build()
        val answer = Answer<ReadRecordsResponse<HeartRateRecord>>()
        return ask(answer) { hc.readRecords(request, Runnable::run, answer) }
            ?.records?.firstOrNull()?.samples?.maxByOrNull { it.time }?.beatsPerMinute
    }

    /** Null if it is not allowed, there is no data or it takes too long. */
    @TargetApi(34)
    private fun <T : Any> ask(answer: Answer<T>, start: () -> Unit): T? = runCatching {
        start()
        answer.future.get(10, TimeUnit.SECONDS)
    }.getOrNull()

    @TargetApi(34)
    private class Answer<T : Any> : OutcomeReceiver<T, HealthConnectException> {
        val future = CompletableFuture<T>()
        override fun onResult(result: T) { future.complete(result) }
        override fun onError(error: HealthConnectException) { future.completeExceptionally(error) }
    }
}
