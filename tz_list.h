// Time zones offered on the setup page: readable name -> POSIX TZ string
// (the `tz` setting). Any other zone can still be set by hand, e.g. over
// serial: set tz <POSIX string>. POSIX strings for every IANA zone:
// https://github.com/nayarsystems/posix_tz_db/blob/master/zones.csv
#pragma once

struct TzEntry {
  const char* name;
  const char* posix;
};

static const TzEntry TZ_LIST[] = {
  {"UTC",                    "UTC0"},
  // Europe
  {"Europe/London",          "GMT0BST,M3.5.0/1,M10.5.0"},
  {"Europe/Dublin",          "IST-1GMT0,M10.5.0,M3.5.0/1"},
  {"Europe/Lisbon",          "WET0WEST,M3.5.0/1,M10.5.0"},
  {"Europe/Berlin",          "CET-1CEST,M3.5.0,M10.5.0/3"},
  {"Europe/Amsterdam",       "CET-1CEST,M3.5.0,M10.5.0/3"},
  {"Europe/Paris",           "CET-1CEST,M3.5.0,M10.5.0/3"},
  {"Europe/Madrid",          "CET-1CEST,M3.5.0,M10.5.0/3"},
  {"Europe/Rome",            "CET-1CEST,M3.5.0,M10.5.0/3"},
  {"Europe/Vienna",          "CET-1CEST,M3.5.0,M10.5.0/3"},
  {"Europe/Zurich",          "CET-1CEST,M3.5.0,M10.5.0/3"},
  {"Europe/Stockholm",       "CET-1CEST,M3.5.0,M10.5.0/3"},
  {"Europe/Warsaw",          "CET-1CEST,M3.5.0,M10.5.0/3"},
  {"Europe/Athens",          "EET-2EEST,M3.5.0/3,M10.5.0/4"},
  {"Europe/Helsinki",        "EET-2EEST,M3.5.0/3,M10.5.0/4"},
  {"Europe/Kyiv",            "EET-2EEST,M3.5.0/3,M10.5.0/4"},
  {"Europe/Istanbul",        "<+03>-3"},
  {"Europe/Moscow",          "MSK-3"},
  // Americas
  {"America/St_Johns",       "NST3:30NDT,M3.2.0,M11.1.0"},
  {"America/Halifax",        "AST4ADT,M3.2.0,M11.1.0"},
  {"America/New_York",       "EST5EDT,M3.2.0,M11.1.0"},
  {"America/Toronto",        "EST5EDT,M3.2.0,M11.1.0"},
  {"America/Chicago",        "CST6CDT,M3.2.0,M11.1.0"},
  {"America/Mexico_City",    "CST6"},
  {"America/Denver",         "MST7MDT,M3.2.0,M11.1.0"},
  {"America/Phoenix",        "MST7"},
  {"America/Los_Angeles",    "PST8PDT,M3.2.0,M11.1.0"},
  {"America/Vancouver",      "PST8PDT,M3.2.0,M11.1.0"},
  {"America/Anchorage",      "AKST9AKDT,M3.2.0,M11.1.0"},
  {"Pacific/Honolulu",       "HST10"},
  {"America/Bogota",         "<-05>5"},
  {"America/Santiago",       "<-04>4<-03>,M9.1.6/24,M4.1.6/24"},
  {"America/Sao_Paulo",      "<-03>3"},
  {"America/Argentina/Buenos_Aires", "<-03>3"},
  // Africa, Middle East
  {"Africa/Lagos",           "WAT-1"},
  {"Africa/Johannesburg",    "SAST-2"},
  {"Africa/Nairobi",         "EAT-3"},
  {"Asia/Jerusalem",         "IST-2IDT,M3.4.4/26,M10.5.0"},
  {"Asia/Dubai",             "<+04>-4"},
  // Asia, Oceania
  {"Asia/Karachi",           "PKT-5"},
  {"Asia/Kolkata",           "IST-5:30"},
  {"Asia/Bangkok",           "<+07>-7"},
  {"Asia/Jakarta",           "WIB-7"},
  {"Asia/Singapore",         "<+08>-8"},
  {"Asia/Shanghai",          "CST-8"},
  {"Asia/Hong_Kong",         "HKT-8"},
  {"Asia/Taipei",            "CST-8"},
  {"Asia/Manila",            "PST-8"},
  {"Asia/Seoul",             "KST-9"},
  {"Asia/Tokyo",             "JST-9"},
  {"Australia/Perth",        "AWST-8"},
  {"Australia/Adelaide",     "ACST-9:30ACDT,M10.1.0,M4.1.0/3"},
  {"Australia/Brisbane",     "AEST-10"},
  {"Australia/Sydney",       "AEST-10AEDT,M10.1.0,M4.1.0/3"},
  {"Pacific/Auckland",       "NZST-12NZDT,M9.5.0,M4.1.0/3"},
};
static const int TZ_COUNT = sizeof(TZ_LIST) / sizeof(TZ_LIST[0]);
