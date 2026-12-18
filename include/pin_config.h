#pragma once

// Alimentación principal de periféricos T-Deck Plus
#define BOARD_POWERON       10

// Pantalla ST7789 (HSPI)
#define TFT_CS_PIN          12
#define TFT_DC_PIN          11
#define TFT_BL_PIN          42

// Radio LoRa SX1262 (HSPI compartido)
#define LORA_CS_PIN         9
#define LORA_DIO1_PIN       45
#define LORA_RST_PIN        17
#define LORA_BUSY_PIN       13

// Tarjeta MicroSD (HSPI compartido)
#define SD_CS_PIN           39

// GPS UART
#define GPS_RX_PIN          44
#define GPS_TX_PIN          43

// Bus I2C (Teclado ESP32-C3 y Touch GT911)
#define I2C_SDA_PIN         18
#define I2C_SCL_PIN         8
#define KEYBOARD_I2C_ADDR   0x55
#define KEYBOARD_BL_CMD     0x01
#define TOUCH_I2C_ADDR      0x5D
#define TOUCH_I2C_ADDR_ALT  0x14
#define TOUCH_INT_PIN       16  // Solo lectura pasiva (INPUT) para diagnostico; nunca se fuerza OUTPUT

// Trackball (Sensores Hall)
#define TRACKBALL_UP        3
#define TRACKBALL_DOWN      15
#define TRACKBALL_LEFT      1
#define TRACKBALL_RIGHT     2
#define TRACKBALL_CLICK     0

// Amplificador de Audio I2S MAX98357A
#define I2S_WS_PIN          5
#define I2S_DOUT_PIN        6
#define I2S_BCK_PIN         7

// ADC Batería
#define BAT_ADC_PIN         4