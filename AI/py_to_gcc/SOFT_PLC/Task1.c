/*
 * Task1.c
 * PLC task owning an RTC and running setup/loop.
 *
 * Ported from Task1.py to C for Linux / Debian.
 */

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "Task1.h"
#include "Write_to_Error_file.h"

struct Task1 {
    Real_time_clock *rtc;
    bool     Reset;
    bool     Stop_PLC;
    int      User_timer_1_ms;
    double   User_timer_1_s;
};

Task1 *Task1_new(void)
{
    Task1 *t = calloc(1, sizeof(*t));
    if (t == NULL) {
        return NULL;
    }
    t->rtc = rtc_new();
    if (t->rtc == NULL) {
        free(t);
        return NULL;
    }
    /* Python __init__ defaults */
    t->Reset            = true;
    t->Stop_PLC         = false;
    t->User_timer_1_ms  = 0;
    t->User_timer_1_s   = 0.0;
    return t;
}

void Task1_del(Task1 *t)
{
    if (t == NULL) {
        return;
    }
    rtc_del(t->rtc);
    free(t);
}

int Task1_setup(Task1 *t)
{
    if (t == NULL || t->rtc == NULL) {
        return -1;
    }
    write_to_error_file("[OK] START Task1.py");
    rtc_update(t->rtc);
    return 0;
}

int Task1_loop(Task1 *t)
{
    if (t == NULL || t->rtc == NULL) {
        return -1;
    }
    rtc_update(t->rtc);
    t->Reset = false;
    printf("[OK] uptime millisecond %u\n",
           (unsigned)rtc_uptime_millisecond_32_bit(t->rtc));
    /* nanosleep: 0.1 s */
    struct timespec tsn = { .tv_sec = 0, .tv_nsec = 100 * 1000 * 1000 };
    nanosleep(&tsn, NULL);
    return 0;
}

void Task1_nop(const Task1 *t)  { (void)t; }
void Task1_exit(const Task1 *t) { (void)t; }

bool   Task1_reset(const Task1 *t)             { return t->Reset; }
void   Task1_set_reset(Task1 *t, bool value)   { t->Reset = value; }
bool   Task1_stop_plc(const Task1 *t)          { return t->Stop_PLC; }
void   Task1_set_stop_plc(Task1 *t, bool v)    { t->Stop_PLC = v; }
int    Task1_user_timer_1_ms(const Task1 *t)   { return t->User_timer_1_ms; }
void   Task1_set_user_timer_1_ms(Task1 *t, int v) { t->User_timer_1_ms = v; }
double Task1_user_timer_1_s(const Task1 *t)    { return t->User_timer_1_s; }
void   Task1_set_user_timer_1_s(Task1 *t, double v) { t->User_timer_1_s = v; }

const Real_time_clock *Task1_rtc(const Task1 *t)    { return t->rtc; }
Real_time_clock       *Task1_rtc_mut(Task1 *t)      { return t->rtc; }

/* ---- unit test ---- */

#ifdef SOFT_PLC_TASK1_UNIT_TEST
int main(void)
{
    printf("[OK] unit test start.\n");
    Task1 *t = Task1_new();
    if (t == NULL) {
        fprintf(stderr, "[ERR] Task1_new() failed\n");
        return 1;
    }
    Task1_setup(t);
    for (int i = 0; i < 99; i++) { /* while True: */
        Task1_loop(t);
    }
    printf("[OK] unit test stop.\n");
    Task1_del(t);
    return 0;
}
#endif /* SOFT_PLC_TASK1_UNIT_TEST */