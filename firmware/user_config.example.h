// =============================================================================
//  Homelab status display - build-time defaults (optional)
//
//  Only needed if you build the firmware yourself and want your settings
//  baked in. Copy this file to "user_config.h" (same folder) and edit it.
//  user_config.h is listed in .gitignore so your Wi-Fi password never ends
//  up in git.
//
//  Most settings can also be changed on the device without rebuilding, via
//  the serial console (type "help"). A value saved on the device wins over
//  the one in this file; "unset <key>" goes back to this file's value.
//
//  Anything you delete from user_config.h falls back to the default in
//  settings.h, so after a firmware update an older user_config.h keeps working.
// =============================================================================
#pragma once

// ---------------------------------------------------------------- Wi-Fi ------
// The ESP32-S3 only has a 2.4 GHz radio. If your router uses one name for
// both bands, just enter that name: the ESP32 cannot see the 5 GHz network
// and joins the 2.4 GHz one. Mixed WPA2/WPA3 is fine; WPA3-only is not.
#define WIFI_SSID          "your-ssid"
#define WIFI_PASSWORD      "your-password"

// Name on the network (DHCP hostname, mDNS name for OTA: <name>.local)
#define DEVICE_HOSTNAME    "homelab-display"

// Optional static IP. Leave commented out to use DHCP (recommended: create a
// DHCP reservation on the router instead).
// #define STATIC_IP       "192.168.1.50"
// #define STATIC_GATEWAY  "192.168.1.1"
// #define STATIC_SUBNET   "255.255.255.0"
// #define STATIC_DNS      "192.168.1.1"

// Retry the Wi-Fi connection every N ms while disconnected, and reboot the
// ESP32 if Wi-Fi has been gone for this long (0 = never reboot).
#define WIFI_RETRY_INTERVAL_MS   15000
#define WIFI_REBOOT_AFTER_MS     (30UL * 60UL * 1000UL)

// ------------------------------------------------------------------ OTA ------
// Uploads over the network from your own builds (pio run -e ota -t upload,
// see docs/BUILDING.md). Off unless turned on here, and never without a
// password of at least 16 characters: without one, anyone on your network
// could replace the firmware. Flash once over USB after turning it on.
// #define ENABLE_ARDUINO_OTA 1
#define OTA_PASSWORD       ""

// ----------------------------------------------------------------- Time ------
// POSIX TZ string for the clock in the header. Examples:
//   "UTC0"                               UTC
//   "CET-1CEST,M3.5.0,M10.5.0/3"         Central Europe (Berlin, Vienna, ...)
//   "GMT0BST,M3.5.0/1,M10.5.0"           UK
//   "EST5EDT,M3.2.0,M11.1.0"             US Eastern
// If NTP is unreachable (no internet), the clock is taken from Prometheus.
#define TIME_ZONE          "UTC0"
#define NTP_SERVER_1       "pool.ntp.org"
#define NTP_SERVER_2       "time.cloudflare.com"   // or your router's IP

// ----------------------------------------------------------- Prometheus ------
// The ONLY thing to change when Prometheus moves to another machine.
#define PROM_HOST          "192.168.1.20"          // IP or DNS name
#define PROM_PORT          9090

// The `job` label of your node_exporter scrape job (see deploy/README.md):
//   "node"            deploy/docker-compose (job_name in prometheus.yml)
//   "node-exporter"   kube-prometheus-stack on Kubernetes
#define PROM_JOB           "node"

// rate() window for CPU and network. Must be at least 4x the scrape
// interval: "1m" for 15 s scrapes, "2m" for 30 s scrapes.
#define PROM_RATE_WINDOW   "2m"

// Network interfaces counted for rx/tx (regex on the `device` label). Only
// physical NICs by default, so bridges/veth/docker traffic is not counted twice.
#define NET_DEVICE_REGEX   "en.*|eth.*|wl.*"

// Filesystem shown as "disk" (mountpoint label as node_exporter reports it).
#define ROOT_MOUNTPOINT    "/"

// hwmon chips treated as "the CPU temperature" (Intel, AMD, Raspberry Pi).
// If none of them exist, the hottest thermal zone or hwmon sensor is used.
#define TEMP_CHIP_REGEX    "coretemp|k10temp|zenpower|cpu_thermal|cpu-thermal|soc_thermal"

// ------------------------------------------------------- Nodes / rack order --
// Nodes are discovered automatically from Prometheus' `up` metric, so a new
// machine appears on its own once Prometheus scrapes it. Use this map to:
//   * give a machine another name (without one, it is named after its
//     hostname, from node_exporter), and
//   * fix the display order (= order of this list, rack top to bottom).
// Machines not listed here are shown after the listed ones, sorted by name.
//
// The left column is Prometheus' `instance` label, exactly as it appears on
// http://<prometheus>:9090/targets (usually "ip:9100"). You may leave out
// the ":9100" port. Listed machines are also shown while Prometheus is down
// (via a direct TCP check on port 9100).
static const NodeAlias NODE_MAP[] = {
  // instance label          friendly name (max ~12 chars fit nicely)
  { "192.168.1.10:9100",     "router"   },
  { "192.168.1.20:9100",     "monitor"  },
  { "192.168.1.21:9100",     "pve-01"   },
  { "192.168.1.22:9100",     "nas"      },
};

