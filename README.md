# Nombre del Proyecto (Beta)

Descripción breve de tu proyecto de radioafición / telemetría / firmware.

## Características Principales
* Gestión independiente de SSID.
* Monitoreo en tiempo real del nivel de batería.
* Indicador visual de transmisión (Tx).
* Soporte completo de caracteres especiales (incluyendo `@`).

## Novedades en esta Beta
* **Corrección de caracteres (`@`):** Solucionado el error de interpretación y envío al utilizar el símbolo `@` en los parámetros de configuración.
* **Indicador de Batería:** Ajustada la lectura y visualización del estado de la batería para reflejar valores precisos.
* **Indicador de Tx:** Corregida la activación y sincronización del estado de transmisión.
* **SSID Independiente:** Solucionado el conflicto que impedía configurar el SSID de manera independiente.

## Créditos y Agradecimientos
Un agradecimiento especial a nuestra comunidad de pruebas por ayudar a pulir el proyecto:
* **Alonso (CA3AHT)** – *Beta Tester*: Por sus valiosos reportes y pruebas en terreno que permitieron identificar y resolver los problemas relacionados con el carácter `@`, la lectura de batería, el indicador de Tx y la configuración independiente del SSID.

## Instalación y Uso
1. Clona este repositorio o descarga el último release en la sección de *Releases*.
2. Configura tus parámetros (Callsign y SSID independiente).
3. Carga el firmware o ejecuta el script principal.