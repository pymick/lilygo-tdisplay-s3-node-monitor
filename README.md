# Homelab status display

Firmware for a LilyGO **T-Display-S3** (non-touch) that shows the health and
load of every homelab machine on the 1.9" LCD. It reads node_exporter metrics
from Prometheus over Wi-Fi. If Prometheus is down, it checks each machine
directly with a TCP connect to port 9100.

```
HomelabDisplay/
  HomelabDisplay.ino     setup() / loop()
  config.example.h       copy to config.h and edit (config.h is gitignored)
  platformio.ini         PlatformIO build: pinned core + libraries, board settings, OTA env
  settings.h             defaults for everything config.h leaves out, board pins
  net.cpp/.h             Wi-Fi, reconnect watchdog, NTP, OTA
  prometheus.cpp/.h      PromQL queries, node discovery, TCP fallback (background task)
  model.cpp/.h           per-node data shared by network task and UI
  ui.cpp/.h              screens (sprite in PSRAM, pushed in one go)
  buttons.cpp/.h         debounced short / long press
  sprites/*.png          night-screen pixel art (edit these)
  night_sprites.h        generated from sprites/ by tools/sprites/convert.ps1
  night_savers.h         night savers 2-4 (C++ ports of nightsavers/*.html)
  nightsavers/*.html     browser versions of savers 2-4, for trying out changes
  deploy/                server side: Docker Compose, Kubernetes (Helm / Flux)
```

## Hardware notes

All pins were checked against LilyGO's `pin_config.h` and the pin map in
their repo:

| Function             | GPIO |
|----------------------|------|
| LCD power enable     | 15 (must be HIGH, the firmware does this) |
| Backlight            | 38 (PWM, `BACKLIGHT_LEVEL`) |
| BOOT button          | 0  |
| User button          | 14 |
| LCD 8-bit bus        | D0-D7 = 39, 40, 41, 42, 45, 46, 47, 48; WR 8, RD 9, DC 7, CS 6, RST 5 |

**Orientation.** The board is mounted landscape with USB-C on the right. That
is `setRotation(1)` in TFT_eSPI, 180° from LilyGO's factory orientation
(`setRotation(3)`, USB-C on the left). Seen this way, **GPIO14 is the upper button** and **GPIO0 (BOOT) the lower button**.

- Upper button: previous node.
- Lower button: next node, so you step down the rack.
- Long press on either: back to the overview.

For about 4 s after power-on, the boot screen shows arrows that should point at
the two buttons and the USB-C port. Pressing a button lights up its label.
If the screen is upside down, switch `DISPLAY_ROTATION` between 1 and 3. If the button labels
are swapped, swap `BUTTON_UPPER_PIN` and `BUTTON_LOWER_PIN`.

## Building with PlatformIO (recommended)

[`platformio.ini`](platformio.ini) pins the esp32 core (2.0.14), TFT_eSPI and
ArduinoJson, and contains all the board settings. You don't need to set
anything in a Tools menu or edit library files. It works on Windows, macOS and Linux.