// --------------------------------------------------------------- Timing ------
#define REFRESH_INTERVAL_MS        10000   // current values (5000..10000)
#define SPARKLINE_INTERVAL_MS      60000   // CPU history refresh
#define SPARKLINE_MINUTES          30      // history length on the detail screen
#define SPARKLINE_STEP_S           60      // one point per minute
#define PROBE_INTERVAL_MS          15000   // TCP checks while Prometheus is down
#define HTTP_CONNECT_TIMEOUT_MS    1500
#define HTTP_TIMEOUT_MS            3000
#define PROBE_TIMEOUT_MS           800
#define PROM_FAILS_BEFORE_OFFLINE  2       // failed polls before "monitoring offline"
#define DOWN_CONFIRMATIONS         2       // failed checks before a node counts as down
#define FORGET_NODE_AFTER_MS       (15UL * 60UL * 1000UL) // drop unlisted nodes removed from Prometheus

// ----------------------------------------------------------- Thresholds ------
#define WARN_PCT           70     // amber from here
#define CRIT_PCT           90     // red from here
#define TEMP_WARN_C        70
#define TEMP_CRIT_C        85
#define TEMP_BAR_MAX_C     100    // temperature that fills the bar

// --------------------------------------------------------- Display / UI ------
// Rotation 1 = landscape with the USB-C port on the RIGHT.
// Rotation 3 = LilyGO's factory orientation, USB-C port on the LEFT.
#define DISPLAY_ROTATION   1

// Buttons as mounted with USB-C on the right (rotation 1): GPIO14 is the
// upper button, GPIO0 (BOOT) the lower one. Upper = previous node, lower =
// next node, long press on either = back to the overview. With rotation 3
// the two are swapped automatically, so leave these as they are.
#define BUTTON_UPPER_PIN   14
#define BUTTON_LOWER_PIN   0
#define LONG_PRESS_MS      700

#define IDLE_RETURN_MS     30000  // back to overview after no input
#define OVERVIEW_PAGE_MS   5000   // page flip when there are more nodes than rows
#define BACKLIGHT_LEVEL    180    // 0..255
#define BOOT_SCREEN_MS     4000   // minimum time the boot / orientation screen stays

// Night screen: a looping animation instead of the stats, in
// local time (TIME_ZONE). Any button shows the stats again; after
// NIGHT_WAKE_MS without a press the animation returns. A node going down
// still shows the alert. Needs the clock (NTP or Prometheus).
#define NIGHT_MODE            1
#define NIGHT_START_HOUR      23     // 0..23, animation from this hour
#define NIGHT_END_HOUR        6      // until this hour
#define NIGHT_WAKE_MS         (15UL * 60UL * 1000UL)
#define NIGHT_BACKLIGHT_LEVEL 180    // 0..255 while the animation runs

// Which animation runs at night. 0 = a random one each time it starts
// (night begins, or it comes back after a button press or an alert).
//   2 = cube grid        3 = square tunnel        4 = infinite zoom
#define NIGHT_SAVER           0

// --------------------------------------------------------------- Colours ------
// "Glass terminal" palette. RGB565(r, g, b) with 0..255 per channel.
#define COLOR_BG           RGB565(0x00, 0x00, 0x00)   // terminal black
#define COLOR_TEXT         RGB565(0xE6, 0xE6, 0xE6)   // primary text
#define COLOR_MUTED        RGB565(0x6B, 0x6B, 0x6B)   // labels, timestamps, meta
#define COLOR_DIM          RGB565(0x3A, 0x3A, 0x3A)   // stale values, empty bar cells
#define COLOR_TRACK        RGB565(0x44, 0x44, 0x44)   // dashed dividers
#define ACCENT_COLOR       0xC0FF00                   // accent + healthy, 0xRRGGBB (also on the settings page)
#define COLOR_WARN         RGB565(0xFF, 0xB0, 0x00)
#define COLOR_CRIT         RGB565(0xFF, 0x28, 0x00)
#define GLOW_COLOR_1       0x000000                   // blob behind the glass, 0xRRGGBB, 0 = none
                                                      // (e.g. 0x0F3D2A green, 0x231A45 violet)
#define GLOW_COLOR_2       0x000000
#define GLASS_EFFECTS      1                          // 0 = flat panels
#define PROMPT_USER        "admin"                    // top pill: "admin@homelab ~ status"
#define PROMPT_HOST        "homelab"
