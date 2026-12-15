/*
 * rtc.c
 * Real time clock (real time services) for soft PLC.
 *
 * Ported from src/RTC.py (Python) to C for Linux / Debian.
 * The public fields of the Python object are exposed via getters;
 * the "private" (name-mangled) fields stay inside the struct.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "rtc.h"

#define RTC_TIMESTAMP_FMT   "%d-%b-%Y %H:%M:%S"

struct rtc {
    /* nanosecond scan timing */
    uint64_t time_current_nanosecond;
    uint64_t time_previous_nanosecond;
    uint64_t time_scan_nanosecond;      /* public: previous scan, ns  */
    uint64_t Ts_ns;                     /* public alias, ns            */

    /* arduino millis() accumulator */
    uint64_t time_summing_nanosecond;
    uint64_t time_current_millisecond;
    uint64_t time_previous_millisecond;
    uint64_t time_scan_millisecond;     /* public: previous scan, ms  */
    uint64_t Ts_ms;                     /* public alias, ms           */

    /* maximum scan time, ms */
    uint64_t time_scan_maximum_millisecond;

    /* scan time, seconds */
    double   time_scan_second;          /* public: previous scan, s  */
    double   Ts;                        /* public alias, s           */

    /* wall clock */
    int      year, month, day;
    int      hour, minutes, seconds;
    int      weekday, yearday;

    /* timestamps */
    char     rtc_label[32];
    char     plc_start_time[32];

    /* network heartbeat uptime, wraps at 2^32-1 */
    uint32_t uptime_millisecond_32_bit;

    /* blink flags */
    bool     blink_period_1000ms;
    bool     blink_period_500ms;
    uint32_t timer_blink_period_1000ms;
    uint32_t timer_blink_period_500ms;
};

static void set_timestamp(char out[32], unsigned long long t)
{
    time_t ts = (time_t)t;
    struct tm tmv;
    localtime_r(&ts, &tmv);
    strftime(out, 32, RTC_TIMESTAMP_FMT, &tmv);
}

static void fill_wall_clock(struct rtc *r)
{
    time_t ts = time(NULL);
    struct tm tmv;
    localtime_r(&ts, &tmv);

    r->year    = tmv.tm_year + 1900;
    r->month   = tmv.tm_mon + 1;
    r->day     = tmv.tm_mday;
    r->hour    = tmv.tm_hour;
    r->minutes = tmv.tm_min;
    r->seconds = tmv.tm_sec;
    r->weekday = tmv.tm_wday;
    r->yearday = tmv.tm_yday + 1;
}

