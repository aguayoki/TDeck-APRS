#pragma once
#include <Arduino.h>

// Version del firmware (compartida con APRS-IS login y Debug Log; siempre sin prefijo 'v')
// Puede ser sobrescrita en pre-build por scripts/set_version.py via -DFW_VERSION
#ifndef FW_VERSION
#define FW_VERSION                  "0.2.0-beta.3"
#endif

// Identidad publica por defecto (editable en el T-Deck o via /config/tdeck.json)
#define PROJECT_NAME                "TDeck-APRS"
#define PROJECT_WEBSITE             "aguayoki.github.io/TDeck-APRS"
#define APRS_TOCALL                 "APZEAP"

#define DEFAULT_CALLSIGN            "N0CALL-7"
#define DEFAULT_APRS_COMMENT        "TDeck-APRS Hybrid"
#define LOCAL_UTC_OFFSET_HOURS      0

// Ubicacion manual neutra por defecto (sin coordenadas personales; 0/0 = sin fijar)
#define DEFAULT_MANUAL_LAT          0.0
#define DEFAULT_MANUAL_LON          0.0
#define DEFAULT_MANUAL_ALT_M        0.0f
#define DEFAULT_MANUAL_GRID         ""
#define DEFAULT_POS_AMBIGUITY       0   // 0=Exacta, 1=~185m, 2=~1.8km, 3=~18.5km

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