1. Install [PlatformIO](https://platformio.org/install): either the VS Code
   extension, or the command line tool (`pip install platformio`).
2. Copy `config.example.h` to `config.h` and edit it (see [First flash](#first-flash-usb)).
3. Connect the board by USB-C and run:

```
pio run -t upload        # build and flash; the first build downloads the toolchain
pio device monitor       # serial log
```

Updates over Wi-Fi, with the password from `OTA_PASSWORD` in `config.h`:

```
# PowerShell
$env:OTA_PASSWORD = "your-ota-password"; pio run -e ota -t upload
# macOS / Linux
OTA_PASSWORD=your-ota-password pio run -e ota -t upload
```

This uses `homelab-display.local`. If mDNS doesn't work on your network, add
`--upload-port 192.168.x.y`. Each build also writes
`.pio/build/t-display-s3/factory.bin`, a single image to flash at offset 0x0
with any ESP32 flashing tool.

On Windows, keep the project in a short path (for example `C:\src\...`). The
compiler fails with `CreateProcess: No such file or directory` when paths get
longer than 260 characters.

## Building with Arduino IDE

| Component | Version | Notes |
|---|---|---|
| Arduino IDE | 2.x | |
| esp32 core (Espressif) | **2.0.14** | LilyGO's tested version. TFT_eSPI does not work on 3.x. The sketch refuses to build on 3.x. |
| TFT_eSPI | 2.5.43 (from LilyGO's `libraries/` folder) | `User_Setup_Select.h` must include `User_Setups/Setup206_LilyGo_T_Display_S3.h`. Your copy already does. |
| ArduinoJson | 7.x (compiled with 7.4.3) | Library Manager: "ArduinoJson" by Benoit Blanchon |
| WiFi, HTTPClient, ArduinoOTA, Preferences, ESPmDNS | bundled with the core | |

Boards Manager URL (File > Preferences > Additional boards manager URLs):
`https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json`.
In Boards Manager, install **esp32 by Espressif Systems** and pick version **2.0.14**.

## Board settings (Tools menu)

These are the values from LilyGO's README. Bold rows matter.

| Setting | Value |
|---|---|
| **Board** | **ESP32S3 Dev Module** |
| **USB CDC On Boot** | **Enabled** |
| CPU Frequency | 240MHz (WiFi) |
| Core Debug Level | None |
| USB DFU On Boot | Disabled |
| Erase All Flash Before Sketch Upload | Disabled |
| Events Run On | Core 1 |
| **Flash Mode** | **QIO 80MHz** |
| **Flash Size** | **16MB (128Mb)** |
| JTAG Adapter | Disabled |
| Arduino Runs On | Core 1 |
| USB Firmware MSC On Boot | Disabled |
| **Partition Scheme** | **16M Flash (3MB APP/9.9MB FATFS)**. It has two 3 MB app slots, which OTA needs. |
| **PSRAM** | **OPI PSRAM** |
| **Upload Mode** | **UART0 / Hardware CDC** |
| Upload Speed | 921600 |
| **USB Mode** | **Hardware CDC and JTAG** |

LilyGO's warning about turning *USB CDC On Boot* off only applies to battery
power. The display runs on USB, and its serial output never blocks, even when
no computer reads it.

## First flash (USB)

1. Set up Prometheus and node_exporter first (see [Server side](#server-side)). Open
   `http://<prometheus-ip>:9090/targets` and check that every machine is **UP**.
2. Copy `config.example.h` to `config.h` and fill in:
   - Wi-Fi SSID and password
   - `PROM_HOST`, `PROM_PORT` and `PROM_JOB` (they depend on your setup, see [`deploy/README.md`](deploy/README.md))
   - `OTA_PASSWORD`
   - `TIME_ZONE`
   - `NODE_MAP`, using the `instance` labels exactly as the Targets page shows them.
3. Open `HomelabDisplay.ino` in Arduino IDE 2 and apply the board settings above.
4. Connect the board by USB-C, pick its COM port and click **Upload**.
   - If the upload does not start: hold **BOOT**, press and release **RST**
     (the small button on the side), release **BOOT**, then upload again.
   - When the upload has finished, press **RST**.
5. Check the orientation arrows on the boot screen. Open the Serial Monitor at
   115200 baud to see the log: Wi-Fi status and IP, Prometheus errors, nodes found.

Give the display a fixed IP with a DHCP reservation on your router. You can
also set `STATIC_IP` in `config.h`.

## Later updates over Wi-Fi (OTA)

1. The display must be on the same network and subnet as your PC (mDNS).
2. In Arduino IDE 2, open **Tools > Port**. Under *Network ports* it shows
   `homelab-display at 192.168.x.y`. Select it.
3. Click **Upload** and enter `OTA_PASSWORD` when asked. The display shows a
   progress bar and reboots into the new firmware.

If the network port does not show up (Windows firewall or mDNS problems), use
the tool that ships with the core:

```
%LOCALAPPDATA%\Arduino15\packages\esp32\hardware\esp32\2.0.14\tools\espota.exe ^
    -i 192.168.x.y -p 3232 --auth=YOUR_OTA_PASSWORD -f HomelabDisplay.ino.bin
```

To get the `.bin` file, use **Sketch > Export Compiled Binary**.

Keep the board settings exactly as they were for the USB flash. A different
partition scheme cannot be applied over OTA.

## Server side

The display reads node_exporter metrics from Prometheus.
[`deploy/README.md`](deploy/README.md) explains what it needs and has
ready-made setups for:

- **Docker Compose** on one machine (`deploy/docker-compose/`)
- **Kubernetes** with kube-prometheus-stack, via Helm or Flux
  (`deploy/kubernetes/`)
- **A Prometheus you already run**: only `PROM_HOST`, `PROM_PORT` and
  `PROM_JOB` need to match

### Adding a machine

1. Install node_exporter on it.
2. Add it to Prometheus. The steps for each setup are in `deploy/README.md`.
3. Within one refresh it shows up on the display at the end of the list. No
   reflash is needed, because nodes are discovered from Prometheus' `up` metric.
4. For a friendly name and a fixed position, add it to `NODE_MAP` in
   `config.h` in rack order and flash again (over OTA).

### Moving Prometheus

Change `PROM_HOST` (and `PROM_PORT`, if it changes) in `config.h` and flash
over OTA. Nothing else depends on where Prometheus runs.

## What the display does

| Screen | Content |
|---|---|
| Overview (default) | Made to be read from about 1 m away. Header: "x/y up", clock. One node: large name and state, then CPU / RAM / disk / temperature as big numbers with thick bars. Two or three nodes: one card each, with the name and the four values in a row. Values turn amber or red past the thresholds. More than three nodes: pages flip every 5 s. The bottom line only appears for Wi-Fi or Prometheus trouble, or when there are pages. |
| Detail | Large CPU %, 30 min CPU sparkline, RAM / disk / temperature bars, load 1/5/15 (and thread count), uptime, rx/tx. |
| Alert | Takes over when a node goes down. Shows each down node and when it went down. Any button dismisses it. It comes back if another node goes down, or if a node that recovered goes down again. |
| Night | From 23:00 to 06:00 local time: a looping animation with the clock and an up/down dot in the corner. `NIGHT_SAVER` picks it: 1 = runner (pixel cat jumping over obstacles), 2 = cube grid, 3 = square tunnel, 4 = infinite zoom, 0 = a random one each time the animation starts (never the same twice in a row). Any button shows the stats; after 15 min without a press the animation returns. Alerts still take over. Settings: `NIGHT_*` in `config.h`. Needs a valid clock. |

### Night screen sprites

The art is in `sprites/` as small PNGs. Edit them in any pixel editor
(Paint, Piskel, Aseprite, ...). One PNG pixel becomes 2 x 2 display pixels
(`NIGHT_SPRITE_SCALE`). Transparent pixels are not drawn, every other pixel
is drawn in its own colour.

| File | What it is |
|---|---|
| `runner-run-1.png`, `runner-run-2.png` | Running, two frames that alternate every 125 ms |
| `runner-jump.png` | In the air |
| `obstacle-1.png`, `obstacle-2.png` | The two things it jumps over (keep them under about 16 x 16) |
| `moon.png` | Top right corner |

Keep the three runner frames the same size. Up to 48 x 48 pixels each.
After editing, convert and check, then upload as usual:

```
.\tools\sprites\convert.ps1        # writes night_sprites.h
.\tools\screensim\build.ps1        # optional: tools/screensim/out/night-*.png (all four savers)
```

Colour means status only:

- Green: below 70 %.
- Amber: 70-90 %.
- Red: above 90 %, or the node is down.
- Grey: unknown or stale.

Temperature uses 70 / 85 °C instead. All thresholds are in `config.h`.

Refresh intervals:

- Current values: every 10 s, about 12 small requests.
- Sparklines: every 60 s, one `query_range` request.
- The detail screen returns to the overview after 30 s without input.

### When something fails

| Situation | Display |
|---|---|
| Wi-Fi drops | Amber "WI-FI LOST - RECONNECTING m:ss" banner. Last values stay visible, greyed out. Retries every 15 s and reboots after 30 min without Wi-Fi (`WIFI_REBOOT_AFTER_MS`). |
| Prometheus unreachable (2 failed polls) | Red "MONITORING OFFLINE - last update hh:mm" banner. Values are greyed out. Every 15 s each known machine gets a TCP check on port 9100, so up/down and alerts keep working. |
| A machine goes down | `up == 0` from Prometheus, or a failed TCP check, twice in a row: red dot, row shows "down since hh:mm", alert screen. |
| Display reboots while Prometheus is down | `NODE_MAP` machines, and machines discovered earlier (saved in flash), are still known and get TCP checks. |
| No internet (NTP) | The clock is taken from Prometheus' timestamps. |

## Troubleshooting

| Symptom | Fix |
|---|---|
| Screen stays black | Board settings wrong (PSRAM must be OPI). TFT_eSPI setup not selected: the build would stop with an error. |
| Wi-Fi never connects | The ESP32-S3 has 2.4 GHz only, so make sure the 2.4 GHz band is on. WPA3-only does not work, mixed WPA2/WPA3 does. Check the serial log. |
| "MONITORING OFFLINE" but Prometheus runs | Open `http://PROM_HOST:9090/api/v1/query?query=up` in a browser. Check the firewall on the Prometheus host. Check that `PROM_JOB` matches `job_name`. |
| "No nodes found - check PROM_JOB" | `PROM_JOB` differs from the job label in Prometheus: `"node"` for the Docker Compose setup, `"node-exporter"` for kube-prometheus-stack. See [`deploy/README.md`](deploy/README.md#checking-the-result). |
| A machine shows twice | The `NODE_MAP` entry differs from the `instance` label: compare with the Targets page. |
| TEMP shows "--" | The machine exposes no sensor. This is normal for VMs and containers. Adjust `TEMP_CHIP_REGEX` if a sensor exists under another chip name. |
| Network rates too low or 0 | The interface name doesn't match `NET_DEVICE_REGEX` (default `en.*\|eth.*\|wl.*`). Find the name with `node_network_receive_bytes_total` in Prometheus. |
| Disk "--" | Root is not reported as `/`. In Docker, run node_exporter with `--path.rootfs=/host`, as the compose file does (kube-prometheus-stack already does this). Or set `ROOT_MOUNTPOINT`. |