Real_time_clock *rtc_new(void)
{
    struct rtc *r = calloc(1, sizeof(*r));
    if (r == NULL) {
        return NULL;
    }

    /* time.monotonic_ns() -- nanosecond monotonic clock in C (C11). */
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    uint64_t now_ns = (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;

    r->time_current_nanosecond  = now_ns;
    r->time_previous_nanosecond = now_ns;

    fill_wall_clock(r);
    set_timestamp(r->rtc_label, time(NULL));
    strcpy(r->plc_start_time, r->rtc_label);

    return r;
}

void rtc_del(Real_time_clock *rtc)
{
    free(rtc);
}

static void calc_scan_time_nanosecond(struct rtc *r)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    uint64_t now_ns = (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;

    r->time_current_nanosecond  = now_ns;
    r->time_scan_nanosecond     = r->time_current_nanosecond - r->time_previous_nanosecond;
    r->time_previous_nanosecond = r->time_current_nanosecond;
    r->Ts_ns                    = r->time_scan_nanosecond;
}

static void calc_arduino_millis(struct rtc *r)
{
    r->time_summing_nanosecond += r->time_scan_nanosecond;
    if (r->time_summing_nanosecond / 1000000ULL > 0) {
        r->time_current_millisecond += r->time_summing_nanosecond / 1000000ULL;
        r->time_summing_nanosecond  -= (r->time_summing_nanosecond / 1000000ULL) * 1000000ULL;
    }
}

static void calc_scan_time_millisecond(struct rtc *r)
{
    r->time_scan_millisecond = r->time_current_millisecond - r->time_previous_millisecond;
    r->time_previous_millisecond = r->time_current_millisecond;
    r->Ts_ms = r->time_scan_millisecond;
}

static void calc_scan_time_millisecond_maximum(struct rtc *r)
{
    if (r->time_scan_maximum_millisecond <= r->time_scan_millisecond) {
        r->time_scan_maximum_millisecond = r->time_scan_millisecond;
    }
}

static void calc_scan_time_second(struct rtc *r)
{
    r->time_scan_second = (double)r->time_scan_millisecond * 0.001;
    r->Ts               = r->time_scan_second;
}

static void read_rtc_field(struct rtc *r)
{
    fill_wall_clock(r);
}

static void read_time_stamp(struct rtc *r)
{
    set_timestamp(r->rtc_label, time(NULL));
}

static void calc_uptime(struct rtc *r)
{
    /* uptime = uptime + Ts_ms; if (uptime >= (2**32 - 1)) uptime = 0 */
    r->uptime_millisecond_32_bit += (uint32_t)r->Ts_ms;
    if (r->uptime_millisecond_32_bit >= UINT32_MAX) {
        r->uptime_millisecond_32_bit = 0;
    }
}

static void calc_blink_period_1000ms(struct rtc *r)
{
    if (r->timer_blink_period_1000ms <= 1000) {
        r->timer_blink_period_1000ms += (uint32_t)r->Ts_ms;
    } else {
        r->timer_blink_period_1000ms = 0;
    }
    r->blink_period_1000ms = (r->timer_blink_period_1000ms <= 500);
}

static void calc_blink_period_500ms(struct rtc *r)
{
    if (r->timer_blink_period_500ms <= 500) {
        r->timer_blink_period_500ms += (uint32_t)r->Ts_ms;
    } else {
        r->timer_blink_period_500ms = 0;
    }
    r->blink_period_500ms = (r->timer_blink_period_500ms <= 250);
}

void rtc_update(Real_time_clock *rtc)
{
    struct rtc *r = rtc;
    calc_scan_time_nanosecond(r);
    calc_arduino_millis(r);
    calc_scan_time_millisecond(r);
    calc_scan_time_millisecond_maximum(r);
    calc_scan_time_second(r);
    read_rtc_field(r);
    read_time_stamp(r);
    calc_uptime(r);
    calc_blink_period_1000ms(r);
    calc_blink_period_500ms(r);
}

/* ---- getters ---- */

uint64_t rtc_time_scan_nanosecond(const Real_time_clock *rtc)   { return rtc->time_scan_nanosecond; }
uint64_t rtc_time_scan_millisecond(const Real_time_clock *rtc)  { return rtc->time_scan_millisecond; }
double   rtc_time_scan_second(const Real_time_clock *rtc)       { return rtc->time_scan_second; }
uint64_t rtc_Ts_ns(const Real_time_clock *rtc)                  { return rtc->Ts_ns; }
uint64_t rtc_Ts_ms(const Real_time_clock *rtc)                  { return rtc->Ts_ms; }
double   rtc_Ts(const Real_time_clock *rtc)                     { return rtc->Ts; }
uint64_t rtc_time_scan_maximum_millisecond(const Real_time_clock *rtc) { return rtc->time_scan_maximum_millisecond; }
uint32_t rtc_uptime_millisecond_32_bit(const Real_time_clock *rtc)     { return rtc->uptime_millisecond_32_bit; }

int      rtc_year(const Real_time_clock *rtc)     { return rtc->year; }
int      rtc_month(const Real_time_clock *rtc)    { return rtc->month; }
int      rtc_day(const Real_time_clock *rtc)      { return rtc->day; }
int      rtc_hour(const Real_time_clock *rtc)     { return rtc->hour; }
int      rtc_minutes(const Real_time_clock *rtc)  { return rtc->minutes; }
int      rtc_seconds(const Real_time_clock *rtc)  { return rtc->seconds; }
int      rtc_weekday(const Real_time_clock *rtc)  { return rtc->weekday; }
int      rtc_yearday(const Real_time_clock *rtc)  { return rtc->yearday; }

const char *rtc_rtc_label(const Real_time_clock *rtc)      { return rtc->rtc_label; }
const char *rtc_plc_start_time(const Real_time_clock *rtc) { return rtc->plc_start_time; }

bool rtc_blink_period_1000ms(const Real_time_clock *rtc) { return rtc->blink_period_1000ms; }
bool rtc_blink_period_500ms(const Real_time_clock *rtc)  { return rtc->blink_period_500ms; }

/* ---- unit test ---- */

#ifdef SOFT_PLC_RTC_UNIT_TEST
#include <time.h>

static void sleep_100ms(void)
{
    struct timespec tsn = { .tv_sec = 0, .tv_nsec = 100 * 1000 * 1000 };
    nanosleep(&tsn, NULL);
}

int main(void)
{
    Real_time_clock *rtc = rtc_new();
    if (rtc == NULL) {
        fprintf(stderr, "[ERR] rtc_new() failed\n");
        return 1;
    }
    printf("[OK] unit test start %s\n", rtc_plc_start_time(rtc));
    int timer1_ms = 0;
    for (int i = 0; i < 99; i++) {
        timer1_ms += (int)rtc_Ts_ms(rtc);
        printf("[OK] Timer millisecond %d Time scan millisecond %llu\n",
               timer1_ms,
               (unsigned long long)rtc_time_scan_millisecond(rtc));
        rtc_update(rtc);
        sleep_100ms();
    }
    printf("[OK] unit test stop %s\n", rtc_rtc_label(rtc));
    rtc_del(rtc);
    return 0;
}
#endif /* SOFT_PLC_RTC_UNIT_TEST */