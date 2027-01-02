package app.knobmanager

import java.util.Locale

/** Everything the app says, in English and, on phones in Spanish, in Spanish. */
class Texts private constructor(private val es: Boolean) {
    private fun t(en: String, es: String) = if (this.es) es else en

    val knob = t("KNOB", "KNOB")
    val alerts = t("ALERTS", "AVISOS")
    val stats = t("STATS", "ESTADO")
    val radio = "RADIO"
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
    val today = t("TODAY", "HOY")
    val counters = t("Water|Coffee|Beer|Steps", "Agua|Café|Cerveza|Pasos").split("|")
    val less = t("one less", "uno menos")
    val more = t("one more", "uno más")
    val lastDays = t("LAST 7 DAYS", "ÚLTIMOS 7 DÍAS")
    val show = t("Show", "Ver")
    val total = t("Total", "Total")
    val perDay = t("A day", "Al día")
    val noDate = t("The knob does not know what day it is yet.", "El knob todavía no sabe qué día es.")
    val body = t("BODY", "CUERPO")
    val refresh = t("REFRESH", "ACTUALIZAR")

    val weatherWhy = t(
        "The place goes to Open-Meteo rounded to about 1 km, and to the knob. Without permission, the knob uses the place of its own settings.",
        "El lugar va a Open-Meteo redondeado a 1 km, y al knob. Sin permiso, el knob usa el lugar de sus propios ajustes.",
    )
    val location = t("Approximate location", "Ubicación aproximada")
    val gettingWeather = t("Getting the forecast…", "Buscando la previsión…")
    val noWeather = t(
        "The forecast did not arrive. Check that the phone has internet and its location turned on; the app tries again when you open it.",
        "La previsión no llegó. Revisa que el móvil tenga internet y la ubicación encendida; la app lo intenta otra vez al abrirla.",
    )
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
    val aiReady = t("Ready", "Lista")
    val aiReadyLong = t("THE AI IS READY", "LA IA ESTÁ LISTA")
    val aiMissing = t("THE KNOB HAS NO KEY YET", "EL KNOB AÚN NO TIENE CLAVE")
    val keyOk = t("The knob has stored the key.", "El knob ha guardado la clave.")
    val keyBad = t("The knob did not accept it. Copy it again.", "El knob no la aceptó. Cópiala otra vez.")

    val changeKey = t("CHANGE KEY", "CAMBIAR CLAVE")
    val aiHow = t(
        "On the knob, open AI, tap the top of the screen and talk.",
        "En el knob, abre IA, toca la parte de arriba de la pantalla y habla.",
    )
    val aiNeedsWifi = t("The knob needs Wi-Fi to talk to the AI.", "El knob necesita Wi-Fi para hablar con la IA.")
    val history = t("CHAT HISTORY", "HISTORIAL")
    val keepChats = t("Keep the chats", "Guardar los chats")
    val historyWhy = t(
        "What you and the AI say on the knob is kept only on this phone, without a copy in the cloud.",
        "Lo que tú y la IA dicen en el knob se guarda solo en este móvil, sin copia en la nube.",
    )
    val noChats = t("No chats yet.", "Todavía no hay chats.")
    val older = t("SHOW OLDER ONES", "VER MÁS ANTIGUOS")
    val deleteChats = t("DELETE ALL", "BORRAR TODO")
    val deleteSure = t("TAP AGAIN TO DELETE ALL", "TOCA OTRA VEZ PARA BORRAR TODO")

