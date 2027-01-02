package app.knobmanager

import android.Manifest
import android.annotation.SuppressLint
import android.content.Context
import android.content.pm.PackageManager
import android.location.Geocoder
import android.location.Location
import android.location.LocationManager
import android.os.Build
import android.os.CancellationSignal
import app.knobmanager.core.Forecast
import app.knobmanager.core.Place
import java.net.HttpURLConnection
import java.net.URL
import java.util.concurrent.Executors

/** The phone's approximate place, taken while the app is open, and its forecast from Open-Meteo. */
object Weather {
    private val worker = Executors.newSingleThreadExecutor()

    fun allowed(c: Context) =
        c.checkSelfPermission(Manifest.permission.ACCESS_COARSE_LOCATION) == PackageManager.PERMISSION_GRANTED

    /** With the app open: Android does not give the place to one in the background. */
    @SuppressLint("MissingPermission")
    fun locate(c: Context) {
        if (!allowed(c)) return
        val app = c.applicationContext
        val places = app.getSystemService(LocationManager::class.java) ?: return
        val by = listOf("fused", LocationManager.NETWORK_PROVIDER).firstOrNull { it in places.allProviders } ?: return
        runCatching {
            if (Build.VERSION.SDK_INT >= 30) places.getCurrentLocation(by, CancellationSignal(), worker) { if (it != null) found(app, it) else Hub.post { noWeather() } }
            else places.getLastKnownLocation(by)?.let { l -> worker.execute { found(app, l) } }
        }
    }

    fun refresh(c: Context) {
        val place = Settings(c).place ?: return
        worker.execute { ask(c.applicationContext, place) }
    }

    @Suppress("DEPRECATION") // the new one is only for Android 13 and later, and this is already in the background
    private fun found(c: Context, l: Location) {
        val here = Place(l.latitude, l.longitude, "")
        val lat = here.lat.toDouble()
        val lon = here.lon.toDouble()
        val a = runCatching { Geocoder(c).getFromLocation(lat, lon, 1) }.getOrNull()?.firstOrNull()
        val place = Place(lat, lon, a?.locality ?: a?.subLocality ?: a?.subAdminArea ?: "")
        Settings(c).place = place
        ask(c, place)
    }

    private fun ask(c: Context, place: Place) {
        val f = runCatching {
            val web = URL(Forecast.url(place)).openConnection() as HttpURLConnection
            web.connectTimeout = 10_000
            web.readTimeout = 10_000
            try {
                if (web.responseCode == 200) Forecast.parse(web.inputStream.bufferedReader().readText()) else null
            } finally {
                web.disconnect()
            }
        }.getOrNull()
        if (f != null) Settings(c).forecast = f
        Hub.post { weather(f, place) }
    }
}
