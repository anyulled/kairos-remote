# Kairos-remote

[![CI](https://github.com/anyulled/kairos-remote/actions/workflows/ci.yml/badge.svg)](https://github.com/anyulled/kairos-remote/actions/workflows/ci.yml)
[![GitHub Pages](https://img.shields.io/badge/GitHub%20Pages-Live%20Site%20%26%20Demo-0ea5e9)](https://anyulled.github.io/kairos-remote/)

![Kairos-remote](docs/assets/kairos-remote-hero.png)

[🌐 Project Page & Online Demo](https://anyulled.github.io/kairos-remote/) · [🎯 reveal.js Demo](https://anyulled.github.io/kairos-remote/demo/) · [English](#english) · [Español](#español)

---

## English

**Kairos-remote** is an open-source, circular **BLE HID** presentation controller for **reveal.js** with a built-in stage countdown timer, acoustic & tactile haptic feedback, and multi-board ESP32-S3 support.

Instead of a conventional two-button clicker, Kairos-remote pairs as a standard **Bluetooth Low Energy HID Keyboard** (zero host drivers required on macOS, Linux, or Windows) and gives speakers full 2D slide navigation, stage shortcuts, and a local countdown timer right in the palm of their hand.

### Supported Hardware Models

| Waveshare 1.46" (`waveshare_esp32s3_146`) | Waveshare 1.28" (`waveshare_esp32s3_128`) | M5Stack StopWatch C152 (`m5stack_stopwatch_c152`) |
| :---: | :---: | :---: |
| ![Waveshare 1.46"](docs/assets/kairos-remote-hero.png) | ![Waveshare 1.28"](docs/assets/model_waveshare_128.png) | ![M5Stack C152](docs/assets/model_m5stack_c152.png) |
| 1.46" `412×412` IPS (`SPD2010` QSPI) | 1.28" `240×240` IPS (`GC9A01A` SPI) | 1.75" `468×468` AMOLED (`CO5300` QSPI) |
| `SPD2010` Touch + `TCA9554` | `CST816S` Touch | `CST820B` / `CST9217` Touch + `M5IOE1` |
| `PCM5101` I2S Speaker | No Speaker (Silent) | `ES8311` Speaker + Linear Vibration Motor |
| ADC Battery (`GPIO 8`) + `PWR` (`GPIO 6`) | ADC Battery (`GPIO 1`) + `BOOT` (`GPIO 0`) | `M5PM1` PMIC, `RX8130CE` RTC, `BtnA`/`BtnB` |

### Key Features

- **Driverless BLE 5.0 HID Keyboard (`NimBLE-Arduino`)**: Announces as `Kairos-remote`, queues keystrokes off the UI thread, and reconnects automatically.
- **Swipeable LVGL 8.4 Views (`lv_tileview`)** (multi-language `EN` default / `ES` / `CA`):
  1. **Radial Navigation**: 4 outer 90° arcs (`UP/DOWN/LEFT/RIGHT`, localized) + a large central `NEXT` / `AVANCE` / `ENDAVANT` button.
  2. **Stage Control**: 4 high-contrast corner quadrants (`Overview`, `Black`, `Home`, `Fullscreen`, localized without keyboard key hints) + a central `OK` confirmation button.
  3. **Stage Countdown Timer**: Driven by `esp_timer_get_time()` (`00:00` up to `120:00`) across all screens, with live `+1m`, `+2m`, `+5m` adjustments, `PLAY/PAUSE`, `1.5s` hold-to-reset protection, amber warning (`< 2 min`), and blinking red alert + alarm at `00:00`. On **M5Stack C152**, also displays the `RX8130CE` wall clock and projected end time.
  4. **Menu & Power Control (All 3 Boards)**: 4th tile with a persistent **3-way `EN / ES / CA` language switch**, live battery telemetry, and (on **M5Stack C152**) `185 mA / 425 mA` charge-rate toggle + `1.5 s` hold-to-power-off.
  5. **About Me (`ScreenAbout`, All 3 Boards)**: Scannable LinkedIn QR code (`Anyul Rivas` · `@anyulled`) rendered natively via `lv_qrcode`.
- **Acoustic & Tactile Feedback**:
  - **Waveshare 1.46"**: 18 ms damped mechanical click synthesized on the `PCM5101` I2S speaker DAC, with top-bar **Mute**.
  - **M5Stack C152**: `ES8311` + `AW8737A` speaker plus distinct linear vibration pulses (next/prev/stage clicks, silent 1-pulse `2:00` and 2-pulse `1:00` countdown warnings, triple-pulse `00:00` alarm). Muting silences the speaker amp while keeping vibration active.
- **M5Stack C152 Smart Stage Features**:
  - **80 MHz QSPI Async DMA + Hardware TE VSync**: Internal DMA SRAM double-buffering synchronized to `PIN_LCD_TE` (`GPIO 38`) for tear-free 60 FPS animations.
  - **Context-Aware Physical Side Buttons (`BtnA` / `BtnB`)**: Per-screen short/long/repeat mapping (global `BtnA + BtnB` hold returns to Screen 1 from any screen):

| Screen | Short `BtnA` (Left) | Short `BtnB` (Right) | Long `BtnA` (`600 ms`) | Long `BtnB` (`600 ms`) |
| :--- | :--- | :--- | :--- | :--- |
| **1 · Navigation** | Previous slide (`LEFT`) | Next slide (`SPACE`) | Return to Screen 1 | Timer Play / Pause |
| **2 · Stage** | Overview (`ESC`) | Blackout (`b`) | First slide (`HOME`) | Confirm (`ENTER`) |
| **3 · Timer** | Stop & reset (`00:00`) | `+5 min` | `-5 min` *(repeats every 400 ms)* | `+10 min` *(repeats up to 120m)* |
| **4 · Menu / Device** | — | — | Return to Screen 1 | — |
| **5 · About Me** | — | — | Return to Screen 1 | — |
| **Stage Glance** *(dimmed)* | Previous slide (`LEFT`) | Next slide (`SPACE`) | Blackout (`b`) | Wake full UI |

  - **Hardware RTC (`RX8130CE`) & AMOLED True-Black Stage Glance**: Automatically seeds the RTC date/time from compile timestamp if unset; after 10 s idle, C152 switches to a minimal pure-black overlay (`25%` brightness) showing `MM:SS` + date/time when a timer is set, or current date & time (`Thu 3 Dec, 17:22`, localized) when no timer is active.
- **3D-Printable Enclosure (`hardware/enclosure/`)**: Parametric `build123d` & OpenSCAD pebble housing (`STL` / `STEP`) for the Waveshare 1.46" board with an isolated `350–500 mAh` LiPo bay, USB-C cutout, side button access, speaker slots, and wrist lanyard loop.

#### Rendered LVGL Screens by Model

![Waveshare 1.46 LVGL Screens](docs/assets/screens_preview.png)

![Waveshare 1.28 LVGL Screens](docs/assets/screens_preview_128.png)

![M5Stack C152 LVGL Screens](docs/assets/screens_preview_c152.png)

> [!CAUTION]
> **M5Stack C152 Hardware v1.0 Silkscreen Erratum:** On early C152 batches, pin 14 of the rear 2.54 mm expansion bus is mislabeled `BAT` on the sticker — it is actually `5V IN`. Never connect a lithium battery directly to that pin on v1.0 hardware. Support for Port.A (`HY2.0-4P`), the rear expansion bus, and internal NFC (`0x50`) is tracked in [GitHub Issue #20](https://github.com/anyulled/kairos-remote/issues/20).

### Quick Start

```bash
# Run host unit tests (19 tests: radial hitboxes, LiPo curve, timer, clock, i18n, buttons, repeat, power)
pio test -e native

# Run static analysis (cppcheck)
pio check -e waveshare_esp32s3_146 --skip-packages --fail-on-defect=low --fail-on-defect=medium --fail-on-defect=high
pio check -e waveshare_esp32s3_128 --skip-packages --fail-on-defect=low --fail-on-defect=medium --fail-on-defect=high
pio check -e m5stack_stopwatch_c152 --skip-packages --fail-on-defect=low --fail-on-defect=medium --fail-on-defect=high

# Build ESP32-S3 firmware (-Wall -Wextra -Wshadow -Werror on src/)
pio run -e waveshare_esp32s3_146
pio run -e waveshare_esp32s3_128
pio run -e m5stack_stopwatch_c152

# Flash via USB-C and open serial monitor (1.46" default, 1.28", or M5Stack C152)
# Note for M5Stack C152: hold Power ~2 s until green LED lights for download mode;
# after flashing, short-press Power if USB-Serial/JTAG holds the chip in bootloader.
pio run -e waveshare_esp32s3_146 -t upload
pio run -e waveshare_esp32s3_128 -t upload
pio run -e m5stack_stopwatch_c152 -t upload
pio device monitor -b 115200
```

Open [`examples/revealjs-demo/index.html`](examples/revealjs-demo/index.html) in a browser to test all 10 BLE HID keys with the built-in live key HUD, and check [`hardware/enclosure/README.md`](hardware/enclosure/README.md) for support-free 3D printing guidelines.

---

## Español

Controlador táctil **BLE HID** multi-placa (`ESP32-S3`) con temporizador local de escenario para presentaciones **reveal.js**.

Sustituye los pasadores convencionales de dos botones por una superficie táctil circular con navegación 2D completa, atajos de escenario, retroalimentación acústica/háptica, gestión energética y soporte para **Waveshare ESP32-S3-Touch-LCD-1.46**, **Waveshare ESP32-S3-Touch-LCD-1.28** y **M5Stack StopWatch Dev Kit (C152)**.

---

## Arquitectura del Sistema

```mermaid
flowchart LR
  subgraph HW["Hardware ESP32-S3 (1.46 / 1.28 / M5Stack C152)"]
    MCU["ESP32-S3R8\n16MB Flash · 8MB PSRAM"]
    DISP["QSPI / SPI Panel\n412×412 · 240×240 · 468×468 AMOLED"]
    I2C["Bus I2C\nTouch · Expander · PMIC · RTC"]
    AUDIOHW["Audio & Háptica\nPCM5101 / ES8311 + Motor Vibración"]
    BTNHW["Botones & Energía\nPWR/BOOT · BtnA/BtnB · Batería"]
  end

  subgraph FW["Firmware PlatformIO + LVGL 8.4"]
    UI["LVGL Tileview (5 Vistas)\nNav · Escenario · Cronómetro · Menú · Sobre mí"]
    AUDIO["HapticAudio Core 0/1\nClics · Avisos 2m/1m · Alarma"]
    BLE["BLE HID Core 0\nNimBLE Keyboard (Cola FreeRTOS)"]
    PWR["PowerManager\nGlance AMOLED / Dim 10s · Deep Sleep 15m"]
  end

  HOST["macOS / Linux / Windows\nPresentación reveal.js"]

  I2C --> UI
  UI --> DISP
  UI --> AUDIO
  UI --> BLE
  AUDIO --> AUDIOHW
  BTNHW --> PWR
  PWR --> DISP
  BLE -->|BLE 5.0 HID Keyboard| HOST
```

---

## Lista de Materiales (BOM)

| Componente | Especificación | Notas |
| :--- | :--- | :--- |
| **Placa base (Opción A)** | **Waveshare ESP32-S3-Touch-LCD-1.46** (1.46 / 1.46B / 1.46C) | ESP32-S3R8, IPS circular 412×412 `SPD2010`, altavoz `PCM5101`, ADC batería y carga USB-C |
| **Placa base (Opción B)** | **Waveshare ESP32-S3-Touch-LCD-1.28** | ESP32-S3, IPS circular 240×240 `GC9A01A` + `CST816S`, sin altavoz |
| **Placa base (Opción C)** | **M5Stack StopWatch Dev Kit (SKU: C152)** | Todo-en-uno con AMOLED 468×468 `CO5300`, `M5PM1`, `M5IOE1`, motor vibración, `ES8311` altavoz, `RX8130CE` RTC, `BtnA`/`BtnB` y batería 450 mAh |
| **Batería LiPo (Waveshare)** | Celda LiPo 3.7V `350–500 mAh` (ej. `502535` / `602535`) | Conector **JST MX 1.25 mm** de 2 pines (verificar polaridad) |
| **Carcasa 3D (Waveshare 1.46")** | Piezas en `hardware/enclosure/` (`kairos_body.stl`, `kairos_back_cover.stl`) | Impresión en PLA+/PETG sin soportes + 2 × M2×6 mm + cordón |

---

## Mapa de Conexiones

Definido de forma centralizada en [`include/board_pins.h`](include/board_pins.h):

### Waveshare ESP32-S3-Touch-LCD-1.46 (`waveshare_esp32s3_146`)

| Subsistema | Señal | Pin / Dirección | Descripción |
| :--- | :--- | :--- | :--- |
| **Pantalla QSPI (SPD2010)** | `PCLK` / `CS` / `D0..D3` | `GPIO 40` / `21` / `46,45,42,41` | Bus Quad-SPI 40 MHz (ventanas alineadas a 4 px) |
| **Retroiluminación** | `LCD_BL` | `GPIO 5` | PWM LEDC 5 kHz |
| **Bus I2C Compartido** | `SDA` / `SCL` | `GPIO 11` / `GPIO 10` | 400 kHz |
| **Táctil & Expansor** | `SPD2010` / `TCA9554` | `0x53` (`INT GPIO 4`) / `0x20` | Reset LCD/Touch vía EXIO |
| **Audio I2S (PCM5101)** | `BCLK` / `WS` / `DOUT` | `GPIO 48` / `38` / `47` | Altavoz integrado |
| **Energía y Batería** | `HOLD` / `PWR` / `BOOT` / `BAT_ADC` | `GPIO 7` / `6` / `0` / `8` | Divisor 3:1 (`200k / 100k`), despertar `ext0` |

### M5Stack StopWatch Dev Kit C152 (`m5stack_stopwatch_c152`)

| Subsistema | Señal | Pin / Dirección | Descripción |
| :--- | :--- | :--- | :--- |
| **Pantalla AMOLED (CO5300)** | `CS` / `SCK` / `TE` / `D0..D3` | `GPIO 39` / `40` / `38` / `41,42,46,45` | QSPI 80 MHz DMA + TE VSync, 468×468 (`offset_x=6`, brillo `0x51`) |
| **Bus I2C Interno** | `SDA` / `SCL` | `GPIO 47` / `GPIO 48` | 100 kHz compartido |
| **Táctil Capacitivo** | `CST820B` / `CST9217` | `0x15` o `0x5A` (`INT GPIO 13`) | Autodetección en arranque |
| **PMIC & Expansor I/O** | `M5PM1` / `M5IOE1` | `0x6E` (`IRQ GPIO 12`) / `0x4F` | Carga 185/425 mA, `3V3_L3B` (`IO8`), resets (`IO4/5`), motor (`IO9`) |
| **Audio (ES8311 + AW8737A)** | `MCLK` / `BCLK` / `WS` / `DOUT` | `GPIO 18` / `17` / `15` / `21` | Altavoz integrado (`I2S0` + amplificador `IO10`) |
| **RTC Hardware (`RX8130CE`)** | `0x32` | Fecha/hora real (autoinicializado en compilación), Stage Glance |
| **Botones Físicos** | `BtnB` / `BtnA` / `BOOT` | `GPIO 1` / `GPIO 2` / `GPIO 0` | Activos en LOW (`BtnA` despierta de *Deep Sleep* vía `ext0`) |

---

## Estructura del Repositorio

```text
kairos-remote/
├── platformio.ini                # Entornos 1.46", 1.28", M5Stack C152 y tests native
├── partitions_16MB.csv           # Tabla de particiones 16 MB
├── include/
│   ├── board_pins.h              # Mapa centralizado de pines y flags por placa
│   ├── lv_conf.h                 # Configuración LVGL 8.4 (RGB565 swap, fuentes, widgets)
│   └── lv_mem_psram.h            # Asignador de memoria LVGL en PSRAM
├── src/
│   ├── main.cpp                  # Inicialización hardware, i18n, Glance y bucle LVGL
│   ├── drivers/                  # Drivers Waveshare (spd2010, gc9a01, cst816s, tca9554)
│   │                             # y C152 (co5300, touch_stopwatch, m5pm1, m5ioe1, rx8130, buttons)
│   ├── ble/                      # hid_keyboard (NimBLE HID) y hid_keymap
│   ├── audio/                    # haptic_click (PCM5101 / ES8311 + vibración)
│   ├── power/                    # power_manager (ADC / M5PM1, Glance/Dim, Deep Sleep)
│   └── ui/                       # ui_manager, i18n, screen_nav, screen_stage, screen_timer, screen_device, screen_about
├── test/test_core_logic/         # 19 pruebas unitarias Unity en host (pio test -e native)
├── tools/lvgl_preview/           # Renderizador headless multi-placa para docs/assets/
├── hardware/enclosure/           # Carcasa paramétrica Waveshare 1.46" (build123d + OpenSCAD)
└── examples/revealjs-demo/       # Presentación reveal.js 2D con HUD validador de teclas
```

---

## Compilación, Pruebas y Flasheo (PlatformIO)

### Requisitos
- [PlatformIO Core](https://platformio.org/) (`pio --version` ≥ 6.x)
- Cable USB-C de datos conectado al puerto USB de la placa

### Comandos

```bash
# 1. Ejecutar pruebas unitarias de lógica pura en el ordenador (19 tests)
pio test -e native

# 2. Ejecutar análisis estático (cppcheck)
pio check -e waveshare_esp32s3_146 --skip-packages --fail-on-defect=low --fail-on-defect=medium --fail-on-defect=high
pio check -e waveshare_esp32s3_128 --skip-packages --fail-on-defect=low --fail-on-defect=medium --fail-on-defect=high
pio check -e m5stack_stopwatch_c152 --skip-packages --fail-on-defect=low --fail-on-defect=medium --fail-on-defect=high

# 3. Compilar el firmware para Waveshare 1.46, Waveshare 1.28 o M5Stack StopWatch C152
pio run -e waveshare_esp32s3_146
pio run -e waveshare_esp32s3_128
pio run -e m5stack_stopwatch_c152

# 4. Flashear por USB-C (si no entra automático, mantén BOOT al conectar/pulsar RESET;
# en M5Stack C152 mantén el botón de encendido ~2 s hasta que encienda el LED verde)
pio run -e waveshare_esp32s3_146 -t upload
pio run -e waveshare_esp32s3_128 -t upload
pio run -e m5stack_stopwatch_c152 -t upload

# 5. Abrir monitor serie (115200 baudios)
pio device monitor -b 115200
```

---

## Manual de Uso

### Emparejamiento Bluetooth
1. Enciende el dispositivo por USB-C o con el botón físico **PWR** lateral.
2. En tu ordenador (macOS, Linux o Windows), abre Ajustes de Bluetooth y empareja **`Kairos-remote`**.
3. El icono Bluetooth de la barra superior cambiará de gris a azul cian (`#60A5FA`) al conectarse.
4. Desde la barra superior puedes pulsar el icono de altavoz para silenciar el audio (en la M5Stack C152, la vibración háptica permanece activa para un control silencioso).

### Las Pantallas (Deslizamiento horizontal / Swipe)

1. **Pantalla 1 — Navegación Principal**
   - **4 arcos exteriores (90°)**: Direcciones localizadas (`EN/ES/CA`).
   - **Botón circular central (`NEXT` / `AVANCE` / `ENDAVANT`)**: Avance lineal de diapositivas y fragmentos.

2. **Pantalla 2 — Control de Escenario (`reveal.js`)**
   - **Sup. Izquierda**: Vista general (*Overview*).
   - **Sup. Derecha**: Pantalla en negro (*Black* / *Negro* / *Negre*).
   - **Inf. Izquierda**: Primera diapositiva (*Home* / *Inicio* / *Inici*).
   - **Inf. Derecha**: Pantalla completa (*Fullscreen* / *Pantalla Completa*).
   - **Centro (`OK`)**: Confirmar selección.

3. **Pantalla 3 — Cronómetro de Cuenta Atrás (`00:00` – `120:00`)**
   - **`+1m` / `+2m` / `+5m`**: Añaden minutos tanto en pausa como con el cronómetro en marcha.
   - **`PLAY / PAUSA`**: Inicia o pausa la cuenta atrás (sigue corriendo mientras usas las otras pantallas).
   - **`STOP / RESET`**: Pulsación corta pausa el cronómetro; **mantener pulsado 1.5 segundos** reinicia a `00:00`.
   - **Alertas**: Dígitos en **ámbar** por debajo de `02:00` (con pulso háptico a `02:00` y doble pulso a `01:00` en C152) y **rojo parpadeante + alarma** al llegar a `00:00`. En C152 muestra además la hora RTC y la hora estimada de finalización.

4. **Pantalla 4 — Menú / Dispositivo y Energía (Todas las placas)**
   - Selector segmentado de **3 idiomas (`EN` / `ES` / `CA`)** persistido en memoria flash (NVS).
   - Telemetría de batería (`%` / `mV`); en **M5Stack C152** añade **`FAST CHG 425mA / STD CHG 185mA`** (`M5PM1`) y **`HOLD 1.5s: POWER OFF`**.

5. **Pantalla 5 — Sobre mí (QR LinkedIn, todas las placas)**
   - Muestra un código QR (`lv_qrcode`) de alto contraste al perfil de LinkedIn junto al nombre (`Anyul Rivas`) y handle (`@anyulled`).

### Botones Físicos en M5Stack C152 (Por Pantalla)
*(Mantener `BtnA + BtnB` durante `600 ms` vuelve a la Pantalla 1 en cualquier pantalla, incluido Glance).*

| Pantalla | `BtnA` corto (izq.) | `BtnB` corto (der.) | `BtnA` largo (`600 ms`) | `BtnB` largo (`600 ms`) |
| :--- | :--- | :--- | :--- | :--- |
| **1 · Navegación** | Diapositiva anterior (`LEFT`) | Siguiente diapositiva (`SPACE`) | Volver a Pantalla 1 | Play / Pausa cronómetro |
| **2 · Escenario** | Vista general (`ESC`) | Pantalla negra (`b`) | Primera diapositiva (`HOME`) | Confirmar (`ENTER`) |
| **3 · Cronómetro** | Parar y reiniciar (`00:00`) | `+5 min` | `-5 min` *(repetición cada 400 ms)* | `+10 min` *(repetición hasta 120m)* |
| **4 · Menú / Dispositivo** | — | — | Volver a Pantalla 1 | — |
| **5 · Sobre mí** | — | — | Volver a Pantalla 1 | — |
| **Stage Glance** *(atenuado)* | Diapositiva anterior (`LEFT`) | Siguiente diapositiva (`SPACE`) | Pantalla negra (`b`) | Despertar UI completa |

### Ahorro de Energía
- **Atenuación / Stage Glance**: Tras **10 segundos** sin interacción, las Waveshare atenúan el brillo PWM al **15%**; la M5Stack C152 activa el modo **AMOLED Stage Glance** (fondo `#000000` puro al **25%**): muestra cronómetro + fecha/hora cuando hay cuenta atrás activa, o fecha y hora actual (`Thu 3 Dec, 17:22`, localizado) si el cronómetro está a `00:00`. Tocar la pantalla restaura la vista completa.
- **Deep Sleep**: Tras **15 minutos** sin actividad ni conexión BLE activa, entra en sueño profundo; pulsa `PWR` (1.46"), `BOOT` (1.28") o `BtnA` (C152) para despertar.

---

## Validación con `reveal.js`

Abre [`examples/revealjs-demo/index.html`](examples/revealjs-demo/index.html) en cualquier navegador moderno (con acceso a internet para cargar `reveal.js@5` desde CDN, o sirviendo la carpeta localmente con `python3 -m http.server`). El HUD inferior izquierdo iluminará en verde cada una de las 10 teclas emitidas por **Kairos-remote** conforme las vayas probando.

---

## Carcasa Imprimible en 3D

Consulta [`hardware/enclosure/README.md`](hardware/enclosure/README.md) para instrucciones de impresión sin soportes y regeneración paramétrica de los archivos `.stl` y `.step`.
