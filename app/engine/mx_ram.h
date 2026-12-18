/* Copyright (c) 2026 Conte Audio Lab */
/* The board's hot code in the FM-1's RAM (fm1-base's .app_ram: plat.h PLAT_RAM_CODE), out of the way of the flash
 * cache's misses: the 6809 core, the bus and the timers run some 600,000 instructions a second. MX_HOT puts a
 * function there. Such code calls only code that is there too, never through a pointer (fm1-base checks it); code in
 * the flash calls it through a pointer (mx_machine.c mx_run). Elsewhere (the host, the browser) nothing changes. */
#pragma once

#if defined(__ELF__) && !defined(__EMSCRIPTEN__)
#define MX_HOT __attribute__((section(".app_ram")))
#else
#define MX_HOT
#endif
