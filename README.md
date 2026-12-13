# Homelab status display

Firmware for a LilyGO **T-Display-S3** (non-touch) that shows the health and
load of every homelab machine on the 1.9" LCD. It reads node_exporter metrics
from Prometheus over Wi-Fi. If Prometheus is down, it checks each machine
directly with a TCP connect to port 9100.

```
HomelabDisplay/
  HomelabDisplay.ino     setup() / loop()
  user_config.example.h  optional build-time defaults: copy to user_config.h (gitignored)
  platformio.ini         PlatformIO build: pinned core + libraries, board settings, OTA env
  settings.h             defaults for everything user_config.h leaves out, board pins
  cfg.cpp/.h             settings in use: saved on the device (NVS), else the defaults
  console.cpp/.h         serial console to change settings (type "help")
  portal.cpp/.h          setup hotspot with QR code (WiFiManager)
  webcfg.cpp/.h          settings page in your network, opened from the menu
  webcfg_page.h          the settings page itself (HTML, CSS, JS)
  improv.cpp/.h          Wi-Fi setup over USB from the installer page (Improv Serial)
  fwupdate.cpp/.h        firmware updates from GitHub, started from the settings page
  update_roots.h         certificates the update download trusts (tools/certs/make_roots.py)
  qr.cpp/.h              QR codes for the screens
  tz_list.h              time zones offered on the setup and settings pages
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
  web/index.html         browser installer page (GitHub Pages, ESP Web Tools)
  tools/pio/merge_bin.py build step: factory.bin and the installer files
  CHANGELOG.md           what changed in each version
```

## Hardware notes

All pins were checked against LilyGO's `pin_config.h` and the pin map in
their repo:

