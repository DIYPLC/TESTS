/*
 * rtc.h
 * Real time clock (real time services) for soft PLC.
 *
 * Ported from src/RTC.py (Python) to C for Linux / Debian.
 *
 * @COPYLEFT ALL WRONGS RESERVED :)
 * Author: VA
 * Contacts: DIY.PLC.314@gmail.com
 * Date start LIB_PLC: 2014
 * License: GNU GPL-2.0-or-later
 * https://www.gnu.org/licenses/old-licenses/gpl-2.0.html
 */

#ifndef SOFT_PLC_RTC_H
#define SOFT_PLC_RTC_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Real time clock object (struct with dynamically allocated fields). */
typedef struct rtc Real_time_clock;

/* Create + init RTC. Returns NULL on failure. */
Real_time_clock *rtc_new(void);

/* Free the RTC (like Python `del`). */
void rtc_del(Real_time_clock *rtc);

/*
 * Main scan tick: calc scan times, read wall clock, calc uptime
 * and blink periods. Call once per PLC scan (like rtc() in Python).
 */
void rtc_update(Real_time_clock *rtc);

/* ---- public / read-only fields ---- */

/* Previous scan time, ns / ms / s. */
uint64_t rtc_time_scan_nanosecond(const Real_time_clock *rtc);
uint64_t rtc_time_scan_millisecond(const Real_time_clock *rtc);
double   rtc_time_scan_second(const Real_time_clock *rtc);

/* Aliases Ts_ns / Ts_ms / Ts. */
uint64_t rtc_Ts_ns(const Real_time_clock *rtc);
uint64_t rtc_Ts_ms(const Real_time_clock *rtc);
double   rtc_Ts(const Real_time_clock *rtc);

uint64_t rtc_time_scan_maximum_millisecond(const Real_time_clock *rtc);

/* Arduino-style millis() counter (uptime without wrap in uint32). */
uint32_t rtc_uptime_millisecond_32_bit(const Real_time_clock *rtc);

/* Wall clock fields. */
int rtc_year(const Real_time_clock *rtc);      /* 20xx            */
int rtc_month(const Real_time_clock *rtc);     /* 1...12          */
int rtc_day(const Real_time_clock *rtc);       /* 1...31          */
int rtc_hour(const Real_time_clock *rtc);      /* 0...23          */
int rtc_minutes(const Real_time_clock *rtc);   /* 0...59          */
int rtc_seconds(const Real_time_clock *rtc);   /* 0...60          */
int rtc_weekday(const Real_time_clock *rtc);   /* 0...6 пн...вс   */
int rtc_yearday(const Real_time_clock *rtc);   /* 1...366         */

/* String time stamps. */
const char *rtc_rtc_label(const Real_time_clock *rtc);      /* "dd-Mon-yyyy HH:MM:SS" */
const char *rtc_plc_start_time(const Real_time_clock *rtc); /* captured at ctor        */

/* Blink flags. */
bool rtc_blink_period_1000ms(const Real_time_clock *rtc);
bool rtc_blink_period_500ms(const Real_time_clock *rtc);

#ifdef __cplusplus
}
#endif

#endif /* SOFT_PLC_RTC_H */