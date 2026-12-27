#pragma once
#include <stdint.h>

// All UI strings strictly 7-bit ASCII (TFT_eSPI built-in GLCD font).
// Plain, user-friendly phrasing (RAM and SD are OK; avoid NVS/PSRAM/I2S/SX1262/etc.).
// Bottom buttons (size 2, 100px wide): max 8 chars!
struct UiStrings {
    const char* bootAllocRam;
    const char* bootGpsAudio;
    const char* bootCheckingSd;
    const char* bootSdSynced;
    const char* bootNoSd;
    const char* bootInitLora;
    const char* bootReady;
    const char* bootLoraMissing;

    const char* modeWalk;
    const char* modeBike;
    const char* modeDrive;
    const char* modeFixed;
    const char* toastModeFmt;

    const char* posNoPos;
    const char* posLastGps;
    const char* posManual;
    const char* posAutoGpsMan;
    const char* posManualFixed;
    const char* toastPosAuto;
    const char* toastPosManual;
    const char* toastSetManualFirst;

    const char* toastRfOnly;
    const char* toastHybRfMap;
    const char* toastHybrid;
    const char* toastIsLoraOn;
    const char* toastIsLoraSleep;
    const char* failNoPos;
    const char* failLoraSleep;
    const char* failIsDown;
    const char* failBothDown;
    const char* failTxGeneric;
    const char* bcnSent;
    const char* bcnSentMan;
    const char* bcnSentLgps;
    const char* bcnCooldown;
    const char* cfgCallFirst;

    const char* fltAllShort;
    const char* fltAllLong;
    const char* fltRfLong;
    const char* fltIsLong;
    const char* fltMsgLong;
    const char* fltObjLong;
    const char* fltWxLong;
    const char* toastFilterFmt;

    const char* lockedToast;
    const char* lockedBtn;
    const char* unlockedBtn;
    const char* scrNeedSd;
    const char* scrSavedFmt;
    const char* scrError;
    const char* tgtSet;
    const char* tgtCleared;
    const char* qsoStartFmt;
    const char* qsoCleared;
    const char* qsoBannerFmt;
    const char* qsoDelBtn;
    const char* qsoHint;

    const char* sosActiveBanner;
    const char* sosActivated;
    const char* sosCancelled;
    const char* sosTitle;
    const char* sosLine1;
    const char* sosLine2;
    const char* sosCancelBtn;
    const char* sosConfirmBtn;

    const char* btnMode;
    const char* btnMap;
    const char* btnMenu;
    const char* btnClose;
    const char* btnBack;
    const char* btnSleep;
    const char* btnFilter;
    const char* btnNew;
    const char* btnDelete;
    const char* btnPeer;
    const char* btnSend;
    const char* btnEdit;
    const char* btnSave;
    const char* btnCancel;
    const char* btnLive;
    const char* btnPause;

    const char* cfgCallBanner;
    const char* noCallTitle;
    const char* noCallSub;
    const char* wxHdrFmt;
    const char* wxRhPresFmt;
    const char* wxPresFmt;
    const char* wxHumFmt;
    const char* wxWindFmt;
    const char* wxNoWind;
    const char* wxLocalTitle;
    const char* wxWaiting;
    const char* hdgFmt;
    const char* modeFmt;
    const char* noCommentBcn;
    const char* noComment;
    const char* noEstFmt;
    const char* homeFilterHint;
    const char* waitingPackets;

    const char* menuItems[6];
    const char* menuChatsFmt;
    const char* menuNewFmt;
    const char* menuTxNow;
    const char* menuActive;
    const char* menuSosCancel;
    const char* menuSosStart;
    const char* loraSleepBadge;

    const char* listHdrFmt;
    const char* listEmptyHint;
    const char* modalMsg;
    const char* modalNoMsg;
    const char* modalTarget;
    const char* modalMap;
    const char* toastNoMsg;

    const char* mapNoTile;
    const char* mapNoSd;
    const char* mapFltAll;
    const char* mapHint;
    const char* mapCentered;
    const char* mapChatBtn;

