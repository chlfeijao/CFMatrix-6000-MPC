/* Copyright (c) 2026 Conte Audio Lab */
/* The board's RAM as both operating systems use it: 1.11's addresses (docs/rea.md in the research repository). */
#pragma once
#include <stdint.h>

#define OS_AT(a) ((a) - 0x6000u)         /* an address of the first RAM bank as an index into mx_machine_t.ram */
#define OS_VOICE(v) ((uint32_t)(v) * 0x300u)

/* a voice's block */
enum {
    VB_FAST = 0x0B,                      /* bit 7: the next control voltages go past the smoothing */
    VB_BEND = 0x0C, VB_PEDAL1 = 0x0E, VB_PRESSURE = 0x10, VB_REL_VEL = 0x12,
    VB_NOTE = 0x14, VB_GATE = 0x15, VB_NEW = 0x16, VB_VEL = 0x17, VB_SERVICE = 0x18,
    VB_GATE_NOW = 0x1B, VB_NEW_NOW = 0x1C, VB_VEL_NOW = 0x1D, VB_GATE_SRC = 0x1F,
    VB_KEY = 0x21, VB_KEY_SRC = 0x22, VB_KEY_FLAG = 0x23, VB_GLIDE_SRC = 0x24, VB_GLIDE = 0x26, VB_GLIDE_STEP = 0x28,
    VB_GLIDE_INC = 0x2A, VB_HIGH1 = 0x31, VB_HIGH2 = 0x32, VB_KEY2 = 0x33,
    VB_HEIGHT = 0x39,                    /* the calibrated ramp heights: DCO 1 low, DCO 2 low, DCO 1 high, DCO 2 high */
    VB_COUNT1 = 0xA0, VB_COUNT2 = 0xA2, VB_VOLUME = 0xA5, VB_VCA2 = 0xA7,
    VB_LFO1 = 0x20F, VB_LFO2 = 0x21C, VB_ENV1 = 0x22D, VB_ENV2 = 0x24A, VB_ENV3 = 0x267,
    VB_RAMP1 = 0x285, VB_RAMP2 = 0x28D, VB_TRACK = 0x296, VB_CAL_RES = 0x2A8, VB_CAL_VCF = 0x2AA
};

/* outside the blocks */
#define OS_LEVER2 OS_AT(0x722B)
#define OS_PEDAL2 OS_AT(0x722D)
#define OS_LEVER3 OS_AT(0x722F)
#define OS_PEDAL2_GATE OS_AT(0x7231)     /* its gate and trigger as MIDI leaves them, then this run's */
#define OS_EXT_GATE OS_AT(0x7233)
#define OS_EXT_TRIG OS_AT(0x7234)
#define OS_VCTL OS_AT(0x7235)            /* the shadow of the $1D00 latch */
#define OS_EDIT OS_AT(0x7237)            /* the edit buffer: 8 bytes of name, 126 parameters */
#define OS_MASTER OS_AT(0x7485)          /* 172 bytes */
#define OS_VIBRATO OS_AT(0x7486)
#define OS_TUNE OS_AT(0x748D)
#define OS_CHANNEL OS_AT(0x7490)
#define OS_OMNI OS_AT(0x7491)
#define OS_CC_ON OS_AT(0x7492)
#define OS_PC_ON OS_AT(0x7493)
#define OS_CC_PEDAL1 OS_AT(0x7496)
#define OS_CC_PEDAL2 OS_AT(0x7497)
#define OS_CC_LEVER2 OS_AT(0x7498)
#define OS_CC_LEVER3 OS_AT(0x7499)
#define OS_SENSING OS_AT(0x74A4)
#define OS_ECHO OS_AT(0x74A5)
#define OS_TRANSPOSE OS_AT(0x74A7)
#define OS_MONO OS_AT(0x74A8)
#define OS_BEND_RANGE OS_AT(0x7529)
#define OS_BANK_LOCK OS_AT(0x752A)
#define OS_UNISON OS_AT(0x752E)
#define OS_VOLUME_INV OS_AT(0x752F)
#define OS_PROTECT OS_AT(0x7530)
#define OS_VIB_AREA OS_AT(0x7562)
