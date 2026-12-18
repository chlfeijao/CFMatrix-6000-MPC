/* Copyright (c) 2026 Conte Audio Lab */
#include "presets.h"

#include "mx_libc.h"

int mx_own_extras(uint32_t preset, px_set_t *s)
{
    const mx_own_extras_t *e = MX_PRESET_EXTRAS;
    uint32_t k;
    while (e->preset != preset && e->preset < MX_OWN)
        e++;
    if (e->preset >= MX_OWN)
        return 0;
    pf_defaults(&s->cfg);
    for (k = 0; k < e->n; k++)
        pf_set(&s->cfg, e->set[k][0], e->set[k][1]);
    s->on = e->on;
    return 1;
}

void mx_own_window(uint8_t *image, uint32_t bytes)
{
    uint32_t b;
    memset(image, 0, bytes);
    for (b = MX_RAM_BANKS; b < MX_OWN_BANKS; b++)
        memcpy(image + (b - MX_RAM_BANKS) * MX_BANK_WINDOW, MX_PRESET[b * MX_BANK_PATCHES], MX_BANK_PATCHES * MX_RECORD_BYTES);
}
