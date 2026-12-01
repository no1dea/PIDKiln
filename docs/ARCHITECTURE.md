# PIDKiln architecture notes

## Control path

- `Program_Loop` (FreeRTOS, core 0) advances the kiln FSM at ~1 Hz via a hardware timer semaphore.
- Pure control/safety math lives in `lib/PIDKilnLogic` and is covered by `pio test -e native`.
- HTTP/API read kiln state through `Kiln_ReadTelemetry()` (spinlock snapshot); they do not poke PID globals directly for display values.

## Firmware layout

`src/PIDKiln.ino` starts tasks. Translation units are grouped to match `build_src_filter`:

| Directory | Always linked | Role |
|-----------|---------------|------|
| `src/core/` | yes | Program loop, heat, faults, prefs, globals, time, debug, feature stubs |
| `src/drivers/` | per flag | Housing thermocouple, EMR, alarm, SSR2, energy |
| `src/ui/` | `PK_FEATURE_LOCAL_UI` | LCD and encoder |
| `src/net/` | per flag | WiFi, web host, HTTP, API, run archive |

`lib/PIDKilnLogic` stays the host-testable library. Editable web UI is `web/`; `scripts/compress_webassets.ps1` copies it into `data/` for LittleFS.

`include/PIDKiln.h` is the kiln-facing surface (program state, faults, prefs, telemetry). LCD types live in `include/ui/PIDKiln_lcd_internal.h`. HTTP and API bring-up live in `include/net/PIDKiln_http_internal.h`.

## Web / LCD modules

| Module | Role |
|--------|------|
| `src/net/PIDKiln_http.cpp` | HTML UI routes, prefs, indexes, chart/vars JSON |
| `src/net/PIDKiln_http_programs.cpp` | `/load.html`, `/delete.html` |
| `src/net/PIDKiln_http_ota.cpp` | Firmware OTA + optional LCD screenshot |
| `src/net/PIDKiln_api.cpp` | `/api/v1` JSON peer API |
| `src/ui/PIDKiln_lcd.cpp` | Main views, menu, prefs, about, helpers |
| `src/ui/PIDKiln_lcd_programs.cpp` | Program list / summary / delete / quick program |

## Auth

- HTTP Basic via `WebHost_Auth`. Empty `Auth_Password` disables auth (first-boot); set a password before LAN exposure.
- Shipped `data/etc/pidkiln.conf.example` defaults leave auth and SoftAP passwords blank; copy to `pidkiln.conf` locally (gitignored).

## Arduino-ESP32 4.x validation checklist

Not validated yet. When bumping the pioarduino platform zip in `platformio.ini`:

1. `pio run -e esp32-wrover-core` and `esp32-wrover-release`
2. Retest AsyncTCP / ESPAsyncWebServer bring-up and HTTP Basic
3. Confirm 1 Hz timer API (`timerBegin` / ISR) still matches Arduino-ESP32 4.x
4. SoftAP + STA reconnect paths
5. Web OTA + `uploadfs` / Wokwi merged image
6. WDT / long kiln run stability
7. `pio test -e native` still green

## Future product surface (not implemented)

These would need new `PK_FEATURE_*` flags, env wiring, and docs — reserved for a later release:

- **MQTT** telemetry / run commands for Home Assistant or Node-RED
- **Home Assistant** MQTT discovery or REST sensor packaging
- HTTPS / signed OTA (larger lift on the Async stack)

Prefer feature-flagged modules matching EMR/SSR2 style rather than baking into every build.