| Function             | GPIO |
|----------------------|------|
| LCD power enable     | 15 (must be HIGH, the firmware does this) |
| Backlight            | 38 (PWM, setting `backlight`) |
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
If the screen is upside down, switch the `rotation` setting between 1 and 3
(see [Settings](#settings)). The buttons follow automatically, so the upper
button is always "previous".

## Install from your browser (easiest)

1. Set up Prometheus and node_exporter first (see [Server side](#server-side)).
2. Open the **[installer page](https://pymick.github.io/lilygo-tdisplay-s3-node-monitor/)**
   in Chrome or Edge on a computer (Firefox, Safari and phones can't flash over USB).
3. Connect the display by USB-C, click **Connect and install** and pick its port.
   - First install: tick **Erase device** when asked.
   - Update: leave it unticked, and your settings are kept. (Once the
     display is mounted, [updating from the settings page](#updating-the-firmware)
     is easier.)
4. After a fresh install, the page offers to **connect the display to
   Wi-Fi**: pick your network and enter its password. The display joins
   over the USB cable (Improv Serial), with no phone needed.
5. Click **Visit device**. The display's settings page opens: enter your
   Prometheus address and time zone and tap **Save and restart**. Done.

Skipped the Wi-Fi step, or it didn't show up? The display shows a QR code
for setting it up from your phone instead: see
[First setup from your phone](#first-setup-from-your-phone). Connecting with
the installer page later works too: it offers *Visit device* (which opens the
settings page for 15 minutes, as the menu does) and *Change Wi-Fi*.

No build tools are needed. If connecting fails, hold **BOOT**, press and
release **RST**, release **BOOT**, and try again.

Every [release](https://github.com/pymick/lilygo-tdisplay-s3-node-monitor/releases)
also has the firmware as files, for other tools:

| File | Use |
|---|---|
| `homelab-display-<version>-factory.bin` | Fresh install with any ESP32 flashing tool, at offset `0x0`, e.g. `esptool.py --chip esp32s3 write_flash 0x0 homelab-display-1.5.0-factory.bin`. Blanks the settings. |
| `homelab-display-<version>-firmware.bin` | Update over Wi-Fi with your own tools, see [OTA](#later-updates-over-wi-fi-ota). Keeps the settings. |

## Building with PlatformIO (to change the code)

[`platformio.ini`](platformio.ini) pins the esp32 core (2.0.14), TFT_eSPI and
ArduinoJson, and contains all the board settings. You don't need to set
anything in a Tools menu or edit library files. It works on Windows, macOS and Linux.

1. Install [PlatformIO](https://platformio.org/install): either the VS Code
   extension, or the command line tool (`pip install platformio`).
2. Optional: copy `user_config.example.h` to `user_config.h` and enter your
   settings, so they are built in. Without it you set up the display from
   your phone after flashing (see [First setup](#first-setup-from-your-phone)).
3. Connect the board by USB-C and run:

```
pio run -t upload        # build and flash; the first build downloads the toolchain
pio device monitor       # serial log
```

With the VS Code extension, `pio` only works in terminals opened after the
extension has finished starting (when its icons appear in the status bar).
If PowerShell says *"pio is not recognized"*, close the terminal and open a
new one, or use the status bar buttons (→ upload, plug = serial monitor), or
the PlatformIO sidebar: *Quick Access > Miscellaneous > PlatformIO Core CLI*.
Wait for the first project setup to finish before the first build: two
builds at once in the same project fail with odd errors.

Updates over Wi-Fi, with the OTA password (setting `ota_pass`):

```
# PowerShell
$env:OTA_PASSWORD = "your-ota-password"; pio run -e ota -t upload
# macOS / Linux
OTA_PASSWORD=your-ota-password pio run -e ota -t upload
```

This uses `homelab-display.local`. If mDNS doesn't work on your network, add
`--upload-port 192.168.x.y`. Each build also writes
`.pio/build/t-display-s3/factory.bin`, a single image to flash at offset 0x0
with any ESP32 flashing tool (it blanks the settings), and
`.pio/build/t-display-s3/flasher/`, the files for the browser installer.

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
| WiFiManager | 2.0.17 | Library Manager: "WiFiManager" by tzapu |
| WiFi, HTTPClient, ArduinoOTA, Preferences, ESPmDNS, WebServer, DNSServer, QR code | bundled with the core | |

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
2. Optional: copy `user_config.example.h` to `user_config.h` and fill in your
   settings (the [Settings](#settings) section lists them). You can also skip
   this and set up the display from your phone after flashing.
3. Open `HomelabDisplay.ino` in Arduino IDE 2 and apply the board settings above.
4. Connect the board by USB-C, pick its COM port and click **Upload**.
   - If the upload does not start: hold **BOOT**, press and release **RST**
     (the small button on the side), release **BOOT**, then upload again.
   - When the upload has finished, press **RST**.
5. Without Wi-Fi settings the display shows a QR code: continue with
   [First setup](#first-setup-from-your-phone).
6. Check the orientation arrows on the boot screen.

The Serial Monitor (115200 baud) shows the log: Wi-Fi status and IP,
Prometheus errors, nodes found.

Give the display a fixed IP with a DHCP reservation on your router, or use
the `static_ip`, `gateway` and `subnet` settings.

## First setup from your phone

At a computer, the installer page sets up Wi-Fi right after installing (see
[above](#install-from-your-browser-easiest)). Without that: when no Wi-Fi is
set up, the display opens its own Wi-Fi network (`HomelabDisplay-XXXX`) and
shows a QR code.

1. Scan the QR code with your phone's camera and join the network it offers.
   If nothing happens, join `HomelabDisplay-XXXX` in your phone's Wi-Fi
   settings instead (it has no password).
2. The setup page opens by itself. Once your phone is connected, the display
   shows a second QR code: if the page didn't open, scan that one, or open
   `http://192.168.4.1` in the browser.
3. Pick your Wi-Fi and enter its password. Below that, enter the Prometheus
   IP, port and job (see [`deploy/README.md`](deploy/README.md)) and choose
   your time zone. Tap **Save**.
4. The display joins your Wi-Fi (this takes up to 20 seconds, and your phone
   may drop off the setup network meanwhile), restarts and shows your
   machines. Only Wi-Fi details that worked are saved: with a wrong password
   the display says so and the setup network stays open for another try.

**New Wi-Fi, or moved house?** Hold the upper button for 5 seconds and pick
**Hotspot** in the menu (see below), or type `wifi-setup` in the serial
console. The setup hotspot opens again with your current values filled in;
it closes by itself after 10 minutes if you don't use it.

Only Wi-Fi, Prometheus and the time zone are on the setup page. Everything
else is on the settings page.

## Changing settings from your phone

Hold the **upper button** for 5 seconds (the display counts down). A menu
opens with two items:

| Item | What it does |
|---|---|
| **Settings** | Shows a QR code for the settings page. Scan it with a phone on the same Wi-Fi as the display: machines (names, order), Prometheus, brightness, orientation, night screen, colours, time zone. |
| **Hotspot** | Opens the setup hotspot, for a new Wi-Fi network or password. |

The buttons move up and down; the selected item opens after 6 seconds
without a press. Without Wi-Fi, Hotspot is selected.

On the settings page, change what you like and tap **Save and restart**. The
display restarts to use the new values (about 20 seconds) and the page
reloads by itself.

**Why the walk to the display?** The settings page has no password. Instead
it only exists while it is open: picking Settings opens it for 15 minutes,
and nothing listens on the network otherwise. The address in the QR code
carries a key that is new each time (`?k=K7PX2M`); requests without it are
refused, so someone has to have seen the display to change anything. On a
computer, type the address shown under the QR code. Saving keeps the page
open across the restart; after 15 minutes it closes and the next change
needs a new code. A USB cable counts as being at the display too: *Visit
device* on the installer page opens the page the same way.

Machines appear on the page by themselves once Prometheus scrapes them. Give
one a name to pin it: named machines come first, in the order you set with
the arrows; the rest follow, named after their hostname. **+ add a machine by
address** is for a machine Prometheus does not scrape: the display then
checks it directly (up or down, no stats).

Wi-Fi and the static IP are not on the settings page: a wrong value there
would cut the page off. Use the hotspot and the serial console for those.

## Updating the firmware

Open the settings page (hold the upper button 5 s, pick Settings, scan the
code) and tap **Check for updates** at the bottom. If there is a newer
release, tap **Install**. The display downloads it from GitHub, shows the
progress and restarts, in about a minute. Your settings are kept, and the
page reloads with the new version.

- Only official releases are offered (no pre-releases), and only from this
  project's release page on GitHub Pages, over HTTPS. The download is checked
  against its size and MD5 before the display switches to it.
- A new version has to prove itself. If it crashes, or is not back on Wi-Fi
  within 5 minutes, the display goes back to the version it had before, and
  the settings page says so.
- The display needs internet access for this (only the check and the
  download). Without it, update from a computer with the
  [installer page](#install-from-your-browser-easiest), *Erase device*
  unticked.
- A firmware you built yourself is replaced by the official one. Settings
  saved on the device stay; build defaults from your `user_config.h` don't.

## Settings

Every setting below can be changed on the device, without building or
flashing anything: most of them on the settings page (previous section), all
of them in the serial console. A value saved on the device wins over the
build default (`user_config.h` if you have one, otherwise `settings.h`).
Settings are stored in the ESP32's flash (NVS) and survive reboots and
firmware updates.

**On the device (serial console).** Connect by USB, open a serial monitor at
115200 baud and type commands. Changes are saved at once and applied after
`reboot`. The Arduino IDE's Serial Monitor is the most comfortable: it has a
separate input line (set the line ending to "New Line"). With PlatformIO, use
`pio device monitor` (in the VS Code extension: the plug icon in the status
bar).

```
help                                   list the commands
get                                    show all settings and where they come from
set wifi_ssid My Network
set wifi_pass my wifi password
set prom_host 192.168.1.20
set prom_job node-exporter
set nodes 192.168.1.10:9100=router,192.168.1.21:9100=pve-01
set tz CET-1CEST,M3.5.0,M10.5.0/3
unset prom_job                         back to the build default
reset                                  remove all saved settings
reboot                                 apply
wifi-setup                             open the setup hotspot (QR code)
```

**At build time (`user_config.h`).** For people who build the firmware
themselves: copy `user_config.example.h` to `user_config.h` and edit it.
These values become the defaults. `user_config.h` is gitignored, so your Wi-Fi
password never ends up in git.

| Setting | In `user_config.h` | Default | Meaning |
|---|---|---|---|
| `wifi_ssid`, `wifi_pass` | `WIFI_SSID`, `WIFI_PASSWORD` | empty | Wi-Fi (2.4 GHz only; WPA3-only networks don't work, mixed WPA2/WPA3 does) |
| `hostname` | `DEVICE_HOSTNAME` | `homelab-display` | network name, OTA at `<hostname>.local` |
| `static_ip`, `gateway`, `subnet`, `dns` | `STATIC_IP`, ... | empty (DHCP) | fixed IP instead of DHCP |
| `ota_pass` | `OTA_PASSWORD` | empty | password for updates over Wi-Fi |
| `tz` | `TIME_ZONE` | `UTC0` | POSIX time zone string, examples in `user_config.example.h` |
| `ntp1`, `ntp2` | `NTP_SERVER_1`, `NTP_SERVER_2` | `pool.ntp.org`, `time.cloudflare.com` | time servers |
| `prom_host`, `prom_port` | `PROM_HOST`, `PROM_PORT` | empty, `9090` | Prometheus, see [`deploy/README.md`](deploy/README.md) |
| `prom_job` | `PROM_JOB` | `node` | job label of node_exporter (`node-exporter` for kube-prometheus-stack) |
| `rate_window` | `PROM_RATE_WINDOW` | `2m` | rate() window, at least 4x the scrape interval |
| `nodes` | `NODE_MAP` | empty | own names and rack order (without it, machines are named after their hostname): `instance=name,instance=name`, with the `instance` labels exactly as Prometheus' Targets page shows them |
| `net_regex`, `root_mount`, `temp_chips`, `exporter_port` | `NET_DEVICE_REGEX`, `ROOT_MOUNTPOINT`, `TEMP_CHIP_REGEX`, `NODE_EXPORTER_PORT` | see `settings.h` | which interfaces, filesystem and sensors are shown; port for direct checks |
| `warn_pct`, `crit_pct` | `WARN_PCT`, `CRIT_PCT` | `70`, `90` | amber / red for CPU, RAM, disk |
| `temp_warn`, `temp_crit`, `temp_bar_max` | `TEMP_WARN_C`, `TEMP_CRIT_C`, `TEMP_BAR_MAX_C` | `70`, `85`, `100` | the same for temperature (°C) |
| `rotation` | `DISPLAY_ROTATION` | `1` | 1 = USB-C on the right, 3 = on the left |
| `backlight` | `BACKLIGHT_LEVEL` | `180` | brightness 0-255 |
| `prompt_user`, `prompt_host` | `PROMPT_USER`, `PROMPT_HOST` | `admin`, `homelab` | the "user@host" text in the top strip |
| `night_mode`, `night_start`, `night_end` | `NIGHT_MODE`, `NIGHT_START_HOUR`, `NIGHT_END_HOUR` | on, `23`, `6` | night animation and its hours |
| `night_wake` | `NIGHT_WAKE_MS` | `15` (minutes) | how long the stats stay after a button press at night |
| `night_saver` | `NIGHT_SAVER` | `0` | 0 random, 1 runner, 2 cube grid, 3 square tunnel, 4 infinite zoom |
| `night_bl` | `NIGHT_BACKLIGHT_LEVEL` | same as `backlight` | brightness at night |

Timings, colours and other internals stay build-time only (`user_config.example.h`
lists them).

## Later updates over Wi-Fi (OTA)

For your own builds. Official releases are easier from the settings page,
see [Updating the firmware](#updating-the-firmware).

1. The display must be on the same network and subnet as your PC (mDNS).
2. In Arduino IDE 2, open **Tools > Port**. Under *Network ports* it shows
   `homelab-display at 192.168.x.y`. Select it.
3. Click **Upload** and enter the OTA password (`ota_pass`) when asked. The display shows a
   progress bar and reboots into the new firmware.

If the network port does not show up (Windows firewall or mDNS problems), use
the tool that ships with the core:

```
%LOCALAPPDATA%\Arduino15\packages\esp32\hardware\esp32\2.0.14\tools\espota.exe ^
    -i 192.168.x.y -p 3232 --auth=YOUR_OTA_PASSWORD -f HomelabDisplay.ino.bin
```

To get the `.bin` file, download `homelab-display-<version>-firmware.bin`
from the [releases](https://github.com/pymick/lilygo-tdisplay-s3-node-monitor/releases),
or build your own with **Sketch > Export Compiled Binary**.

Keep the board settings exactly as they were for the USB flash. A different
partition scheme cannot be applied over OTA.

## Making a release

1. Set `FW_VERSION` in `settings.h`, and add a section `## <version> - <date>`
   to [`CHANGELOG.md`](CHANGELOG.md). Commit and push.
2. Tag the commit and push the tag:
   ```
   git tag v1.6.0
   git push origin v1.6.0
   ```

The [Release workflow](.github/workflows/release.yml) checks that the tag
matches `FW_VERSION`, builds the firmware, creates the GitHub Release with
the notes from the changelog, and puts the firmware on the installer page.
A tag with a dash (`v1.6.0-beta.1`) becomes a pre-release and leaves the
installer page alone.

The installer page also gets `update.json` (version, size, MD5 of
`firmware.bin`): once the Pages deploy is through, displays offer the new
release under *Check for updates*. Release builds look for it on their own
repository's page, so a fork's releases update the fork's displays.

To try the installer page before releasing, build, copy `web/index.html`
into `.pio/build/t-display-s3/flasher/`, and serve that folder locally:
`python -m http.server 8000 -d .pio/build/t-display-s3/flasher`, then open
`http://localhost:8000` in Chrome or Edge.

## Server side

The display reads node_exporter metrics from Prometheus.
[`deploy/README.md`](deploy/README.md) explains what it needs and has
ready-made setups for:

- **Docker Compose** on one machine (`deploy/docker-compose/`)
- **Kubernetes** with kube-prometheus-stack, via Helm or Flux
  (`deploy/kubernetes/`)
- **A Prometheus you already run**: only the settings `prom_host`,
  `prom_port` and `prom_job` need to match

### Adding a machine

1. Install node_exporter on it.
2. Add it to Prometheus. The steps for each setup are in `deploy/README.md`.
3. Within one refresh it shows up on the display, named after its hostname. No
   reflash is needed, because nodes are discovered from Prometheus' `up` metric.
4. For another name and a fixed position, pin it on the settings page
   (hold the upper button 5 s, pick Settings), or add it to the `nodes`
   setting in rack order and `reboot`. No reflash is needed.

### Moving Prometheus

Change the Prometheus address on the settings page and save. Or over
serial: `prom_host` (and `prom_port`, if it changes), then `reboot`. Nothing
else depends on where Prometheus runs.

## What the display does

| Screen | Content |
|---|---|
| Overview (default) | Made to be read from about 1 m away. Header: "x/y up", clock. One node: large name and state, then CPU / RAM / disk / temperature as big numbers with thick bars. Two or three nodes: one card each, with the name and the four values in a row. Values turn amber or red past the thresholds. More than three nodes: pages flip every 5 s. The bottom line only appears for Wi-Fi or Prometheus trouble, or when there are pages. |
| Detail | Large CPU %, 30 min CPU sparkline, RAM / disk / temperature bars, load 1/5/15 (and thread count), uptime, rx/tx. |
| Alert | Takes over when a node goes down. Shows each down node and when it went down. Any button dismisses it. It comes back if another node goes down, or if a node that recovered goes down again. |
| Menu | Hold the upper button 5 s: Settings (QR code for the settings page) or Hotspot (Wi-Fi setup). The buttons move, the selected item opens after 6 s. See [Changing settings from your phone](#changing-settings-from-your-phone). |
| Night | From 23:00 to 06:00 local time: a looping animation with the clock and an up/down dot in the corner. The `night_saver` setting picks it: 1 = runner (pixel cat jumping over obstacles), 2 = cube grid, 3 = square tunnel, 4 = infinite zoom, 0 = a random one each time the animation starts (never the same twice in a row). Any button shows the stats; after 15 min without a press the animation returns. Alerts still take over. Settings: `night_*`. Needs a valid clock. |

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

Temperature uses 70 / 85 °C instead. The thresholds are settings (`warn_pct`, `crit_pct`, `temp_warn`, `temp_crit`).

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
| Display reboots while Prometheus is down | Machines in the `nodes` setting, and machines discovered earlier (saved in flash), are still known and get TCP checks. |
| No internet (NTP) | The clock is taken from Prometheus' timestamps. |

## Troubleshooting

| Symptom | Fix |
|---|---|
| Screen stays black | Board settings wrong (PSRAM must be OPI). TFT_eSPI setup not selected: the build would stop with an error. |
| "prometheus not set up yet" | Prometheus wasn't entered during setup: hold the upper button 5 s, pick Settings and enter it there. Or `set prom_host <ip>` over serial and `reboot`. |
| The setup page doesn't open after scanning | Open `http://192.168.4.1` in the phone's browser while connected to `HomelabDisplay-XXXX`. Some phones show a "no internet" notice first: tap it, or choose to stay connected. |
| Display can't join Wi-Fi after a move | Hold the upper button 5 s, pick Hotspot (it is selected already when there is no Wi-Fi) and pick the new network. |
| The settings page says "closed" | It only opens from the display, for 15 minutes: hold the upper button 5 s, pick Settings and scan the new code. An old bookmark or code doesn't work any more. |
| The settings page doesn't load | Phone and display must be on the same network (not a guest Wi-Fi, not mobile data). Some routers keep Wi-Fi devices apart ("client isolation" / "AP isolation"): turn it off for this network. |
| *Check for updates*: "Could not reach GitHub" | The display needs internet access for updates. A firewall or VLAN that keeps it local blocks this: update from a computer with the installer page instead. |
| Wi-Fi never connects | The ESP32-S3 has 2.4 GHz only, so make sure the 2.4 GHz band is on. WPA3-only does not work, mixed WPA2/WPA3 does. Check the serial log. |
| A setting has no effect | Over serial, settings apply after `reboot`. `get` shows "(changed, reboot to apply)" until then. The settings page restarts the display by itself. |
| "MONITORING OFFLINE" but Prometheus runs | Open `http://<prom_host>:9090/api/v1/query?query=up` in a browser. Check the firewall on the Prometheus host. Check that `prom_job` matches `job_name`. |
| "No nodes found - check prom_job" | `prom_job` differs from the job label in Prometheus: `"node"` for the Docker Compose setup, `"node-exporter"` for kube-prometheus-stack. See [`deploy/README.md`](deploy/README.md#checking-the-result). |
| A machine shows twice | The `nodes` entry differs from the `instance` label: compare with the Targets page. |
| A machine shows its IP, not its hostname | Two machines report the same hostname (e.g. several `raspberrypi`), so both keep their IP: rename one, or name them in `nodes`. Or node_exporter has no `node_uname_info` (uname collector off). |
| A machine shows a random name like `3f2a9c1b7d4e` | node_exporter runs in a container and reports the container's hostname. Run it with the host network (as the compose file does), or name it in `nodes`. |
| TEMP shows "--" | The machine exposes no sensor. This is normal for VMs and containers. Adjust `temp_chips` if a sensor exists under another chip name. |
| Network rates too low or 0 | The interface name doesn't match `net_regex` (default `en.*\|eth.*\|wl.*`). Find the name with `node_network_receive_bytes_total` in Prometheus. |
| Disk "--" | Root is not reported as `/`. In Docker, run node_exporter with `--path.rootfs=/host`, as the compose file does (kube-prometheus-stack already does this). Or change `root_mount`. |
