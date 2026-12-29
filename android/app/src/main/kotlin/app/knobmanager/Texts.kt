package app.knobmanager

import java.util.Locale

/** Everything the app says, in English and, on phones in Spanish, in Spanish. */
class Texts private constructor(private val es: Boolean) {
    private fun t(en: String, es: String) = if (this.es) es else en

    val knob = t("KNOB", "KNOB")
    val alerts = t("ALERTS", "AVISOS")
    val health = t("HEALTH", "SALUD")
    val weather = t("WEATHER", "CLIMA")
    val ai = t("AI", "IA")

    val connected = t("CONNECTED", "CONECTADO")
    val searching = t("LOOKING FOR THE KNOB", "BUSCANDO EL KNOB")
    val notPaired = t("NO KNOB YET", "SIN KNOB TODAVÍA")
    val bluetoothOff = t("BLUETOOTH IS OFF", "BLUETOOTH APAGADO")
    val needsUpdate = t("THIS KNOB NEEDS A NEWER FIRMWARE", "ESTE KNOB NECESITA UN FIRMWARE MÁS NUEVO")
    val pair = t("CONNECT THE KNOB", "CONECTAR EL KNOB")
    val pairHint = t(
        "Turn the knob on and keep it near. If the phone asks for a code, type the six digits on the knob's screen.",
        "Enciende el knob y tenlo cerca. Si el móvil pide una clave, escribe los seis números de la pantalla del knob.",
    )
    val forget = t("USE ANOTHER KNOB", "USAR OTRO KNOB")
    val battery = t("Battery", "Batería")
    val onUsb = t("on USB", "por USB")
    val wifi = "Wi-Fi"
    val yes = t("Yes", "Sí")
    val no = "No"
    val allow = t("ALLOW", "PERMITIR")
    val allowed = t("Allowed", "Permitido")
    val bluetooth = "Bluetooth"
    val bluetoothWhy = t("To talk to the knob.", "Para hablar con el knob.")
    val wifiTitle = t("WI-FI FOR THE KNOB", "WI-FI PARA EL KNOB")
    val wifiWhy = t(
        "The knob uses it for the weather, the radio and the AI. 2.4 GHz networks only.",
        "El knob la usa para el clima, la radio y la IA. Solo redes de 2,4 GHz.",
    )
    val network = t("Network name", "Nombre de la red")
    val password = t("Password", "Clave")
    val send = t("SEND TO THE KNOB", "ENVIAR AL KNOB")
    val sent = t("Sent. Waiting for the knob…", "Enviada. Esperando al knob…")
    val wifiOk = t("The knob is on that network.", "El knob ya está en esa red.")
    val wifiBad = t("The knob could not connect. Check the name and the password.", "El knob no pudo conectar. Revisa el nombre y la clave.")
    val connectFirst = t("Connect the knob first.", "Conecta antes el knob.")

    val alertsWhy = t(
        "Notifications, calls, music and Google Maps directions reach the knob through Android's notification access. They go only to the knob: this app stores none of them.",
        "Los avisos, las llamadas, la música y las rutas de Google Maps llegan al knob con el acceso a notificaciones de Android. Solo van al knob: esta app no guarda ninguno.",
    )
    val alertsBlocked = t(
        "If Android says the setting is restricted: open the app's information, tap the three dots and choose “Allow restricted settings”.",
        "Si Android dice que el ajuste está restringido: abre la información de la app, toca los tres puntos y elige «Permitir ajustes restringidos».",
    )
    val appInfo = t("APP INFORMATION", "INFORMACIÓN DE LA APP")
    val whichApps = t("WHICH APPS", "QUÉ APPS")
    val noAppsYet = t("Apps appear here when they first notify.", "Las apps aparecen aquí cuando avisan por primera vez.")
    val test = t("SEND A TEST NOTICE", "ENVIAR UN AVISO DE PRUEBA")
    val testTitle = t("Test", "Prueba")
    val testText = t("The knob hears you", "El knob te oye")

    val healthWhy = t(
        "Steps, distance, energy, heart rate and sleep are read from Health Connect, where Samsung Health, Google Health and others keep them. They go only to the knob.",
        "Los pasos, la distancia, la energía, el pulso y el sueño se leen de Health Connect, donde los guardan Samsung Health, Google Health y otras. Solo van al knob.",
    )
    val healthOld = t("This needs Android 14 or later.", "Esto necesita Android 14 o posterior.")
    val healthEmpty = t(
        "Nothing for today yet. In your health app, turn on sharing with Health Connect.",
        "Todavía no hay nada de hoy. En tu app de salud, activa compartir con Health Connect.",
    )
    val background = t("In the background", "En segundo plano")
    val steps = t("Steps", "Pasos")
    val distance = t("Distance", "Distancia")
    val energy = t("Energy", "Energía")
    val heart = t("Heart rate", "Pulso")
    val sleep = t("Sleep", "Sueño")
    val refresh = t("REFRESH", "ACTUALIZAR")

    val weatherWhy = t(
        "The place goes to Open-Meteo rounded to about 1 km, and to the knob. Without permission, the knob uses the place of its own settings.",
        "El lugar va a Open-Meteo redondeado a 1 km, y al knob. Sin permiso, el knob usa el lugar de sus propios ajustes.",
    )
    val location = t("Approximate location", "Ubicación aproximada")
    val noWeather = t("No forecast yet.", "Todavía no hay previsión.")
    val weekdays = t("SUN MON TUE WED THU FRI SAT", "DOM LUN MAR MIÉ JUE VIE SÁB").split(" ")
    val skies = t(
        "Partly cloudy|Sunny|Snow|Rain|Cloudy|Storm|Windy|Fog|Clear",
        "Intervalos|Soleado|Nieve|Lluvia|Nublado|Tormenta|Viento|Niebla|Despejado",
    ).split("|")

    val aiWhy = t(
        "The knob talks to Gemini by itself, over Wi-Fi. It needs a key, which is free. With a free key, Google may use what you say to improve its products.",
        "El knob habla con Gemini por sí mismo, por Wi-Fi. Necesita una clave, que es gratis. Con una clave gratis, Google puede usar lo que digas para mejorar sus productos.",
    )
    val getKey = t("GET A KEY", "CONSEGUIR UNA CLAVE")
    val key = t("Gemini key", "Clave de Gemini")
    val keyStored = t("The key goes to the knob over the encrypted link and stays there. This app does not keep it.",
        "La clave va al knob por la conexión cifrada y se queda ahí. Esta app no la guarda.")
    val aiReady = t("The knob has a key.", "El knob tiene una clave.")
    val aiMissing = t("The knob has no key.", "El knob no tiene clave.")
    val keyOk = t("The knob has stored the key.", "El knob ha guardado la clave.")
    val keyBad = t("The knob did not accept it. Copy it again.", "El knob no la aceptó. Cópiala otra vez.")

    val serviceName = t("Link with the knob", "Conexión con el knob")
    val now = t("Now", "Ahora")

    companion object {
        val current: Texts get() = Texts(Locale.getDefault().language == "es")
    }
}
