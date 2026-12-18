/*
# download
git clone git clone https://github.com/DIYPLC/Tests.git
# compile and run
cd ./TEST/Moduls_c
make

# find pid process
ps -ef | grep gitverse_test.out
# connect, print var, disconnect
sudo gdb -pid 51804 -batch -ex "print GV" -ex detach

*/

#include <stdint.h>
#include <stdbool.h>
#include <iso646.h>
#include <unistd.h>
#include <stdio.h>

#include "global_var.h"

static struct struct_global_var GV;

static void setup(void)
{
    global_var_init(&GV);
    printf("[OK] call setup()\n");
    return;
}

static void loop(void)
{
    printf("[OK] Timer1_second %u\n", GV.Timer_uint32);
    global_var_call(&GV);
    return;
}

int main(void)
{
    printf("[OK] call main()\n");
    setup();
    while (1)
    {
        loop();
        sleep(1);
    }
    return 0;
}