    const char* inboxNewPeerHdr;
    const char* inboxEnterOpen;
    const char* inboxHdrFmt;
    const char* inboxEmpty1;
    const char* inboxEmpty1NoSd;
    const char* inboxEmpty2;
    const char* inboxDraftFmt;
    const char* inboxDeleted;
    const char* msgPeerHdr;
    const char* msgToFmt;
    const char* msgCntFmt;
    const char* msgMeFmt;
    const char* msgAckOk;
    const char* msgNoAck;
    const char* msgSending;
    const char* msgEmpty1;
    const char* msgEmpty1NoSd;
    const char* msgEmpty2;
    const char* msgTypePeer;
    const char* msgSent;
    const char* msgEmptyWarn;
    const char* msgLimitFmt;
    const char* newChatTitle;
    const char* newChatBotHelpFmt;
    const char* newChatApSpot;
    const char* newChatCustom;
    const char* presetBotHelpToastFmt;
    const char* presetHotgToast;
    const char* presetApSpotToast;

    const char* dbgNeedSd;
    const char* dbgSaveBtn;
    const char* dbgNoSdBtn;
    const char* dbgLogSavedFmt;
    const char* dbgLogErr;
    const char* dbgAll;
    const char* dbgPause;
    const char* dbgLive;
    const char* dbgClear;
    const char* dbgEmpty1;
    const char* dbgEmpty2;
    const char* dbgEmpty3;
    const char* dbgCleared;
    const char* dbgPausedToast;
    const char* dbgLiveToast;

    const char* wifiScanning;
    const char* wifiNoneFound;
    const char* wifiModalHdrFmt;

    const char* setLabels[49];
    const char* setSaved;
    const char* setSavedNoSd;
    const char* setGpsCopied;
    const char* setNoGpsPrev;
    const char* setSdImported;
    const char* setSdBackedUp;
    const char* setSdUnavailable;
    const char* setSdNoCard;
    const char* setGridOk;
    const char* setGridInvalid;
    const char* setFreqRangeErr;
    const char* setFreqWarnOob;
    const char* setFreqSaved;
    const char* setFixed;
    const char* setByMode;
    const char* setBase0;
    const char* setExact;
    const char* setUnset;
    const char* setClickCopy;
    const char* setScanNets;
    const char* setEmpty;
    const char* setConfigured;
    const char* setNoKey;
    const char* setActive;
    const char* setSearching;
    const char* setAll;
    const char* setMsgOnly;
    const char* setMute;
    const char* setNever;
    const char* setAuto;
    const char* setFixedWord;
    const char* setEveryFmt;
    const char* setEveryAll;
    const char* setHybridWord;
    const char* setEditingFmt;
    const char* setEditLimitFmt;
    const char* setSelHint;
    const char* setFooterFmt;
    const char* setFooterNoSdFmt;
    const char* setPwrLabels[4];
    const char* setPathLabels[2];
    const char* setRegCustom;
    const char* setCmtTrimmedFmt;
    const char* setLangEs;
    const char* setLangEn;
};

