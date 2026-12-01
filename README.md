# pidkiln
PIDKiln is PID temperature controller, for any task involving high temperatures - like burning ceramic, glass fusing, soft metal melting, burning lost wax casting forms - and probably much more.

## Key features:
- Interface accessible both from LCD screen and WWW Webpage
- Unlimited (limited only by storage) temperature programs number; each program is a `pidkiln.program/v1` JSON file (≤10KiB, ≤40 steps) — see [`docs/pidkiln.program.v1.schema.json`](docs/pidkiln.program.v1.schema.json)
- On-device visual curve editor at `/program_edit.html` (mobile-first, vanilla JS) — New/Edit from Manage programs
- Optional Curve Companion on git branch `companion-svelte` — Svelte desktop/Docker editor for programs off-device
- Internal ESP LittleFS storage for programs, data, runs, configuration (perhaps later SD - but I'm not sure yet)
- Local preferences on disk, editable with Web interface
- Online monitoring, program management, editing, graphs and kiln control
- Build in clock synchronised with NTP servers (if Internet connected)
- Safety features build in (temperature run out protection, probe failure, SSR failure, kiln insulation failure)
- Online PIDKiln firmware upgrade with web interface
- Syslog type, over the network (UDP) logging to remote server
- ...simply cool and cheap (comparing to commercially available products) all in one solution

### Sample LCD screens
![LCD menu sample](docs/hardware/images/PIDKiln_LCD_sample2.png)
### Sample Web interface window
![Web interface](docs/hardware/images/PIDKiln-web-chart.jpg)

## Required components:
- ESP32-Wrover board (I've used TTGO with MicroSD)
- MAX31855 breakout board
- K-type thermocouple
- DC->AC solid state relay

Kind of optional, but recommended:
- 128x65 dot matrix LCD 12864B v2
- Rotary encoder with button

Optional:
- DC/AC secondary relay - like SLA-05VDC-SL-C (240V/30A) mechanical relay
- Additional MAX31855 board with K-type thermocouple for housing temperature measuring
- Coil power meter - 30A/1V. This is contact less power meter that generates small current when energy flows inside it's coil. Mine already had burden resistor - so on output it produces -1V to 1V, proportionally it's coil rated for 30A. We just need to measure it to know how much juice flows to the heater.
- Perhaps a kiln :)

## BOM and expenses

Total expenses for this set should be around 30-40$
- ESP32-Wrover board: 11-14$ if exactly like mine, but other ESP32-Wrover you can bought for 6$+
- MAX31855 board: ~2$
- K-type thermocouple: 1$-10$ - depending on max temperature it can withstand
- LCD 12864B: ~5$
- Encoder: 1$
- SSR: 4$ + 4$ for radiator
- 2x10nF capacitors (at least 10nF - with higher capacitance you will have bigger hysteresis, but this actually may be favorable - for now I use 100nF on both MAX31855)

- Mechanical relay EMR SLA-05VDC-SL-C (Songle): 3$


## Why this configuration?

I've already used "kind of" controller made on Linux server and cron procedures, and it was ok.. for a while. Then I bought cheap Chinese controller PC410, just to find out, it is missing most of required stuff (that original PC410 should have), and I already was accustom to be able to see everything over Internet.
So I've made few attempts with Arduino - it was fine, but since I need remote access - ESP will be much better choice. I've started to work on ESP8266, but being afraid that I will be lacking some GPIOs - I've moved to ESP32. And since price difference is negligible, this is the platform of choice for this project.
It is also beneficial, because it has build in flash memory, that I can use for all required data - without need of connecting additional SD cards. Since I had ESP-Wrover (not ESP32-Wroom), I've also utilised it's PSRAM, but since PIDKiln 1.2 you can also use Wroom module (see Wiki).

MAX31855 comparing to more available MAX6675, is better choice since it allow us to work up to 1350C and it has 3,3V logic.

LC12864B is perhaps not the best choice, but I simply had this one already (I've used if before for my 3D printer). Perhaps later I'll change it. Problem with this LCD is that it has 5V logic. Sometimes it works on 3,3V (depending on version), in my case it does. But since it's one way communication (only MISO) hooking it up to 5V for both logic and back light works and does not crash my board. Clean solution would be to use logic voltage translator (there is plenty of them for 1$).

Relays - Main relay is SSR (Solid State Relay) type. It's because we need to switch it fast and often - SSR can do it, but it will get hot, so make sure you have good radiator. Also if you are going to use cheap Chinese knock offs, make sure it's rated twice the output current of your heater(s).
All relays may fail, and they may fail in closed (conductive) state. Because of it, I've also implemented second stage EMR (Electromechanical Relay) relay in case of SSR failure. It's mechanical, so it won't get hot too much. This will allow to turn off the kiln, in case of SSR failure, with EMR (and other way around too). This additional relay (SLA-05VDC-SL-C) is optional.

Initially for kiln housing temperature readout I wanted to use thermistors, but since I've already had MAX31855 connected (and it costs 2$), using additional one requires only 1 new GPIO on ESP. Without hassle to provide reference voltage etc. Low temperature thermocouples are also darn cheap.

## GPIO/PINs connection

Default digital GPIOs below can be overridden at runtime via **Preferences → Hardware pins** (or `Pin_*` keys in `/etc/pidkiln.conf`). Changes apply after reboot. HSPI (thermocouple) and VSPI (LCD) bus pins stay fixed. Avoid colliding pins.

**LCD**

Connected to one of three SPI on ESP32 - called VSPI (MOSI-23, MISO-19, CLK-18, CS-5)

ESP32	| LCD
--------|---------
+3.3V	| BLA (this can be also +5V if you wish)
GND	| BLK
4	| RST
GND	| PSB
+5V	| VCC (This should be - for ESP sake - 3,3V, but my LCD doesn't work with lower voltage. Try first with 3,3V)
GND	| GND
5	| RS
18	| E
23	| R/W

**Encoder**

ESP32	| Encoder
--------|---------
+3.3V	| 5V/VCC
GND	| GND
32	| Key
34	| S2
35	| S1

**MAX31855**

Connected to one of three SPI on ESP32 - called HSPI (MOSI-13, MISO-12, CLK-14) CS-27/15
Add 10nF capacitor to thermocouple input pins - it's a must to have reliable readout.

EPS32	| MAX31855 A
--------|---------
+3.3V	| VCC
GND	| GND
12	| SO/DO (slave output/data output)
14	| SCK (clock)
27	| CS (chip select)

EPS32	| MAX31855 B
--------|---------
+3.3V	| VCC
GND	| GND
12	| SO/DO (slave output/data output)
14	| SCK (clock)
15	| CS (chip select)

**Relays**

ESP32	| SSR
--------|-------
GND	| GND
19**    | IN

ESP32   | EMR (SLA-05VDC-SL-C)
--------|----------------
GND     | GND
21      | IN
5-48V*  | VCC

(*) Do not connect 5V from ESP - use external source. This can be any 5V-48V power supply with around 1W power.

(**) GPIO 19 by default (`DEFAULT_PIN_SSR1`). For an additional SSR (simultaneous with the first) use PIN 22.

**Power meter**

See the documentation for detailed instruction.

ESP   | 30A/1V
------|--------
3,3V  | 3,3V
GND   | GND
33    | most outside mini jack connector

**Alarm**

This ALARM_PIN goes HIGH when program ABORT is called (somethings wrong, or user triggered). You can connect this pin to buzzer or small relay to trigger some other action on failure.

ESP   | Relay/Buzzer
------|-------------
GND   | GND
26    | +3,3V

**Minimal configuration of PIDKiln**

![PIDkiln minimal wiring](docs/hardware/PIDKiln_Wiring-min.png)

**Standard configuration of PIDKiln**

![PIDkiln wiring](docs/hardware/PIDKiln_Wiring.png)

## Power consideration

Preferably you should power your PIDKiln device with regulated 5V. This way you can power ESP32 board through VIN (do not use VIN and USB at once!) pin and use 5V to directly power EMR relay (around 185mA) and LCD backlight (depends of brightness).
You could power board with just USB, but 5V output from my board (ESP32-Wrover TTGO with microsd) is too weak to handle EMR and LCD and most of other boards even do not have 5V out. You could also use VIN as 5V Vout (this pin should be connected directly to USB 5V output) - but then you are limited by USB output and how much board traces can handle.

## Installation (PlatformIO — supported path)

PIDKiln **v1.6+** builds with **PlatformIO** and the **pioarduino** ESP32 platform (Arduino-ESP32 **3.3.x**). Dependencies are pinned in [`platformio.ini`](platformio.ini). Thermocouples use an in-tree MAX31855 driver ([`include/PIDKiln_max31855.h`](include/PIDKiln_max31855.h)): single HSPI transfer per sample, fault classify/report, dual CS (kiln + housing).

This is the short version — for hardware assembly see the [Wiki](https://github.com/Saur0o0n/pidkiln/wiki/Hardware-assembly).

1. Assemble hardware as specified above.
2. Install [PlatformIO Core](https://platformio.org/install/cli) (or the VS Code / Cursor PlatformIO extension).
3. Clone this repository and open it as the PlatformIO project root.
4. Copy [`data/etc/pidkiln.conf.example`](data/etc/pidkiln.conf.example) to `data/etc/pidkiln.conf` and edit WiFi credentials and preferences.
5. Build and flash firmware (Wrover / PSRAM default env = full kit):
   - `pio run -e esp32-wrover`
   - `pio run -e esp32-wrover -t upload`
6. Upload the LittleFS image from `data/`:
   - `pio run -e esp32-wrover -t uploadfs`
7. For boards without PSRAM use `-e esp32-wroom` instead.
8. For production builds see **Production flash** below (`esp32-wrover-release`).

### Flash on Windows

PowerShell walkthrough for a first flash (same env names as above).

1. Install [PlatformIO Core](https://platformio.org/install/cli) or the VS Code / Cursor PlatformIO extension. After a CLI install, open a **new** terminal so `pio` is on `PATH`.
2. Plug in the ESP32 over USB. Most boards need a **CP210x** or **CH340** USB–serial driver; Device Manager should show a `COMx` port.
3. Clone this repository and open it as the PlatformIO project root.
4. Copy [`data/etc/pidkiln.conf.example`](data/etc/pidkiln.conf.example) to `data/etc/pidkiln.conf` and edit WiFi / prefs before the first filesystem upload.
5. Build, flash firmware, then upload LittleFS (default Wrover / PSRAM env):

```powershell
pio run -e esp32-wrover
pio run -e esp32-wrover -t upload
pio run -e esp32-wrover -t uploadfs
```

6. If upload cannot find the board: `pio device list`, then pass the port explicitly, e.g. `pio run -e esp32-wrover -t upload --upload-port COM3` (and the same `--upload-port` for `uploadfs`). You can also set `upload_port = COMx` under the env in [`platformio.ini`](platformio.ini).
7. Without PSRAM use `-e esp32-wroom`. For production see **Production flash** below.
8. Serial log (115200): `pio device monitor -e esp32-wrover`

### Production flash

Use env `esp32-wrover-release`: `DEBUG=0` and larger dual-OTA app slots via [`partitions/ota_large_app.csv`](partitions/ota_large_app.csv) (1408 KiB apps, 1152 KiB LittleFS). That table differs from the debug envs’ `default.csv`, so **the first time** you switch to (or from) this env you must full-erase the flash. Erase wipes programs, runs, and `pidkiln.conf` on the device.

1. Backup anything you need from the device (programs, `pidkiln.conf`) via the web UI if the kiln is still reachable.
2. Ensure local [`data/etc/pidkiln.conf`](data/etc/pidkiln.conf) is ready (copy from [`pidkiln.conf.example`](data/etc/pidkiln.conf.example) if needed) — it is what `uploadfs` writes.
3. Full erase, then flash firmware and LittleFS:

```
pio run -e esp32-wrover-release -t erase
pio run -e esp32-wrover-release -t upload
pio run -e esp32-wrover-release -t uploadfs
```

4. On Windows, if the port is not auto-detected, add `--upload-port COMx` to `erase` / `upload` / `uploadfs` (same as **Flash on Windows**).
5. Later production updates on the **same** partition table: `upload` (and `uploadfs` only if `data/` changed). Skip `erase` unless you change partition CSV again or need a clean slate.
6. Serial log: `pio device monitor -e esp32-wrover-release`

Web OTA afterwards can update the app partition only; refresh LittleFS with `uploadfs` when needed.

### Compile-time feature packs

Optional hardware and I/O stacks are selected by **PlatformIO env**, not by commenting pin `#define`s. Flags live in [`include/PIDKiln_features.h`](include/PIDKiln_features.h) (every `PK_FEATURE_*` must be `0` or `1`; illegal combos fail at compile time). Unused `.cpp` modules are dropped via `build_src_filter`.

| Env | What you get |
|-----|----------------|
| `esp32-wrover` / `esp32-wrover-release` / `esp32-wroom` | Full kit: LCD+encoder, WiFi, HTTP, JSON API, runs, EMR, alarm, housing TC, syslog |
| `esp32-wrover-web` | Headless web + API (no LCD/encoder / no U8g2) |
| `esp32-wrover-api` | Headless JSON API only (`HTTP=0`, no browser UI) |
| `esp32-wrover-local` | LCD+encoder + kiln extras, no WiFi/HTTP/API/syslog |
| `esp32-wrover-core` | Minimal: prefs, FS, PID/program, MAX31855-A, SSR1 only |

`PK_FEATURE_HTTP` and `PK_FEATURE_API` are independent; both require `PK_FEATURE_WIFI`. Product envs that enable HTTP also enable API. Shared `AsyncWebServer` host is in [`src/PIDKiln_webhost.cpp`](src/PIDKiln_webhost.cpp); UI routes stay in [`src/PIDKiln_http.cpp`](src/PIDKiln_http.cpp), JSON in [`src/PIDKiln_api.cpp`](src/PIDKiln_api.cpp).

SSR2 and energy meter are off in the named envs; enable `-DPK_FEATURE_SSR2=1` / `-DPK_FEATURE_ENERGY=1` and include the matching sources/libs if those peripherals are wired.

Firmware sources: sole sketch [`src/PIDKiln.ino`](src/PIDKiln.ino); modules are `src/PIDKiln_*.cpp` (heat, lcd, input, http, api, webhost, net, runs, emr, alarm, housing_tc, …). Pure logic for host tests lives in [`lib/PIDKilnLogic`](lib/PIDKilnLogic).

### Remote JSON API (`/api/v1`)

Peer to the browser UI — stable JSON, not HTML form fields. Auth: HTTP Basic (`Auth_Username` / `Auth_Password`). Content-Type: `application/json; charset=utf-8`. Temps in °C; timestamps as Unix epoch seconds. Errors use a small envelope: `{"err":"…","msg":"…","code":409}`. Successful actions return `204` with no body. Poll `/status` no faster than about every 2–5 s.

**Implemented (v1 Core)**

| Method | Path | Notes |
|--------|------|-------|
| `GET` | `/api/v1` | Discovery: `api`, `v`, `features` |
| `GET` | `/api/v1/health` | `{ok, uptime_s}` (auth required) |
| `GET` | `/api/v1/status` | Live kiln snapshot (see below) |
| `POST` | `/api/v1/run/start` | Resume if paused, else start loaded program |
| `POST` | `/api/v1/run/pause` | Pause running program (`409` if not running) |
| `POST` | `/api/v1/run/resume` | Resume only (`409` if not paused) |
| `POST` | `/api/v1/run/end` | End active run |
| `POST` | `/api/v1/run/abort` | Abort + user-abort error |
| `POST` | `/api/v1/programs/load` | Body `{"name":"program1.json"}` |

`GET /api/v1/status` fields: `kiln_c`, `set_c`, `case_c`, `int_c`, `state`, `error`, `error_name`, `fault_stage`, `fault_lane`, `step`, `steps`, `heat_pct`, `ramp_cps`; optional `run_name`, `start_ts`, `eta_ts` when a run is loaded. Abort `error` ordinals are not stable across releases — prefer `error_name`. Run states include fault hold (`PR_FAULT_HOLD`). Soft TC faults use per-sensor grace then optional SSR-off fault hold before abort.

**Also implemented**

- `GET /api/v1/telemetry` — same JSON as `/status`
- `GET /api/v1/run` — run name/state/step/timestamps
- `GET /api/v1/programs` — `{programs:[{file,name,description,bytes,sel},…]}` from the on-device index (`file` is the LittleFS filename; `name`/`description` come from the program JSON)

**Still reserved (not implemented yet)**

- `GET /api/v1/programs/{name}`, later `PUT`/`DELETE`
- Runs list/get/delete; `GET /api/v1/system`, reboot; prefs read/`PATCH`
- Never via API: firmware OTA, raw conf download, LCD/screenshot, secrets in JSON

See also [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) (module map, auth, ESP32 4.x checklist, MQTT/HA future notes).

Smoke (device on LAN). Shipped defaults leave `Auth_Password` empty (HTTP Basic off until you set one in Preferences). After setting a password:

```
curl -u admin:<password> http://<ip>/api/v1/status
curl -u admin:<password> -X POST http://<ip>/api/v1/run/pause
curl -u admin:<password> -X POST http://<ip>/api/v1/run/resume
curl -u admin:<password> -H "Content-Type: application/json" \
  -d "{\"name\":\"program1.json\"}" http://<ip>/api/v1/programs/load
```

Build checks: `pio run -e esp32-wrover` (HTTP+API) and `pio run -e esp32-wrover-api` (API only).

**Local JS/CSS:** edit pages and scripts under `web/`. `scripts/compress_webassets.ps1` copies them into `data/` (the LittleFS image) and writes `.gz` siblings. uPlot lives in `web/vendor/` and ships as `.gz` only. The curve editor source is `web/js/program_editor.src.js`; the script minifies it to `data/js/program_editor.js`.

**Pre-LittleFS installs (v1.5 and older):** there is no in-place filesystem conversion. Backup programs and `pidkiln.conf`, flash the new firmware + LittleFS image (`uploadfs` or rebuild `data/`), then restore files via the web UI.

**Web OTA:** upload a firmware `.bin` only (app partition). Update LittleFS with PlatformIO `pio run -e … -t uploadfs` (or rebuild `data/` into the merged Wokwi image).

**Arduino-ESP32 4.x:** not validated in this release. Expect a platform URL pin bump in `platformio.ini` plus retest of AsyncTCP, WDT, and OTA.

**Partitions / flash headroom:** debug envs keep Arduino `default.csv` (1280 KiB app0/app1, dual OTA). `esp32-wrover-release` uses [`partitions/ota_large_app.csv`](partitions/ota_large_app.csv) — still dual OTA, app slots 1408 KiB, LittleFS 1152 KiB. Changing partition tables requires erasing the device once; backup programs/`pidkiln.conf` first.

**Known leftovers (unused / historical names, kept for now):**
- `Generate_INDEX` / `Generate_RUNS_INDEX` — refresh in-memory directory lists for programs / runs
- Program/log dir loaders still skip a file named `index.html` (leftover from when indexes were written to the FS)
- LCD SW-SPI constructor remains commented as an alternate wiring path
- Dashboard chart uses **uPlot** with live series from `/PIDKiln_chart.json` (RAM ring); CSV under `/runs/` is the durable archive, browsable per run on the Runs site
- Bench-verify SSR1 on GPIO19, SoftAP prefs, and thermal-runaway abort on real hardware

### Tests without hardware

**Wokwi (recommended for boot / WiFi-AP / web UI / Serial):**

```
# PowerShell helper (buildfs must run before firmware merge)
./scripts/build_wokwi.ps1
```

Or manually (order matters — LittleFS must exist before the merge post-step):

```
pio run -e esp32-wrover -t buildfs
pio run -e esp32-wrover
```

That produces a **4 MiB** `.pio/build/esp32-wrover/firmware.merged.bin` (bootloader + partitions + app + LittleFS) via [`scripts/merge_firmware.py`](scripts/merge_firmware.py). [`wokwi.toml`](wokwi.toml) points at that file (not plain `firmware.bin` — Wokwi’s default table has no FS partition, so `LittleFS.begin()` fails).

Then start **Wokwi: Start Simulator** in the VS Code/Cursor extension (needs [`diagram.json`](diagram.json)), or upload the merged image on [wokwi.com](https://wokwi.com).

Useful in Wokwi: boot, WiFi/AP (limited), web UI, FreeRTOS tasks, Serial logs, basic GPIO. Thermocouple / LCD / SSR hardware is not fully simulated.

**Host unit tests (Unity / `[env:native]`):** requires a host C++ toolchain on `PATH` (MinGW-w64 or LLVM on Windows; `g++` on Linux/macOS). Suites:

- `test/test_logic` — filenames, program JSON parse, comments
- `test/test_safety` — temp / housing / runaway predicates
- `test/test_program` — ETA and step-capacity helpers
- `test/test_control` — setpoint ramp FSM, threshold/pause, SSR window, heat %
- `test/test_max31855` — MAX31855 decode, fault masks, classify/describe, bus-dead
- `test/fixtures` — bench programs (`vfail*`, `test_*`) kept off the LittleFS image. `data/programs/` ships `program1.json` and `program2.json` only.

```
pio test -e native
```

CI runs the same command on Linux (`.github/workflows/native-tests.yml`).

### Legacy Arduino IDE notes

Arduino IDE is no longer the supported install path. Historical core matrix: PIDKiln &lt;v1.2 → ESP32 &lt;2.0.x; v1.2+ → 2.0.x; v1.5+ → 3.x; v1.6+ → 3.3.x via PlatformIO/pioarduino. Libraries are locked in `platformio.ini` (ESP32Async forks, not me-no-dev). MAX31855 is in-tree (no Adafruit/BusIO). Template delimiter `~` is set by `-DTEMPLATE_PLACEHOLDER=126` (ASCII for `~`) — no manual library patch.

## Documentation

- Most of the documentation you can find on [PIDKiln github page](https://github.com/Saur0o0n/pidkiln/wiki) - so please use it
- Some less formal updates information and step by step instructions will be on [my webpage](https://adrian.siemieniak.net/portal/tag/PIDKiln/)
- Visual program authoring (desktop): git branch `companion-svelte`; on-device: `/program_edit.html`

## Some future ideas

Almost all, what I had in mind is done.. so not much to write here :)
Perhaps...
- RTC clock for better timing and no Internet installations
- MQTT reporting
- HomeAssistant integration