    val online = t("THE KNOB IS ONLINE", "EL KNOB ESTÁ EN LÍNEA")
    val offline = t("THE KNOB HAS NO WI-FI", "EL KNOB NO TIENE WI-FI")
    val knobAway = t(
        "The phone is looking for the knob. Turn it on and keep it near: it connects by itself.",
        "El móvil está buscando el knob. Enciéndelo y tenlo cerca: se conecta solo.",
    )
    val otherWifi = t("USE ANOTHER WI-FI", "USAR OTRO WI-FI")
    val cancel = t("CANCEL", "CANCELAR")
    val oldKnob = t("This needs a newer version of the knob's software.", "Esto necesita una versión más nueva del programa del knob.")
    val askingKnob = t("Asking the knob…", "Preguntando al knob…")
    val findKnob = t("FIND THE KNOB", "ENCONTRAR EL KNOB")
    val beep = t("MAKE IT BEEP", "HACER QUE SUENE")
    val stop = t("STOP", "PARAR")
    val findPhoneHow = t(
        "To find the phone from the knob: STAT, SYSTEM, FIND PHONE.",
        "Para encontrar el móvil desde el knob: ESTADO, SISTEMA, BUSCAR MÓVIL.",
    )
    val findPhone = t("Find the phone", "Encontrar el móvil")
    val ringing = t("The knob is looking for this phone", "El knob está buscando este móvil")
    val stopRinging = t("STOP RINGING", "PARAR EL SONIDO")
    val software = t("SOFTWARE", "PROGRAMA")
    val version = t("Version", "Versión")
    val updateCheck = t("LOOK FOR UPDATES", "BUSCAR ACTUALIZACIONES")
    val updateChecking = t("Looking for updates…", "Buscando actualizaciones…")
    val updateLatest = t("It has the latest version.", "Tiene la última versión.")
    val updateNew = t("New version:", "Versión nueva:")
    val updateHow = t(
        "It takes a few minutes over Wi-Fi. Leave the knob on, better with the cable plugged in.",
        "Tarda unos minutos por Wi-Fi. Deja el knob encendido, mejor con el cable puesto.",
    )
    val updateInstall = t("INSTALL", "INSTALAR")
    val updateGetting = t("Downloading…", "Descargando…")
    val updateWriting = t("Installing…", "Instalando…")
    val updateRestarting = t("The knob is restarting with the new version.", "El knob se reinicia con la versión nueva.")
    val updateFailed = t("It did not work. The knob goes on with its version.", "No funcionó. El knob sigue con su versión.")

    val state = t("STATE", "ESTADO")
    val ram = "RAM"
    val bigRam = t("Large memory", "Memoria grande")
    val freeWord = t("free", "libres")
    val program = t("Program", "Programa")
    val card = t("SD card", "Tarjeta SD")
    val signal = t("Signal", "Señal")
    val signals = t("Weak|Good|Strong", "Débil|Buena|Fuerte").split("|")
    val phone = t("Phone", "Móvil")
    val phoneAndPc = t("Phone + PC", "Móvil + PC")
    val uptime = t("On for", "Encendido")
    val controls = t("CONTROLS", "CONTROLES")
    val brightness = t("Brightness", "Brillo")
    val tvEffect = t("TV effect", "Efecto TV")
    val theme = t("Theme", "Tema")
    val amber = t("Amber", "Ámbar")
    val green = t("Green", "Verde")
    val lights = t("Lights", "Luces")
    val lightModes = t("Off|Solid|Pulse|Sweep", "No|Fijas|Pulso|Barrido").split("|")
    val language = t("Language", "Idioma")
    val restart = t("RESTART THE KNOB", "REINICIAR EL KNOB")
    val restartSure = t("TAP AGAIN TO RESTART", "TOCA OTRA VEZ PARA REINICIAR")
    val quiet = t("Do not disturb", "No molestar")
    val from = t("From", "Desde")
    val to = t("To", "Hasta")
    val quietWhy = t(
        "In those hours notices go straight to the knob's history. Calls still show.",
        "En esas horas los avisos van directos al historial del knob. Las llamadas sí salen.",
    )

    val play = t("PLAY", "OÍR")
    val radioHow = t("It plays on the knob. Turn the knob to change the volume.", "Suena en el knob. Gira el knob para cambiar el volumen.")
    val radioNeedsWifi = t("The knob needs Wi-Fi for the radio.", "El knob necesita Wi-Fi para la radio.")
    val editStations = t("CHANGE THE LIST", "CAMBIAR LA LISTA")
    val moveUp = t("Move up", "Subir")
    val remove = t("Remove", "Quitar")
    val addStation = t("ADD A STATION", "AÑADIR UNA EMISORA")
    val stationRules = t(
        "The address of an MP3 stream that starts with http:// (the knob cannot play https).",
        "La dirección de una emisión en MP3 que empiece por http:// (el knob no puede con https).",
    )
    val stationName = t("Name", "Nombre")
    val stationUrl = t("Address (http://…)", "Dirección (http://…)")
    val stationBad = t("It needs a name and an address that starts with http://", "Hacen falta un nombre y una dirección que empiece por http://")
    val stationsRefused = t("The knob did not accept the list.", "El knob no aceptó la lista.")
    val add = t("ADD", "AÑADIR")
    val originalStations = t("BACK TO THE ORIGINAL ONES", "VOLVER A LAS ORIGINALES")
    val originalSure = t("TAP AGAIN TO REPLACE THE LIST", "TOCA OTRA VEZ PARA CAMBIAR LA LISTA")
    val done = t("DONE", "LISTO")

    val serviceName = t("Link with the knob", "Conexión con el knob")
    val now = t("Now", "Ahora")

    companion object {
        val current: Texts get() = Texts(Locale.getDefault().language == "es")
    }
}
