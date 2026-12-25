/*
 * 86Box    A hypervisor and IBM PC system emulator that specializes in
 *          running old operating systems and software designed for IBM
 *          PC systems and compatibles from 1981 through fairly recent
 *          system designs based on the PCI bus.
 *
 *          This file is part of the 86Box distribution.
 *
 *          UMC UM82C481/UM82C482 system and memory controller.
 */

#include <stdint.h>
#include <stdlib.h>
#include <86box/86box.h>
#include <86box/device.h>
#include <86box/io.h>
#include <86box/mem.h>
#include <86box/plat_unused.h>
#include <86box/port_92.h>
#include <86box/chipset.h>
#include "cpu.h"

typedef struct umc_480_t {
    uint8_t index;
    uint8_t registers[0x30];
} umc_480_t;

enum {
    UMC_480_FIRST_REGISTER = 0x80,
    UMC_480_LAST_REGISTER  = 0xaf,
    UMC_480_CACHE_CONTROL  = 0x92,
    UMC_480_SHADOW_EF      = 0x9b,
    UMC_480_SHADOW_CD      = 0x9d,
    UMC_480_SHADOW_CD_WP   = 0x9e,
};

static int
umc_480_shadow_flags(int enabled, int write_protected)
{
    if (!enabled)
        return MEM_READ_EXTANY | MEM_WRITE_EXTANY;

    return MEM_READ_INTERNAL | (write_protected ? MEM_WRITE_DISABLED : MEM_WRITE_INTERNAL);
}

/* UMC's product brief specifies eight 16 KiB areas and two 64 KiB
   areas. The FX-3000 firmware's shadow copy routines select the
   individual C/D areas in 9Dh/9Eh and the E/F areas in 9Bh. */
static void
umc_480_update_shadow(const umc_480_t *dev)
{
    const uint8_t cd    = dev->registers[UMC_480_SHADOW_CD - UMC_480_FIRST_REGISTER];
    const uint8_t cd_wp = dev->registers[UMC_480_SHADOW_CD_WP - UMC_480_FIRST_REGISTER];
    const uint8_t ef    = dev->registers[UMC_480_SHADOW_EF - UMC_480_FIRST_REGISTER];

    for (unsigned area = 0; area < 8; area++) {
        const unsigned bit = 1u << area;
        mem_set_mem_state_both(0xc0000 + (area << 14), 0x4000,
                               umc_480_shadow_flags(cd & bit, cd_wp & bit));
    }
    mem_set_mem_state_both(0xe0000, 0x10000, umc_480_shadow_flags(ef & 0x10, ef & 0x08));
    mem_set_mem_state_both(0xf0000, 0x10000, umc_480_shadow_flags(ef & 0x02, ef & 0x01));
    flushmmucache_nopc();
}

static uint8_t
umc_480_read(uint16_t port, void *priv)
{
    const umc_480_t *dev = priv;

    if (port == 0x24 && dev->index >= UMC_480_FIRST_REGISTER && dev->index <= UMC_480_LAST_REGISTER)
        return dev->registers[dev->index - UMC_480_FIRST_REGISTER];

    return 0xff;
}

static void
umc_480_write(uint16_t port, uint8_t value, void *priv)
{
    umc_480_t *dev = priv;

    if (port == 0x22) {
        dev->index = value;
        return;
    }
    if (dev->index < UMC_480_FIRST_REGISTER || dev->index > UMC_480_LAST_REGISTER)
        return;

    dev->registers[dev->index - UMC_480_FIRST_REGISTER] = value;
    switch (dev->index) {
        case UMC_480_CACHE_CONTROL:
            cpu_cache_ext_enabled = !!(value & 1);
            cpu_update_waitstates();
            break;
        case UMC_480_SHADOW_EF:
        case UMC_480_SHADOW_CD:
        case UMC_480_SHADOW_CD_WP:
            umc_480_update_shadow(dev);
            break;
        default:
            break;
    }
}

static void *
umc_480_init(UNUSED(const device_t *info))
{
    umc_480_t *dev = calloc(1, sizeof(umc_480_t));

    device_add(&port_92_device);
    io_sethandler(0x22, 1, NULL, NULL, NULL, umc_480_write, NULL, NULL, dev);
    io_sethandler(0x24, 1, umc_480_read, NULL, NULL, umc_480_write, NULL, NULL, dev);
    umc_480_update_shadow(dev);

    return dev;
}

const device_t umc_480_device = {
    .name          = "UMC UM82C480",
    .internal_name = "umc_480",
    .flags         = 0,
    .local         = 0,
    .init          = umc_480_init,
    .close         = free,
    .reset         = NULL,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = NULL
};
