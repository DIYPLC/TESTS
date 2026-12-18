#pragma once

struct struct_global_var
{
    uint32_t Timer_uint32;
    uint64_t Timer_uint64;
    float Timer_float32;
    double Timer_float64;
    bool Flag;
};

void global_var_init(struct struct_global_var *gv);

void global_var_call(struct struct_global_var *gv);
