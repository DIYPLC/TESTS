#include <stdint.h>
#include <stdbool.h>
#include <iso646.h>
#include <stdio.h>
#include "global_var.h"

void global_var_init(struct struct_global_var *p)
{
    p->Timer_uint32 = 0;
    p->Timer_uint64 = 64;
    p->Timer_float32 = 0.0;
    p->Timer_float64 = -64.0;
    printf("[OK] call GlobalVar.__init__()\n");
    return;
}

void global_var_call(struct struct_global_var *p)
{
    p->Timer_uint32 = p->Timer_uint32 + 1;
    p->Timer_float32 = p->Timer_float32 + 1.0;
    p->Flag = not(p->Flag);
    return;
}