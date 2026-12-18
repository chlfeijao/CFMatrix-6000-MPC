/* Copyright (c) 2026 Conte Audio Lab */
/* The board as one unit: the 6809 core (m6809.c), the 82C54 timers (pit8254.c) and the board around them
 * (mx_machine.c), so the core reads and writes the bus by direct calls the compiler can inline, and the hot part of
 * all three runs from RAM on the FM-1 (mx_ram.h). The build compiles this file, not the three. */
#include "mx_machine.h"
#include "mx_ram.h"

static inline uint8_t m_read(void *ctx, uint16_t a);
static inline void m_write(void *ctx, uint16_t a, uint8_t v);
#define M6809_READ m_read
#define M6809_WRITE m_write

#include "m6809.c"
#include "pit8254.c"
#include "mx_machine.c"
