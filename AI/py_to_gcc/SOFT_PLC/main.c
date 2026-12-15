/*
 * main.c
 * Soft PLC supervisor: infinite restart loop with setup / loop phases.
 *
 * Ported from __main__.py to C for Linux / Debian.
 *
 * The Python original catches every exception and restarts after a
 * 10 s reset delay. C has no exceptions, so module failures are
 * reported through return codes; each phase restarts the same way.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#include "Task1.h"
#include "Write_to_Error_file.h"

#define RESET_DELAY_SECONDS 10

static void python_reset(void)
{
    /* Python: importlib.reload(socket); gc.collect(); time.sleep(10) */
    sleep(RESET_DELAY_SECONDS);
}

static void run_main(void)
{
    Task1 *DbTask1 = NULL;

    /* --- setup section --- */
    while (1) {
        DbTask1 = Task1_new();
        if (DbTask1 == NULL) {
            printf("[ERR] error in setup section, restart delay.\n");
            write_to_error_file("[ERR] __main__.py setup() Task1_new failed");
            python_reset();
            continue;
        }
        if (Task1_setup(DbTask1) != 0) {
            printf("[ERR] error in setup section, restart delay.\n");
            write_to_error_file("[ERR] __main__.py setup() Task1_setup failed");
            Task1_del(DbTask1);
            DbTask1 = NULL;
            python_reset();
            continue;
        }
        write_to_error_file("[OK] START __main__.py");
        break;
    }

    /* --- loop section --- */
    while (1) {
        if (Task1_loop(DbTask1) != 0) {
            printf("[ERR] delay\n");
            write_to_error_file("[ERR] __main__.py loop() Task1_loop failed");
            Task1_del(DbTask1);
            DbTask1 = NULL;
            python_reset();
            break;
        }
    }
}

int main(void)
{
    /* Note: Python prints the STOP line with time.strftime(...);
       here we keep a plain message. The original STOP print is
       unreachable in Python because __main__ loops forever. */
    while (1) {
        run_main();
        python_reset();
    }
    /* never reached */
    return 0;
}

/* @COPYLEFT ALL WRONGS RESERVED :)
 * Author: VA
 * Contacts: DIY.PLC.314@gmail.com
 * Date start LIB_PLC: 2014
 * License: GNU GPL-2.0-or-later
 * https://www.gnu.org/licenses/old-licenses/gpl-2.0.html
 */