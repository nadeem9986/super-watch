# Super Watch (`esp32dev`) — Complete Architecture & Feature Flow

This document explains how **Super Watch** works from end to end in simple language, with Mermaid diagrams for every layer and feature.

---

## 1. High-Level System Architecture

The firmware runs on a **38-pin classic ESP32 (`ESP32-D0WD-V3`)** using **ESP-IDF 4.4.7 + Arduino 2.0.17** (configured in [platformio.ini](file:///C:/Users/nad/Desktop/super-watch/platformio.ini)). Two independent tasks communicate safely through **FreeRTOS queues**:

- **Arduino Task (`loop()` in [src/main_esp32.cpp](file:///C:/Users/nad/Desktop/super-watch/src/main_esp32.cpp))**: Reads buttons, updates apps/games/clocks, draws into a 1 KB framebuffer (`fb[1024]`), and sends changed bytes to the SSD1306 OLED over I2C.
- **Native NimBLE Host Task ([src/ble_phone.c](file:///C:/Users/nad/Desktop/super-watch/src/ble_phone.c))**: Handles Bluetooth Low Energy advertising (`"NWatch 32"`), iPhone ANCS/CTS client discovery, and the custom Android GATT server (`0xFFE0`).

```mermaid
flowchart TB
    subgraph HW["Hardware Layer (ESP32 38-Pin Dev Module)"]
        OLED["SSD1306 128x64 OLED (I2C 0x3C, SDA=21, SCL=22)"]
        RTC["Optional DS3231 RTC (I2C 0x68)"]
        BTNS["3 Physical Buttons (LEFT=25, SELECT=26, RIGHT=27 to GND)"]
        NVS["ESP32 Flash NVS (Preferences + BLE Bonds)"]
    end

    subgraph FW["Firmware Layer (ESP-IDF + Arduino)"]
        MAIN["Arduino App Loop (src/main_esp32.cpp)"]
        FB["1KB Framebuffer fb[1024] + Diff Flush"]
        RE["RoboEyes Engine (src/robo_eyes.h)"]
        BLE["Native NimBLE Task (src/ble_phone.c)"]
        ANCS["Incremental ANCS Parser (src/ancs_parser.h)"]
        Q["FreeRTOS Queues: notices, times, buttons_q, robo_q"]
    end

    subgraph PHONES["Phone Clients"]
        IOS["iPhone (ANCS Notifications + CTS Time)"]
        AND["Android Chrome / Web Bluetooth (remote.html)"]
    end

    BTNS --> MAIN
    MAIN --> FB --> OLED
    MAIN <--> RTC
    MAIN <--> NVS
    MAIN <--> RE
    MAIN <--> Q

    Q <--> BLE
    BLE <--> ANCS
    IOS <-->|"BLE Peripheral + GATT Client"| BLE
    AND <-->|"BLE GATT Service 0xFFE0 (0xFFE1 / 0xFFE2)"| BLE
```

---

## 2. Build & Flash Partition Architecture

The same repository builds for both **ESP32-C3 Super Mini** and **classic 38-pin ESP32 Dev Module**. [src/CMakeLists.txt](file:///C:/Users/nad/Desktop/super-watch/src/CMakeLists.txt) picks the main source file automatically at compile time, while [partitions.csv](file:///C:/Users/nad/Desktop/super-watch/partitions.csv) defines the 4 MB flash layout.

```mermaid
flowchart LR
    INI["platformio.ini"] -->|"env:esp32-c3-supermini"| C3["src/main.cpp (SH1106 C3)"]
    INI -->|"env:esp32dev"| E32["src/main_esp32.cpp (SSD1306 ESP32)"]
    C3 --> SHARED["Shared: ble_phone.c + ancs_parser.h"]
    E32 --> SHARED
    E32 --> REH["src/robo_eyes.h"]

    subgraph FLASH["4MB Flash Layout (partitions.csv)"]
        P0["0x09000: nvs (20KB - settings and BLE bonds)"]
        P1["0x0E000: otadata (8KB)"]
        P2["0x10000: app0 (1.25MB - active firmware)"]
        P3["0x150000: app1 (1.25MB)"]
        P4["0x290000: spiffs (1.37MB)"]
        P5["0x3F0000: coredump (64KB)"]
    end
```

---

## 3. Boot & Initialization Sequence

On classic ESP32, Arduino's `initArduino()` normally frees all Bluetooth controller RAM if `btInUse()` returns `false`. [src/ble_phone.c](file:///C:/Users/nad/Desktop/super-watch/src/ble_phone.c) overrides `btInUse()` to return `true` so NimBLE can initialize cleanly 3.5 seconds after boot.

```mermaid
sequenceDiagram
    participant ROM as ESP32 Bootloader
    participant ARD as initArduino()
    participant SET as setup()
    participant LOOP as loop()
    participant BLE as blePhoneInit()

    ROM->>ARD: Load app from 0x10000
    ARD->>BLE: Call btInUse() -> returns true (keeps BT RAM)
    ARD->>SET: Enter setup()
    SET->>SET: Set CPU to 80 MHz, Serial 115200
    SET->>SET: faceEyes.begin(px) & appEyes.begin(px)
    SET->>SET: oledInit() on SDA=21, SCL=22 (dim 0x18 contrast)
    SET->>SET: loadConfig() from NVS + rtcInitialize()
    SET->>SET: Play boot terminal, SUPER WATCH splash, loading bar
    SET->>LOOP: Schedule bleInitAt = millis() + 3500ms
    LOOP->>BLE: After 3.5s, call blePhoneInit(false)
    BLE->>BLE: esp_nimble_hci_and_controller_init()
    BLE->>BLE: Register GATT service 0xFFE0 (0xFFE1 & 0xFFE2)
    BLE->>BLE: Start NimBLE host task & advertise "NWatch 32"
```

---

## 4. Main Loop, Input & Screen Navigation

Every iteration of `loop()` (with a `3 ms` yield) drains BLE queues, reads either physical GPIO buttons or virtual BLE buttons, updates active timers/physics, and redraws the screen at ~**24 FPS** (`42 ms` frame interval). `flush()` only transmits OLED pages/columns that changed compared to `sentFb[1024]`.

```mermaid
flowchart TD
    START["loop() tick"] --> BLEPOLL["processBlePhone(): drain times & notices queues"]
    BLEPOLL --> ROBOQ["Drain robo_q: apply ONLY if screen == ROBOEYES"]
    ROBOQ --> SLEEPCHK{"displaySleeping?"}
    SLEEPCHK -->|"Yes + Any Button or BLE Btn"| WAKE["wakeDisplay() (0xAF)"]
    SLEEPCHK -->|"Yes + Idle"| DELAY["delay(3) and return"]
    SLEEPCHK -->|"No"| INPUT["readKey() (GPIO 25/26/27) or blePhoneTakeButton()"]

    INPUT --> DISMISS{"notificationVisible && key != NONE?"}
    DISMISS -->|"Yes"| HIDE["Hide popup, consume key"]
    DISMISS -->|"No"| HANDLE["handle(key): update screen/cursor/app state"]

    HANDLE --> TICK["Update Breakout/Car (25ms), RTC sync (5s), Alarm check"]
    TICK --> RENDER{"millis - lastDraw >= 42ms?"}
    RENDER -->|"Yes"| DRAW["clear() -> draw screen -> composeTransition() -> flush() diff"]
    RENDER -->|"No"| AUTOSLEEP{"Sleep timeout reached?"}
    DRAW --> AUTOSLEEP
    AUTOSLEEP -->|"Yes"| GOSLEEP["enterDeviceSleep()"]
    AUTOSLEEP -->|"No"| DELAY
```

### Screen & App Hierarchy

```mermaid
stateDiagram-v2
    [*] --> WATCH: 12 Watchfaces (LEFT/RIGHT cycle)
    WATCH --> MENU: SELECT
    MENU --> SETTINGS: TIME & DATE / SLEEP / DIAG / DISPLAY
    MENU --> STOPWATCH
    MENU --> GAMES: BREAKOUT / CAR DODGE
    MENU --> ALARMS
    MENU --> CONNECTION: BLE On/Off & Reset Pairing
    MENU --> APPS: Apps Carousel
    MENU --> WATCH: EXIT or LONG_SELECT

    APPS --> STOPWATCH
    APPS --> CALC: Calculator
    APPS --> TORCH: Strobe / Bright Torch
    APPS --> ROBOEYES: RoboEyes App (Full Control)
```

---

## 5. Dual-Mode BLE Flow (iPhone vs. Android)

`"NWatch 32"` acts as **both** a GATT Client (for iPhone ANCS + CTS) and a GATT Server (for Android Web Bluetooth / nRF Connect).

```mermaid
sequenceDiagram
    participant PH as Phone (iPhone or Android)
    participant GAP as NimBLE GAP/GATT (ble_phone.c)
    participant PAR as ancs_parser.h
    participant APP as main_esp32.cpp

    PH->>GAP: Connect to "NWatch 32"
    GAP->>PH: Initiate LE Security (400ms later)

    alt iPhone (ANCS + CTS)
        PH-->>GAP: Pair/Encrypt OK
        GAP->>PH: Discover ANCS (7905F431-...) & CTS (0x1805)
        GAP->>PH: Subscribe to ANCS Data & Source CCCDs
        GAP->>PH: Read CTS Current Time (0x2A2B)
        GAP->>APP: Push BlePhoneTime -> update clock, RTC & NVS
        PH->>GAP: ANCS Notification UID
        GAP->>PH: Write Control Point (request App, Title, Message)
        PH-->>PAR: Stream attribute chunks
        PAR->>APP: Push BlePhoneNotification -> 12s OLED popup
    else Android (Chrome remote.html / nRF Connect)
        PH-->>GAP: Connected (bonded or unbonded; no forced disconnect)
        PH->>GAP: Write "1"/"2"/"3"/"4" to 0xFFE1 -> buttons_q
        GAP->>APP: blePhoneTakeButton() -> LEFT/SELECT/RIGHT/BACK
        PH->>GAP: Write 7-byte time to 0xFFE2 (or 'T'+7B to 0xFFE1)
        GAP->>APP: Push BlePhoneTime -> update clock, RTC & NVS
        PH->>GAP: Write "E:<cmd>" to 0xFFE1 -> robo_q
        GAP->>APP: Applied ONLY if screen == ROBOEYES
    end
```

---

## 6. RoboEyes Watchface vs. Watch App Isolation

RoboEyes ([src/robo_eyes.h](file:///C:/Users/nad/Desktop/super-watch/src/robo_eyes.h)) draws directly into `fb[1024]` via `px(x, y, on)`. Two separate `RoboEyesEngine` instances guarantee that the Watchface stays purely decorative while the Watch App has complete control:

```mermaid
flowchart LR
    CMD["BLE Command E:<cmd> on 0xFFE1"] --> RQ["robo_q"]
    BTN["Physical or Virtual Buttons"] --> KEY["handle(key)"]

    RQ --> CHK{"screen == ROBOEYES?"}
    CHK -->|"Yes (Watch App)"| APPEYE["appEyes.applyCommand()"]
    CHK -->|"No (Watchface / Menu)"| DROP["Ignored / Discarded"]

    KEY -->|"screen == ROBOEYES"| APPBTN["Cycle Mood / Trigger Blink-Laugh-Confused / Exit"]
    KEY -->|"screen == WATCH"| WBTN["Cycle 12 Watchfaces / Open Menu"]

    APPEYE --> RENDER_APP["Render Controlled RoboEyes"]
    FACEEYE["faceEyes (autonomous idle + autoblink)"] --> RENDER_FACE["Render Watchface #12 (ROBOEYES)"]
```

### Supported RoboEyes Commands (Watch App Only)
- **Moods**: `E:M:DEFAULT`, `E:M:HAPPY`, `E:M:ANGRY`, `E:M:TIRED`
- **Gaze Position**: `E:P:N`, `NE`, `E`, `SE`, `S`, `SW`, `W`, `NW`, `C` (or `E:J:dx,dy`)
- **Animations**: `E:A:blink`, `E:A:laugh`, `E:A:confused`
- **Toggles**: `E:T:cur:0/1` (curiosity), `cyc:0/1` (cyclops), `swt:0/1` (sweat), `hf:0/1`, `vf:0/1`, `auto:0/1`
- **Geometry & Reset**: `E:G:w,h,r,space` and `E:RESET`

---

## 7. Timekeeping, RTC, Alarms & Power Management

- **Software Clock**: `clockSeconds()` computes `(setH*3600 + setM*60 + (millis() - clockBase)/1000) % 86400`, so time keeps ticking accurately after disconnecting from any phone.
- **DS3231 Hardware RTC (Optional)**: If present at I2C `0x68`, `serviceRtc()` syncs from it every 5 seconds and `rtcWriteCurrent()` updates it whenever time is set via BLE or `SETTIME`.
- **Persistence**: `saveConfig()` writes time, date, watchface, brightness, invert, FPS, sleep timeout, alarm, and BLE toggle to NVS (`Preferences` namespace `"nwatch"`).
- **Alarms**: When `alarmOn` matches `alarmH:alarmM`, the display wakes and toggles inversion (`0xA6`/`0xA7`) for 30 seconds (any key dismisses) without corrupting the saved `invertDisplay` setting.
- **Sleep**: After `sleepTimeoutMs()` of inactivity (`5s`, `10s`, `15s`, `30s`, `60s`, or `OFF`), `enterDeviceSleep()` turns off the OLED (`0xAE`); if BLE is off it enters ESP32 deep sleep with GPIO wake, otherwise it keeps BLE alive with button wake.
