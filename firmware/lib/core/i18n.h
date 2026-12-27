#pragma once
#include <string>

// Interface language: English by default. Texts coming from the phone are not translated.
enum class Lang { En, Es, Count };

// X(id, English, Spanish). ASCII and Latin-1 only: that is what the fonts have.
#define I18N_TEXTS(X) \
    /* Tabs and subtabs */ \
    X(TabStat, "STAT", "ESTADO") X(TabMap, "MAP", "MAPA") \
    X(TabRadio, "RADIO", "RADIO") X(Sys, "SYSTEM", "SISTEMA") \
    X(Nav, "NAV", "RUTA") X(Stations, "STATIONS", "EMISORAS") X(Phone, "PHONE", "MÓVIL") \
    X(TabHealth, "HEALTH", "SALUD") X(TabWeather, "WEATHER", "CLIMA") X(TabAlerts, "ALERTS", "AVISOS") \
    X(Today, "TODAY", "HOY") X(Week, "WEEK", "SEMANA") X(Now, "NOW", "AHORA") X(Forecast, "FORECAST", "PREVISIÓN") \
    X(History, "HISTORY", "HISTORIAL") \
    X(NoAlerts, "NO ALERTS", "SIN AVISOS") \
    /* HEALTH */ \
    X(Water, "WATER", "AGUA") X(Coffee, "COFFEE", "CAFÉ") X(Beer, "BEER", "CERVEZA") X(Steps, "STEPS", "PASOS") \
    X(WeekTotal, "TOTAL %d", "TOTAL %d") X(WeekAverage, "%d.%d / DAY", "%d,%d / DÍA") \
    X(PrevWeek, "PREVIOUS WEEK %d", "SEMANA ANTERIOR %d") X(NoClock, "NO TIME YET", "SIN HORA") \
    X(NoClockHint, "Connect Wi-Fi or the phone first", "Conecta antes el Wi-Fi o el móvil") \
    /* WEATHER. Lists separated by | (see tr_item) */ \
    X(Weekdays, "SUN|MON|TUE|WED|THU|FRI|SAT", "DOM|LUN|MAR|MIÉ|JUE|VIE|SÁB") \
    X(WeekLetters, "S|M|T|W|T|F|S", "D|L|M|X|J|V|S") \
    X(Months, "JAN|FEB|MAR|APR|MAY|JUN|JUL|AUG|SEP|OCT|NOV|DEC", "ENE|FEB|MAR|ABR|MAY|JUN|JUL|AGO|SEP|OCT|NOV|DIC") \
    X(Conditions, "PARTLY CLOUDY|SUNNY|SNOW|RAIN|CLOUDY|STORM|WINDY|FOG|CLEAR", \
      "INTERVALOS|SOLEADO|NIEVE|LLUVIA|NUBLADO|TORMENTA|VIENTO|NIEBLA|DESPEJADO") \
    X(NoWeather, "NO WEATHER DATA", "SIN DATOS") X(KnobVolume, "KNOB = VOLUME", "PERILLA = VOLUMEN") \
    /* PC mode */ \
    X(PcFound, "COMPUTER DETECTED", "EQUIPO DETECTADO") X(MobileMode, "MOBILE MODE", "MODO MÓVIL") \
    X(PcMode, "PC MODE", "MODO PC") X(ViaUsb, "VIA USB CABLE", "POR CABLE USB") X(ViaBluetooth, "VIA BLUETOOTH", "POR BLUETOOTH") \
    X(Waiting, "Waiting for the PC", "Esperando al PC") \
    X(Mute, "MUTE", "SILENCIO") X(Exit, "EXIT", "SALIR") \
    /* STAT > SYSTEM */ \
    X(SysDisplay, "DISPLAY", "PANTALLA") X(SysKnob, "KNOB", "PERILLA") X(SysHaptics, "VIBRATION", "VIBRACIÓN") \
    X(SysSd, "SD CARD", "TARJETA SD") X(SysWifi, "WI-FI", "WI-FI") X(SysBluetooth, "BLUETOOTH", "BLUETOOTH") \
    X(SysMic, "MICROPHONE", "MICRÓFONO") X(SysAudio, "AUDIO", "AUDIO") X(SysLights, "RGB LIGHTS", "LUCES RGB") \
    X(Computer, "COMPUTER", "EQUIPO") \
    X(NoComputer, "NO COMPUTER DATA", "SIN DATOS DEL PC") \
    X(NoComputerHint, "Open Pip-Boy PC on your computer", "Abre Pip-Boy PC en tu equipo") \
    X(NetDown, "DOWN", "BAJA") X(NetUp, "UP", "SUBE") \
    /* RADIO */ \
    X(TapStation, "TAP = PLAY / STOP", "TOCA = OÍR / PARAR") X(Tuning, "TUNING", "SINTONIZANDO") \
    X(NoWifi, "NO WI-FI", "SIN WI-FI") \
    /* Quick panel */ \
    X(Settings, "SETTINGS", "AJUSTES") X(Brightness, "BRIGHTNESS", "BRILLO") X(Crt, "CRT", "CRT") \
    X(ThemeName, "THEME", "TEMA") X(Lights, "LIGHTS", "LUCES") X(Language, "LANGUAGE", "IDIOMA") \
    X(LanguageName, "ENGLISH", "ESPAÑOL") X(Green, "GREEN", "VERDE") X(Amber, "AMBER", "ÁMBAR") \
    X(LightsOff, "OFF", "NO") X(LightsSolid, "SOLID", "FIJAS") X(LightsPulse, "PULSE", "PULSO") \
    X(LightsSweep, "SWEEP", "BARRIDO") X(HoldBack, "HOLD = BACK", "MANTÉN = VOLVER") \
    X(Reset, "RESET", "RESTABLECER") X(HoldReset, "HOLD TO ERASE", "MANTÉN = BORRAR") X(Cancel, "CANCEL", "CANCELAR") \
    X(ResetBody, "Erases Wi-Fi, pairings and settings. The SD card and HEALTH stay.", \
      "Borra Wi-Fi, emparejamientos y ajustes. La tarjeta SD y SALUD se quedan.") \
    /* Keyboard and Wi-Fi networks */ \
    X(Space, "SPACE", "ESPACIO") X(Back, "BACK", "VOLVER") X(Scanning, "Scanning...", "Buscando...") \
    X(ScanAgain, "SCAN AGAIN", "BUSCAR OTRA VEZ") X(TapNetwork, "Tap a network", "Toca una red") \
    X(Connect, "CONNECT", "CONECTAR") X(Forget, "FORGET", "OLVIDAR") X(Saved, "Saved", "Guardada") \
    X(Connecting, "Connecting...", "Conectando...") X(BadPassword, "Check the password", "Revisa la clave") \
    X(ShortPassword, "At least 8 characters", "Al menos 8 caracteres") X(NotFound, "Network not found", "Red no encontrada") \
    X(NoAnswer, "No connection", "Sin conexión") X(NotSaved, "Connected, but not saved", "Conectada, pero sin guardar") \
    /* Status and notices */ \
    X(NoSd, "NO SD", "SIN SD") X(Connected, "Connected", "Conectado") X(Disconnected, "Disconnected", "Desconectado") \
    X(PairCode, "CODE %06u", "CLAVE %06u") X(PairHint, "Type it on your phone", "Escríbela en el móvil") \
    X(Call, "CALL", "LLAMADA") X(TwoBeeps, "Two beeps", "Dos pitidos") X(Recording, "RECORDING", "GRABANDO") \
    X(SpeakNow, "Speak now: 3 seconds", "Habla ahora: 3 segundos") X(Listen, "LISTEN", "ESCUCHA") \
    X(YourVoice, "Your voice in the headphones", "Tu voz en los auriculares") X(Failure, "ERROR", "ERROR") \
    X(SoundFailed, "The sound test failed", "La prueba de sonido falló") \
    /* Phone views */ \
    X(NoRoute, "NO ROUTE", "SIN RUTA") \
    X(StartRoute, "Start a route in Google Maps on your phone", "Inicia una ruta en Google Maps en el móvil") \
    X(NoMusic, "NO MUSIC", "SIN MÚSICA") X(Playing, "PLAYING", "SONANDO") X(Paused, "PAUSED", "EN PAUSA")

enum class Txt {
#define X(id, en, es) id,
    I18N_TEXTS(X)
#undef X
    Count
};

Lang language();
void set_language(Lang l);  // only changes tr(); to repaint the interface: shell_set_language()
Lang parse_language(const std::string& code);  // LANGUAGE in settings.txt; anything unknown is English
const char* tr(Txt id);  // a literal: the pointer is always valid
std::string tr_item(Txt list, int index);  // item of a |-separated list; "" if it does not exist