static const UiStrings kStrEs = {
    "Iniciando memoria RAM...", "Iniciando GPS y audio...",
    "Buscando tarjeta SD...", "SD lista (config cargada)",
    "Sin SD (chats solo en RAM)", "Iniciando radio LoRa...",
    "Sistema listo (LoRa UHF)", "Aviso: LoRa no detectado",
    "CAMINAR", "BICICLETA", "CONDUCIR", "EST. FIJA", "Modo: %s",
    "SIN POS", "Ult. GPS", "MANUAL", "Auto (GPS>Man)", "MANUAL FIJA",
    "Pos: AUTO (GPS)", "Pos: MANUAL FIJA", "Fija ubicacion manual primero",
    "SOLO RF (WiFi OFF)", "HYB RF (solo mapas WiFi)", "HIBRIDO (IS + resp. RF)",
    "APRS-IS (LoRa activa)", "APRS-IS (LoRa en reposo)",
    "Sin ubicacion valida", "LoRa en reposo", "APRS-IS desconectado",
    "LoRa en reposo e IS OFF", "Fallo TX (ver Debug)",
    "Baliza TX enviada", "Baliza TX (MANUAL)", "Baliza TX (Ult. GPS)",
    "Espera 2s entre balizas", "Configura tu indicativo primero",
    "TODAS", "TODAS", "SOLO RF", "APRS-IS", "CON CHAT", "OBJETOS", "CLIMA WX", "Filtro: %s",
    "Bloqueado: mant. trackball 1.5s", "BLOQUEADO (trackball 1.5s)", "DESBLOQUEADO",
    "Inserta SD para capturar", "Captura: %s", "Error al guardar captura",
    "Target fijado", "Target cancelado",
    "QSO inicio: %s UTC", "Hora QSO borrada", "QSO INICIO: %s UTC (%s L)", "[BORRAR]",
    "Toca la hora arriba para marcar inicio QSO",
    "SOS ACTIVO (TX 60s) - TOCAR PARA CANCELAR", "EMERGENCIA SOS ACTIVADA",
    "SOS CANCELADO - NORMALIZADO", "EMERGENCIA APRS SOS",
    "Enviara baliza EMERGENCY cada 60s", "por LoRa UHF (WIDE1-1,WIDE2-1) y APRS-IS.",
    "CANCELAR", "ACTIVAR SOS",
    "MODO", "MAPA", "MENU", "CERRAR", "ATRAS", "APAGAR", "FILTRO",
    "+ NUEVO", "BORRAR", "DEST.", "ENVIAR", "EDITAR", "GUARDAR", "CANCEL", "VIVO", "PAUSA",
    "CONFIGURA TU INDICATIVO EN MENU -> CONFIG", "SIN INDICATIVO (N0CALL)",
    "Configura en Menu -> Config", "CLIMA WX: %s (%s) [%s]",
    "Hum: %u%%  |  Pres: %.0f hPa", "Presion: %.0f hPa", "Humedad: %u%%",
    "Viento: %.0f km/h %s", "Viento: sin dato", "CLIMA LOCAL APRS (WX)",
    "Esperando baliza meteorologica cercana...", "RUMBO %03.0f %s", "MODO:%s (%s)",
    "Sin comentario en baliza", "Sin comentario", "Vacio [%s]",
    "Toca la capsula F: o tecla F para cambiar", "Esperando paquetes...",
    { "1. Estaciones", "2. Mensajeria", "3. Transmitir Baliza",
      "4. Configuracion", "5. EMERGENCIA SOS", "6. Debug Log" },
    "%u CHATS", "%u NUEVO", "TX AHORA", "ACTIVO", "5. CANCELAR SOS", "5. EMERGENCIA SOS",
    "LoRa REPOSO",
    "LISTA [%s: %d] - Clic: Opciones", "Izq/Der, FILTRO o tecla F para cambiar",
    "MENSAJE", "SIN MSG", "TARGET", "MAPA", "Estacion sin mensajeria",
    "Sin mapa aqui (WiFi baja auto)", "Mapa requiere SD (FAT32)", "F:TODAS", "L:Capa F:Flt Spc:GPS",
    "Mapa centrado en ubicacion", "CHAT",
    "NUEVO CHAT PARA: ", "  (Enter = Abrir)", "BANDEJA DE MENSAJES (%u chats) - Clic: Abrir",
    "No hay chats guardados.", "Sin SD: los chats duran en RAM.", "Pulsa + NUEVO o Clic para escribir a un bot",
    "Borrador: %.38s", "Conversacion borrada", "DESTINATARIO: ", "PARA: %s",
    "%u/%u (quedan %u)", "YO -> %s %s", "[ACK OK]", "[SIN ACK]", "[ENVIANDO]",
    "Chat con %s (guardado en SD).", "Chat con %s (solo RAM, sin SD).", "Escribe el mensaje y pulsa Enter.",
    "Escribe indicativo arriba", "Mensaje enviado", "Mensaje vacio",
    "Limite: %u car. (Enter=TX)", "NUEVO CHAT / SELECCIONAR BOT",
    "* %s (Bot: ? comandos)", "* APSPOT (Spot POTA/SOTA/WWFF)", "+ ESCRIBIR INDICATIVO LIBRE...",
    "%s ? listo (Enter=TX)", "APRSThursday listo (Enter=TX)", "APSPOT listo (Edita REF/QRG)",
    "Inserta SD para guardar log", "LOG -> SD", "SIN SD", "Log: %s", "Error guardando log", "TODO",
    "PAUSA", "VIVO", "LIMPIAR", "Sin eventos para este filtro.",
    "Trackball Arr/Abj: Scroll | I/D: Filtro", "Clic/Esp: Pausa | S: Guardar | D: Salir",
    "Log limpiado", "Debug PAUSADO", "Debug EN VIVO",
    "Escaneando redes WiFi...", "No se encontraron redes WiFi",
    "REDES WIFI -> GUARDAR EN RED %u (< >)",
    {
        "Idioma / Language", "Indicativo/SSID", "SSID por Modo",
        "SSID Caminar", "SSID Bicicleta", "SSID Conducir", "SSID Est. Fija",
        "Simbolo Caminar", "Simbolo Bicicleta", "Simbolo Conducir", "Simbolo Est. Fija",
        "Comentario APRS", "Texto RF cada", "Baliza: Rumbo/Vel", "Baliza: Altitud",
        "Baliza: [MAN/LGPS]", "Baliza: Bat/USB",
        "Origen Posicion", "Ambiguedad APRS", "Grid Maidenhead",
        "Latitud Manual", "Longitud Manual", "Altitud Manual", "Copiar GPS->Manual",
        "Modo Transporte", "Radio LoRa", "Region LoRa 70cm",
        "Frecuencia UHF", "Freq Custom MHz", "Potencia TX LoRa",
        "Path APRS", "Servidor APRS-IS", "WiFi Activo", "Escanear WiFi",
        "WiFi 1 SSID", "WiFi 1 Clave", "WiFi 2 SSID", "WiFi 2 Clave",
        "WiFi 3 SSID", "WiFi 3 Clave", "Capa Mapa", "API Key Mapas",
        "SmartBeaconing", "Alertas Sonoras", "Apagado Pantalla",
        "Brillo Pantalla", "Velocidad GPS", "Hora local (UTC)", "Sincronizar SD"
    },
    "Guardado en equipo y SD", "Guardado en equipo (sin SD)", "GPS copiado a Manual", "Sin fix GPS previo",
    "SD importada (cfg + capas)", "SD respaldada (cfg + capas)", "Inserta tarjeta SD (FAT32)",
    "[SIN SD]",
    "Grid -> Coordenadas OK", "Grid invalido (ej: JJ00aa)",
    "Rango 70cm: 420-450 MHz", "Fuera 430-440: revisa ROE/RX", "Freq custom guardada",
    "FIJO", "POR MODO", "BASE (0)", "Exacta", "sin fijar", "[CLIC COPIAR]",
    "[BUSCAR REDES]", "vacio", "OK", "sin clave", "ACTIVO", "BUSCANDO",
    "TODAS", "SOLO MSG", "SILENCIO", "NUNCA", "AUTO", "FIJO", "Cada %u", "Todas (1)", "HIBRIDO",
    "Editando %s", "Limite: %u car. (Enter=OK)", "< / > o Trackball: Cambiar | OK: Guardar",
    "Pass:%u | Clic/EDITAR: Cambiar | Reloj:%s", "Pass:%u | Reloj:%s | Sin SD (RAM)",
    { "10 dBm (Eco)", "14 dBm (Medio)", "17 dBm (Alto)", "22 dBm (Max)" },
    { "WIDE1-1 (Std)", "1-1, 2-1 (Rural)" },
    "CUSTOM 70cm", "Recortado a %u car.", "Espanol", "English"
};

