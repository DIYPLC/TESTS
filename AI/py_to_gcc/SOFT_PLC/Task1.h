/*
 * Task1.h
 * PLC task: owns an RTC and runs the setup/loop cycle.
 *
 * Ported from Task1.py to C for Linux / Debian.
 */

#ifndef SOFT_PLC_TASK1_H
#define SOFT_PLC_TASK1_H

#include <stdbool.h>

#include "src/rtc.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Task1 Task1;

Task1 *Task1_new(void);
void   Task1_del(Task1 *t);

/* setup(): log start, tick rtc. Returns 0 on success. */
int Task1_setup(Task1 *t);

/* loop(): tick rtc, clear Reset, print uptime, sleep 0.1 s. */
int Task1_loop(Task1 *t);

/*
 * Python dunders mapped to plain functions:
 *   __enter__ / __call__  -> Task1_nop()   (no-op)
 *   __exit__  -> Task1_exit()  (no-op)
 *   __del__   -> Task1_del()
 */
void Task1_nop(const Task1 *t);
void Task1_exit(const Task1 *t);

/* user fields from the Python object */
bool     Task1_reset(const Task1 *t);
void     Task1_set_reset(Task1 *t, bool value);
bool     Task1_stop_plc(const Task1 *t);
void     Task1_set_stop_plc(Task1 *t, bool value);
int      Task1_user_timer_1_ms(const Task1 *t);
void     Task1_set_user_timer_1_ms(Task1 *t, int value);
double   Task1_user_timer_1_s(const Task1 *t);
void     Task1_set_user_timer_1_s(Task1 *t, double value);

/* access to the inner RTC */
const Real_time_clock *Task1_rtc(const Task1 *t);
Real_time_clock       *Task1_rtc_mut(Task1 *t);

#ifdef __cplusplus
}
#endif

#endif /* SOFT_PLC_TASK1_H */