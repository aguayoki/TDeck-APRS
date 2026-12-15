#pragma once
#include <Arduino.h>

// Identidad pública por defecto (editable en el T-Deck o vía /config/tdeck.json)
#define PROJECT_NAME            "CA3EAP T-Deck"
#define PROJECT_WEBSITE         "3eap.cl"
#define APRS_TOCALL             "APZEAP"

#define DEFAULT_CALLSIGN        "N0CALL-7"
#define DEFAULT_APRS_COMMENT    "CA3EAP T-Deck APRS Hybrid"
#define LOCAL_UTC_OFFSET_HOURS  -3

// Ubicación manual neutra por defecto (FF46qn)
#define DEFAULT_MANUAL_LAT      -33.44890
#define DEFAULT_MANUAL_LON      -70.66930
#define DEFAULT_MANUAL_ALT_M    570.0f
#define DEFAULT_MANUAL_GRID     "FF46qn"

// Parámetros físicos fijos del módem LoRa APRS UHF
#define LORA_BW_KHZ             125.0f
#define LORA_SF                 12
#define LORA_CR                 5
#define LORA_SYNC_WORD          0x12

// Parámetros de red APRS-IS y NTP
#define APRSIS_PORT             14580
#define APRSIS_FILTER_KM        50
#define BEACON_INTERVAL_MS      120000
#define NTP_SERVER_1            "pool.ntp.org"
#define NTP_SERVER_2            "time.google.com"