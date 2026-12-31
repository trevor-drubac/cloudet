#pragma once
#include "cpu.h"
/* entry point for a guest address no recompiled function covers (NULL: not code).
   The result must be called before the next lookup. */
void (*interp_lookup(u32 addr))(void);
u32 interp_run(u32 eip, u32 stop_ret, long max_insns);