static const UiStrings kStrEn = {
    "Starting RAM memory...", "Starting GPS & audio...",
    "Checking SD card...", "SD ready (config loaded)",
    "No SD (chats in RAM only)", "Starting LoRa radio...",
    "System ready (LoRa UHF)", "Warning: LoRa not detected",
    "WALK", "BIKE", "DRIVE", "FIXED", "Mode: %s",
    "NO FIX", "Last GPS", "MANUAL", "Auto (GPS>Man)", "MANUAL FIXED",
    "Pos: AUTO (GPS)", "Pos: MANUAL FIXED", "Set manual location first",
    "RF ONLY (WiFi OFF)", "HYB RF (WiFi maps only)", "HYBRID (IS + RF backup)",
    "APRS-IS (LoRa active)", "APRS-IS (LoRa asleep)",
    "No valid position", "LoRa asleep", "APRS-IS disconnected",
    "LoRa asleep & IS OFF", "TX failed (see Debug)",
    "Beacon TX sent", "Beacon TX (MANUAL)", "Beacon TX (Last GPS)",
    "Wait 2s between beacons", "Set your callsign first",
    "ALL", "ALL", "RF ONLY", "APRS-IS", "CAN MSG", "OBJECTS", "WEATHER", "Filter: %s",
    "Locked: hold trackball 1.5s", "LOCKED (trackball 1.5s)", "UNLOCKED",
    "Insert SD for screenshot", "Saved: %s", "Error saving screenshot",
    "Target set", "Target cleared",
    "QSO start: %s UTC", "QSO time cleared", "QSO START: %s UTC (%s L)", "[CLEAR]",
    "Tap top clock to mark QSO start time",
    "SOS ACTIVE (TX 60s) - TAP TO CANCEL", "SOS EMERGENCY ACTIVATED",
    "SOS CANCELLED - NORMAL", "APRS SOS EMERGENCY",
    "Sends EMERGENCY beacon every 60s via", "LoRa UHF (WIDE1-1,WIDE2-1) & APRS-IS.",
    "CANCEL", "SEND SOS",
    "MODE", "MAP", "MENU", "CLOSE", "BACK", "SLEEP", "FILTER",
    "+ NEW", "DELETE", "PEER", "SEND", "EDIT", "SAVE", "CANCEL", "LIVE", "PAUSE",
    "SET YOUR CALLSIGN IN MENU -> SETTINGS", "UNCONFIGURED (N0CALL)",
    "Set call in Menu -> Settings", "WX: %s (%s) [%s]",
    "RH: %u%%  |  Pres: %.0f hPa", "Pressure: %.0f hPa", "Humidity: %u%%",
    "Wind: %.0f km/h %s", "Wind: no data", "LOCAL APRS WEATHER (WX)",
    "Waiting for nearby WX beacon...", "HDG %03.0f %s", "MODE:%s (%s)",
    "No comment in beacon", "No comment", "None [%s]",
    "Tap F: pill or press F to change", "Waiting for packets...",
    { "1. Stations", "2. Messaging", "3. Send Beacon",
      "4. Settings", "5. SOS EMERGENCY", "6. Debug Log" },
    "%u CHATS", "%u NEW", "TX NOW", "ACTIVE", "5. CANCEL SOS", "5. SOS EMERGENCY",
    "LoRa SLEEP",
    "LIST [%s: %d] - Click: Actions", "L/R, FILTER or press F to change",
    "MESSAGE", "NO MSG", "TARGET", "MAP", "Station has no messaging",
    "No map here (WiFi auto-fetch)", "Map needs SD card (FAT32)", "F:ALL", "L:Lyr F:Flt Spc:GPS",
    "Map centered on position", "CHAT",
    "NEW CHAT FOR: ", "  (Enter = Open)", "MESSAGE INBOX (%u chats) - Click: Open",
    "No saved chats yet.", "No SD: chats stay in RAM only.", "Press + NEW or Click to chat with a bot",
    "Draft: %.41s", "Conversation deleted", "RECIPIENT: ", "TO: %s",
    "%u/%u (%u left)", "ME -> %s %s", "[ACK OK]", "[NO ACK]", "[SENDING]",
    "Chat with %s (saved on SD).", "Chat with %s (RAM only, no SD).", "Type message and press Enter.",
    "Type callsign above", "Message sent", "Empty message",
    "Limit: %u chars (Enter=TX)", "NEW CHAT / SELECT BOT",
    "* %s (Bot: ? commands)", "* APSPOT (POTA/SOTA/WWFF Spot)", "+ ENTER CUSTOM CALLSIGN...",
    "%s ? ready (Enter=TX)", "APRSThursday ready (Enter=TX)", "APSPOT ready (Edit REF/QRG)",
    "Insert SD to save log", "LOG -> SD", "NO SD", "Log: %s", "Error saving log", "ALL",
    "PAUSE", "LIVE", "CLEAR", "No events for this filter.",
    "Trackball Up/Dn: Scroll | L/R: Filter", "Click/Spc: Pause | S: Save | D: Exit",
    "Log cleared", "Debug PAUSED", "Debug LIVE",
    "Scanning WiFi networks...", "No WiFi networks found",
    "WIFI NETWORKS -> SAVE TO NET %u (< >)",
    {
        "Language / Idioma", "Callsign / SSID", "SSID by Mode",
        "SSID Walk", "SSID Bike", "SSID Drive", "SSID Fixed",
        "Symbol Walk", "Symbol Bike", "Symbol Drive", "Symbol Fixed",
        "APRS Comment", "RF Text Every", "Beacon: Course/Spd", "Beacon: Altitude",
        "Beacon: [MAN/LGPS]", "Beacon: Bat / USB",
        "Position Source", "APRS Ambiguity", "Maidenhead Grid",
        "Manual Latitude", "Manual Longitude", "Manual Altitude", "Copy GPS->Manual",
        "Transport Mode", "LoRa Radio", "LoRa 70cm Region",
        "UHF Frequency", "Custom Freq MHz", "LoRa TX Power",
        "APRS Path", "APRS-IS Server", "WiFi Power", "Scan WiFi",
        "WiFi 1 SSID", "WiFi 1 Pass", "WiFi 2 SSID", "WiFi 2 Pass",
        "WiFi 3 SSID", "WiFi 3 Pass", "Map Layer", "Map API Key",
        "SmartBeaconing", "Sound Alerts", "Screen Timeout",
        "Brightness", "GPS Speed", "UTC Offset", "Sync SD Card"
    },
    "Saved to device & SD", "Saved on device (no SD)", "GPS copied to Manual", "No prior GPS fix",
    "SD imported (cfg + layers)", "SD backed up (cfg + layers)", "Insert SD card (FAT32)",
    "[NO SD]",
    "Grid -> Coords OK", "Invalid Grid (e.g. JJ00aa)",
    "70cm range: 420-450 MHz", "Out 430-440: check RX/SWR", "Custom freq saved",
    "FIXED", "BY MODE", "BASE (0)", "Exact", "unset", "[CLICK COPY]",
    "[SCAN NETS]", "empty", "SAVED", "no key", "ON", "SCANNING",
    "ALL", "MSG ONLY", "MUTE", "NEVER", "AUTO", "FIXED", "Every %u", "Always (1)", "HYBRID",
    "Editing %s", "Limit: %u chars (Enter=OK)", "< / > or Trackball: Change | OK: Save",
    "Pass:%u | Click/EDIT: Change | Clock:%s", "Pass:%u | Clock:%s | No SD (RAM)",
    { "10 dBm (Eco)", "14 dBm (Med)", "17 dBm (High)", "22 dBm (Max)" },
    { "WIDE1-1 (Std)", "1-1, 2-1 (Rural)" },
    "CUSTOM 70cm", "Trimmed to %u chars", "Espanol", "English"
};

inline const UiStrings& uiStr(uint8_t lang) {
    return (lang == 0) ? kStrEs : kStrEn;
}
