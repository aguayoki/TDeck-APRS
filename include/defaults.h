#pragma once
#include <Arduino.h>

// Version del firmware (compartida con APRS-IS login y Debug Log; siempre sin prefijo 'v')
// Puede ser sobrescrita en pre-build por scripts/set_version.py via -DFW_VERSION
#ifndef FW_VERSION
#define FW_VERSION                  "0.2.0-beta.4"
#endif

// Identidad publica por defecto (editable en el T-Deck o via /config/tdeck.json)
#define PROJECT_NAME                "TDeck-APRS"
#define PROJECT_WEBSITE             "aguayoki.github.io/TDeck-APRS"
#define APRS_TOCALL                 "APZEAP"

#define DEFAULT_CALLSIGN            "N0CALL-7"
#define DEFAULT_APRS_COMMENT        "TDeck-APRS Hybrid"
#define LOCAL_UTC_OFFSET_HOURS      0
#define DEFAULT_UI_LANG             1   // 0=ES, 1=EN (English default for global release)

// Ubicacion manual neutra por defecto (sin coordenadas personales; 0/0 = sin fijar)
#define DEFAULT_MANUAL_LAT          0.0
#define DEFAULT_MANUAL_LON          0.0
#define DEFAULT_MANUAL_ALT_M        0.0f
#define DEFAULT_MANUAL_GRID         ""
#define DEFAULT_POS_AMBIGUITY       0   // 0=Exact, 1=~185m, 2=~1.8km, 3=~18.5km

// Campos opcionales de baliza APRS (bitmask) y presupuesto dinamico de comentario
#define BCN_FLD_COURSE_SPEED        0x01  // ccc/sss (7 B; APRS 1.0.1 coupled field)
#define BCN_FLD_ALTITUDE            0x02  // /A=xxxxxx (9 B)
#define BCN_FLD_POS_TAG             0x04  // [MAN]/[LGPS]/[NO-FIX] (max 9 B)
#define BCN_FLD_BATTERY             0x08  // 4.05V / 4.05V 96% / USB (6-10 B)
#define DEFAULT_BEACON_FIELDS_MASK  0x0F
#define DEFAULT_BEACON_CMT_EVERY_N  3
#define MAX_BEACON_INFO_BUDGET      94
#define MAX_BEACON_COMMENT_CAP      67

// Parametros fisicos base del modem LoRa APRS UHF (70 cm / 433 MHz)
#define DEFAULT_LORA_REGION_IDX     0   // 0=ITU R1, 1=ITU R2, 2=ITU R3, 3=CUSTOM
#define DEFAULT_LORA_CUSTOM_FREQ_MHZ 433.775f
#define LORA_BW_KHZ                 125.0f
#define LORA_SF                     12
#define LORA_CR                     5
#define LORA_SYNC_WORD              0x12

// Rutas (Path) RF APRS por defecto (0 = WIDE1-1, 1 = WIDE1-1,WIDE2-1)
#define DEFAULT_APRS_PATH           "WIDE1-1"
#define DEFAULT_APRS_SOS_PATH       "WIDE1-1,WIDE2-1"
#define DEFAULT_APRS_PATH_IDX       0

// Parametros de red APRS-IS y NTP
#define APRSIS_PORT                 14580
#define APRSIS_FILTER_KM            50
#define BEACON_INTERVAL_MS          120000
#define NTP_SERVER_1                "pool.ntp.org"
#define NTP_SERVER_2                "time.google.com"
