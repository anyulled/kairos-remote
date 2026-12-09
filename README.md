# Kairos-remote

[![CI](https://github.com/anyulled/kairos-remote/actions/workflows/ci.yml/badge.svg)](https://github.com/anyulled/kairos-remote/actions/workflows/ci.yml)
[![Release](https://github.com/anyulled/kairos-remote/actions/workflows/release.yml/badge.svg)](https://github.com/anyulled/kairos-remote/actions/workflows/release.yml)
[![GitHub Pages](https://img.shields.io/badge/GitHub%20Pages-Live%20Site%20%26%20Demo-0ea5e9)](https://anyulled.github.io/kairos-remote/)

![Kairos-remote on M5Stack StopWatch C152](docs/assets/model_m5stack_c152.png)

[🌐 Project Page & Online Demo](https://anyulled.github.io/kairos-remote/) · [🎯 reveal.js Demo](https://anyulled.github.io/kairos-remote/demo/) · [English](#english) · [Español](#español)

---

## English

**Kairos-remote** is an open-source circular **BLE 5.0 HID** presentation controller and stage countdown timer built exclusively for the **M5Stack StopWatch Dev Kit (SKU: C152)** (`ESP32-S3R8` + 1.75" `468×468` AMOLED).

Instead of a conventional two-button clicker, Kairos-remote pairs as a driverless **Bluetooth Low Energy HID Keyboard** (macOS, Linux, Windows) and puts full 2D `reveal.js` slide navigation, stage shortcuts, silent haptic countdown alerts, phone Wi-Fi configuration, and an About QR card right in your palm.

### Key Features

- **Driverless BLE 5.0 HID Keyboard (`NimBLE-Arduino`)**: Announces as `Kairos-remote`, queues keystrokes off the UI thread, reports battery level over BLE, and reconnects automatically.
- **80 MHz QSPI Async DMA + Hardware TE VSync**: Internal DMA SRAM double-buffering synchronized to `PIN_LCD_TE` (`GPIO 38`) for tear-free 60 FPS LVGL 8.4 rendering on the `CO5300` AMOLED panel.
- **Swipeable LVGL 8.4 Views (`lv_tileview`)** (`EN` default / `ES` / `CA` persisted in NVS):
  1. **Radial Navigation**: 4 outer 90° arcs (`UP/DOWN/LEFT/RIGHT`, localized) + a large central `NEXT` / `AVANCE` / `ENDAVANT` button.
  2. **Stage Control**: 4 high-contrast corner quadrants (`Overview`, `Q` for Q&A, `Home`, `Fullscreen`, localized without keyboard key hints) + a central `OK` confirmation button.
  3. **Stage Countdown Timer (`01:00` – `120:00` + Overtime)**: Driven by `esp_timer_get_time()`, state-driven icon UI (`READY` / `RUNNING` / `PAUSED` / `OVERTIME`) with a 280° progress ring, `−`/`+` talk-length tuning (hold to repeat), live `+1` min extend chip, `1.5 s` hold-to-reset (with fill ring) back to the talk length, `RX8130CE` wall clock & projected end time, amber warning (`< 5 min` / configurable), and red overtime count-up (`+MM:SS`) + alarm at `00:00`.
  4. **Menu, Wi-Fi Config & Power**: Persistent **3-way `EN / ES / CA` language switch**, live battery telemetry (`mV` + `USB/BAT`), **`FAST CHG 425mA / STD CHG 185mA`** toggle, **`WIFI CONFIG`** captive portal toggle, and `HOLD 1.5s: POWER OFF`.
  5. **About Me (`ScreenAbout`)**: Displays **`Kairos Remote v1.1.0`** (automatically stamped from `VERSION` / release tag), scannable QR code (`lv_qrcode`, defaults to `https://www.linkedin.com/in/anyulled/`), speaker name (`Anyul Rivas`), and handle (`@anyulled`) — all customizable from the Phone Web Configurator.
- **Silent Linear Haptic Patterns & Audio (`M5IOE1 IO9` + `ES8311` / `AW8737A`)**:
  - Tactile clicks on navigation, stage shortcuts, and side buttons (top-bar Mute silences speaker while keeping vibration active).
  - **10 minutes left**: **2 short haptic pulses**.
  - **5 minutes left**: **3 short haptic pulses**.
  - **00:00 expired**: **1 long sustained pulse** + speaker double-chime alarm.
  - All warning thresholds and audio/vibration toggles can be customized via the Phone Web Configurator.
- **6-Axis IMU Posture Glance (`BMI270`)**:
  - Lay or turn the StopWatch **face-down** (`az < -0.70g` for `350 ms`) to enter dimmed **Stage Glance** mode automatically.
  - Turn it **face-up** (`az > +0.45g` for `350 ms`) to wake back to full UI immediately.
- **Red Power Button & Stage Glance (`M5PM1`)**:
  - **Short press** on the red top button **toggles Stage Glance** (`25%` pure-black `#000000` AMOLED overlay showing timer + date/time, or localized date & time `Thu 3 Dec, 17:22` when timer is unset).
  - **Double-click** triggers hardware **Power Off**; **2 s hold** enters USB download/bootloader mode.
- **Phone Web Configurator over Wi-Fi (`WebConfig`)**:
  - Tap **`WIFI CONFIG`** on Menu (Screen 4) to spin up SoftAP **`Kairos-Setup`** (Password: **`kairos1234`**, Captive Portal at **`http://192.168.4.1/`**).
  - Configure **every setting** from your phone: **automatic RTC sync from phone time when the portal opens**, Language, Mute Speaker, Vibration Haptics, Fast Charge, IMU Face-Down/Up Glance, Auto-Glance timeout, Glance brightness, Deep Sleep timeout, Haptic warning minutes, About QR profile (Name, Handle, URL), Factory Reset, and Watch Reboot.
- **Context-Aware Physical Side Buttons (`BtnA` / `BtnB`)**: Per-screen short/long/repeat mapping (holding `BtnA + BtnB` for `600 ms` returns to Screen 1 from any screen, including Glance; waking from Glance with `LONG_B` suppresses timer auto-repeat until `BtnB` is released):

| Screen | Short `BtnA` (Left) | Short `BtnB` (Right) | Long `BtnA` (`600 ms`) | Long `BtnB` (`600 ms`) |
| :--- | :--- | :--- | :--- | :--- |
| **1 · Navigation** | Previous slide (`LEFT`) | Next slide (`SPACE`) | Return to Screen 1 | Timer Play / Pause |
| **2 · Stage** | Overview (`ESC`) | Q&A (`q`) | First slide (`HOME`) | Confirm (`ENTER`) |
| **3 · Timer** | `−1 min` *(when Ready)* | `+1 min` *(all states)* | Reset to talk length *(Paused)* / `−1 min` repeat *(Ready)* | Timer Primary (`▶` / `❚❚` / `■`) |
| **4 · Menu / Device** | — | — | Return to Screen 1 | — |
| **5 · About Me** | — | — | Return to Screen 1 | — |
| **Stage Glance** *(dimmed)* | Previous slide (`LEFT`) | Next slide (`SPACE`) | Blackout (`b`) | Wake full UI |

#### Rendered M5Stack StopWatch C152 Screens (LVGL 8.4)

![M5Stack C152 LVGL Screens](docs/assets/screens_preview_c152.png)

![Stage Timer States](docs/assets/timer_states_preview.png)

> [!CAUTION]
> **M5Stack C152 Hardware v1.0 Silkscreen Erratum:** On early C152 batches, pin 14 of the rear 2.54 mm expansion bus is mislabeled `BAT` on the sticker — it is actually `5V IN`. Never connect a lithium battery directly to that pin on v1.0 hardware. Also note that the C152 PCB does **not** populate an onboard NFC IC (I2C `0x50` belongs to the sibling PaperMono C153); external Port.A/rear expansion support is tracked in [GitHub Issue #20](https://github.com/anyulled/kairos-remote/issues/20).

### Quick Start & Automatic Releases

Pre-built merged and individual `.bin` firmware artifacts are automatically tagged and published on every merge to `main` via [`.github/workflows/release.yml`](.github/workflows/release.yml).

```bash
# Run host unit tests (23 tests: radial hitboxes, LiPo curve, timer states, clock, i18n, buttons, repeat, IMU, config, power)
pio test -e native

# Run static analysis (cppcheck)
pio check -e m5stack_stopwatch_c152 --skip-packages --fail-on-defect=low --fail-on-defect=medium --fail-on-defect=high

# Build firmware (-Wall -Wextra -Wshadow -Werror on src/)
pio run -e m5stack_stopwatch_c152

# Flash via USB-C (hold red Power button ~2 s until green LED lights for download mode)
pio run -e m5stack_stopwatch_c152 -t upload
pio device monitor -b 115200
```

Open [`examples/revealjs-demo/index.html`](examples/revealjs-demo/index.html) in a browser to test all 10 BLE HID keys with the built-in live key HUD.

---

## Español

**Kairos-remote** es un controlador táctil circular **BLE 5.0 HID** y cronómetro de escenario desarrollado en exclusiva para el **M5Stack StopWatch Dev Kit (SKU: C152)** (`ESP32-S3R8` + AMOLED circular 1.75" `468×468`).

Sustituye los pasadores convencionales de dos botones por una superficie táctil AMOLED a 60 FPS con navegación 2D para **reveal.js**, avisos hápticos silenciosos por vibración, control postural IMU boca abajo/arriba, portal web de configuración desde el móvil por Wi-Fi y tarjeta QR de presentación personalizable.

---

## Arquitectura del Sistema

```mermaid
flowchart LR
  subgraph HW["M5Stack StopWatch Dev Kit (C152 · ESP32-S3R8)"]
    MCU["ESP32-S3R8\n16MB Flash · 8MB PSRAM · Wi-Fi + BLE"]
    DISP["AMOLED CO5300 468×468\nQSPI 80 MHz DMA + TE VSync"]
    I2C["Bus I2C (G47/G48)\nCST820B · M5PM1 · M5IOE1 · RX8130CE · BMI270"]
    AUDIOHW["ES8311 + AW8737A\nAltavoz + Motor Vibración IO9"]
    BTNHW["BtnA (G2) · BtnB (G1) · Rojo M5PM1\nBatería 450 mAh"]
  end

  subgraph FW["Firmware PlatformIO + LVGL 8.4"]
    UI["LVGL Tileview (5 Vistas)\nNav · Escenario · Cronómetro · Menú · Sobre mí"]
    CFG["ConfigStore (NVS) + WebConfig Wi-Fi\nAP Kairos-Setup (192.168.4.1)"]
    AUDIO["HapticAudio Core 0/1\nClics · Pulsos 10m/5m/00:00"]
    BLE["BLE HID Core 0\nNimBLE Keyboard (Cola FreeRTOS)"]
    PWR["PowerManager + IMU BMI270\nGlance boca abajo/arriba · Botón rojo · Deep Sleep"]
  end

  HOST["macOS / Linux / Windows\nPresentación reveal.js"]
  PHONE["Teléfono (Navegador)\nPortal Web + Sync RTC"]

  I2C --> UI
  I2C --> PWR
  UI --> DISP
  UI --> AUDIO
  UI --> BLE
  CFG <--> UI
  PHONE <-->|Wi-Fi SoftAP + HTTP| CFG
  AUDIO --> AUDIOHW
  BTNHW --> PWR
  PWR --> DISP
  BLE -->|BLE 5.0 HID Keyboard| HOST
```

---

## Hardware M5Stack StopWatch C152 (`m5stack_stopwatch_c152`)

Definido de forma centralizada en [`include/board_pins.h`](include/board_pins.h):

| Subsistema | Señal / IC | Pin / Dirección | Descripción |
| :--- | :--- | :--- | :--- |
| **Pantalla AMOLED (`CO5300`)** | `CS` / `SCK` / `TE` / `D0..D3` | `GPIO 39` / `40` / `38` / `41,42,46,45` | QSPI 80 MHz DMA + TE VSync, 468×468 (`offset_x=6`) |
| **Bus I2C Interno** | `SDA` / `SCL` | `GPIO 47` / `GPIO 48` | 100 kHz compartido |
| **Táctil Capacitivo** | `CST820B` / `CST9217` | `0x15` o `0x5A` (`INT GPIO 13`) | Autodetección en arranque |
| **PMIC & Expansor I/O** | `M5PM1` / `M5IOE1` | `0x6E` (`IRQ GPIO 12`) / `0x4F` | Botón rojo Glance, carga 185/425 mA, resets (`IO4/5`), motor (`IO9`) |
| **IMU 6 Ejes (`BMI270`)** | Acelerómetro + Giroscopio | `0x68` (I2C interno) | Boca abajo activa Stage Glance; boca arriba despierta |
| **Audio (`ES8311` + `AW8737A`)** | `MCLK` / `BCLK` / `WS` / `DOUT` | `GPIO 18` / `17` / `15` / `21` | Altavoz integrado (`I2S0` + amplificador `IO10`) |
| **RTC Hardware (`RX8130CE`)** | Reloj + Calendario | `0x32` (I2C interno) | Fecha/hora real (sincronizado al abrir el portal desde el móvil) |
| **Botones Físicos** | `BtnB` / `BtnA` / `BOOT` / Rojo | `GPIO 1` / `GPIO 2` / `GPIO 0` / `M5PM1` | `BtnA` despierta de *Deep Sleep* (`ext0`); botón rojo alterna Glance |

---

## Estructura del Repositorio

```text
kairos-remote/
├── VERSION                         # Versión base (semver) usada por el firmware y Releases CI
├── platformio.ini                  # Entornos m5stack_stopwatch_c152 y tests native
├── partitions_16MB.csv             # Tabla de particiones 16 MB
├── .github/workflows/
│   ├── ci.yml                      # Tests Unity, cppcheck y compilación C152
│   ├── release.yml                 # Release automático con .bin fusionado en cada merge a main
│   └── pages.yml                   # Publicación de docs/ y demo reveal.js en GitHub Pages
├── include/
│   ├── app_version.h               # Define KAIROS_APP_VERSION (estampado en release CI)
│   ├── board_pins.h                # Pines y capacidades del M5Stack StopWatch C152
│   ├── lv_conf.h                   # Configuración LVGL 8.4 (RGB565 swap, fuentes, QR)
│   └── lv_mem_psram.h              # Asignador LVGL en PSRAM
├── src/
│   ├── main.cpp                    # Arranque hardware, ConfigStore, IMU, WebConfig, Glance y LVGL
│   ├── config/                     # app_config.h y config_store (persistencia NVS completa)
│   ├── net/                        # web_config (SoftAP Kairos-Setup + portal cautivo HTTP/JSON)
│   ├── drivers/                    # co5300, touch_stopwatch, m5pm1, m5ioe1, rx8130, bmi270, buttons
│   ├── ble/                        # hid_keyboard (NimBLE HID) y hid_keymap
│   ├── audio/                      # haptic_click (ES8311 + patrones vibración 10m/5m/00:00)
│   ├── power/                      # power_manager (M5PM1, Glance AMOLED, IMU posture, Deep Sleep)
│   └── ui/                         # ui_manager, i18n, screen_nav, screen_stage, screen_timer, screen_device, screen_about
├── test/test_core_logic/           # 21 pruebas unitarias Unity en host (pio test -e native)
├── tools/lvgl_preview/             # Renderizador headless LVGL para docs/assets/
└── examples/revealjs-demo/         # Presentación reveal.js 2D con HUD validador de teclas
```

---

## Manual de Uso

### Emparejamiento Bluetooth
1. Enciende el M5Stack StopWatch C152 por USB-C o con el **botón rojo** superior.
2. En tu ordenador (macOS, Linux o Windows), abre Ajustes de Bluetooth y empareja **`Kairos-remote`**.
3. El icono Bluetooth de la barra superior cambiará de gris a azul cian (`#60A5FA`) al conectarse.
4. Pulsa el icono de altavoz superior para silenciar los clics sonoros manteniendo activa la vibración.

### Pantallas, Háptica y Sensores

1. **Pantalla 1 — Navegación Principal**: 4 arcos exteriores 90° (`EN/ES/CA`) + botón central `NEXT` / `AVANCE` / `ENDAVANT`.
2. **Pantalla 2 — Control de Escenario (`reveal.js`)**: *Overview*, *Q* (Q&A), *Home*, *Fullscreen* y *OK* (localizados).
3. **Pantalla 3 — Cronómetro (`01:00` – `120:00` + Overtime)**:
   - Interfaz por estados con iconos y anillo de progreso: **`−` / `+`** (mantener para repetir) para ajustar la duración en *Ready*, botón principal **`▶` / `❚❚` / `■`**, chip **`+1`** en vivo, mantener **`↺`** (**1.5 s**, con anillo de llenado) en *Paused* para volver a la duración configurada, y cuenta progresiva en rojo (**`+MM:SS`**) al superar **`00:00`**.
   - **Patrones hápticos por vibración**: **2 pulsos cortos** al quedar **10 minutos**, **3 pulsos cortos** al quedar **5 minutos** (cifras y anillo en ámbar) y **1 pulso largo** + alarma sonora al llegar a **`00:00`**.
4. **Pantalla 4 — Menú, Wi-Fi y Energía**:
   - Selector de idioma **`EN` / `ES` / `CA`**.
   - Carga rápida **`FAST CHG 425mA / STD CHG 185mA`**.
   - **`WIFI CONFIG`**: Abre el punto de acceso **`Kairos-Setup`** (contraseña **`kairos1234`**, URL **`http://192.168.4.1/`**) para ajustar desde el móvil idioma, audio, vibración, IMU, tiempos de Glance/Deep Sleep, minutos de alerta, perfil QR (nombre, handle y enlace) y **sincronizar el reloj RTC con la hora del teléfono**.
   - **`HOLD 1.5s: POWER OFF`**: Apagado limpio desde la pantalla.
5. **Pantalla 5 — Sobre mí (QR)**:
   - Muestra **`Kairos Remote v1.1.0`**, código QR nativo (`lv_qrcode`) al perfil configurado (`https://www.linkedin.com/in/anyulled/` por defecto), **`Anyul Rivas`** y **`@anyulled`**.

### Recuperación automática de la fecha y la hora

En **WIFI CONFIG → Automatic Clock Recovery**, guarda una red Wi-Fi de 2,4 GHz con acceso a Internet y la regla de tu zona horaria. Para la España peninsular, usa `CET-1CEST,M3.5.0,M10.5.0/3`. Para UTC, usa `UTC0`.

Si el reloj interno pierde la fecha y hora, Kairos intenta recuperarlas mediante NTP en la red guardada. Apaga el Wi-Fi tras sincronizar o al cabo de 20 segundos. Si la red no está disponible, vuelve a intentarlo a los cinco minutos mientras el dispositivo siga despierto. Puedes usar **Sync RTC Clock from Phone** en cualquier momento desde **WIFI CONFIG**.

### Control del Modo Stage Glance
- **Botón rojo superior**: Pulsación corta **activa o desactiva Stage Glance** (pantalla AMOLED `#000000` al brillo configurado mostrando cuenta atrás o fecha/hora `Thu 3 Dec, 17:22`). Doble clic apaga por hardware; mantener `2 s` entra en modo descarga USB.
- **IMU 6 ejes (`BMI270`)**: Apoyar el reloj **boca abajo** activa Stage Glance automáticamente; darle la vuelta **boca arriba** vuelve a la interfaz completa.
- **Inactividad**: Tras **10 s** (configurable) entra en Glance; tras **15 min** sin BLE ni Wi-Fi entra en Deep Sleep (pulsa `BtnA` para despertar).
