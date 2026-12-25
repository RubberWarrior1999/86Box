/*
 * 86Box    A hypervisor and IBM PC system emulator.
 *
 *          Experimental Headland HT12/A memory controller.
 *          See the HT12 286 User's Manual, section 7, and HT12UMB measurements.
 */

#include <stdint.h>
#include <stdlib.h>
#include <wchar.h>
#include <86box/86box.h>
#include <86box/device.h>
#include <86box/io.h>
#include <86box/mem.h>
#include <86box/port_92.h>
#include <86box/plat_unused.h>
#include <86box/chipset.h>

enum {
    HT12_INDEX = 0x1ed,
    HT12_DATA  = 0x1ef,
    HT12_PAGE  = 0x4000,
    HT12_FRAME = 0xc0000,
    HT12_TOP   = 0x400000
};

typedef struct ht12_window_t {
    mem_mapping_t mapping;
    uint32_t      phys;
} ht12_window_t;

typedef struct ht12_t {
    uint8_t       index;
    uint8_t       regs[0x24];
    ht12_window_t ems[4];
    ht12_window_t reset_alias;
} ht12_t;

static uint8_t
ht12_read_ram(uint32_t addr, void *priv)
{
    const ht12_window_t *window = priv;
    return mem_read_ram(window->phys + (addr & (HT12_PAGE - 1)), NULL);
}

static void
ht12_write_ram(uint32_t addr, uint8_t val, void *priv)
{
    const ht12_window_t *window = priv;
    mem_write_ram(window->phys + (addr & (HT12_PAGE - 1)), val, NULL);
}

static void
ht12_update_shadow_and_ems(ht12_t *dev)
{
    uint32_t frame = HT12_FRAME + (((dev->regs[0x19] >> 4) & 7) * HT12_PAGE);
    for (unsigned slot = 0; slot < 4; slot++)
        mem_mapping_disable(&dev->ems[slot].mapping);

    for (unsigned page = 0; page < 16; page++) {
        uint32_t addr  = HT12_FRAME + page * HT12_PAGE;
        int      state = MEM_READ_EXTANY | MEM_WRITE_EXTANY;
        if (dev->regs[0x12 + page / 8] & (1 << (page % 8))) {
            state = (dev->regs[0x14] & 2) ? (MEM_READ_INTERNAL | MEM_WRITE_DISABLED)
                                          : (MEM_READ_EXTANY | MEM_WRITE_INTERNAL);
        }
        if (page == 15)
            mem_set_mem_state_both(0xffc000, HT12_PAGE, state);
        mem_set_mem_state_both(addr, HT12_PAGE, state);
    }

    for (unsigned slot = 0; slot < 4; slot++) {
        if (!(dev->regs[0x19] & 0x80) || !(dev->regs[0x19] & (1 << slot)))
            continue;
        ht12_window_t *window = &dev->ems[slot];
        uint32_t       addr   = frame + slot * HT12_PAGE;
        window->phys          = dev->regs[0x20 + slot] * HT12_PAGE;
        mem_mapping_set_exec(&window->mapping, ram + window->phys);
        mem_mapping_set_addr(&window->mapping, addr, HT12_PAGE);
        mem_set_mem_state_both(addr, HT12_PAGE, MEM_READ_INTERNAL | MEM_WRITE_INTERNAL);
    }
    flushmmucache();
}

static void
ht12_update_extended(const ht12_t *dev)
{
    uint32_t limit = (dev->regs[0x18] + 1u) << 16;
    if (limit > HT12_TOP)
        limit = HT12_TOP;
    if (limit < 0x100000)
        limit = 0x100000;
    mem_set_mem_state_both(0x100000, HT12_TOP - 0x100000, MEM_READ_EXTANY | MEM_WRITE_EXTANY);
    if (limit > 0x100000)
        mem_set_mem_state_both(0x100000, limit - 0x100000, MEM_READ_INTERNAL | MEM_WRITE_INTERNAL);
    flushmmucache();
}

static uint8_t
ht12_read(uint16_t port, void *priv)
{
    const ht12_t *dev = priv;
    if (port == HT12_INDEX)
        return dev->index;
    return dev->index < sizeof(dev->regs) ? dev->regs[dev->index] : 0;
}

static void
ht12_write(uint16_t port, uint8_t val, void *priv)
{
    ht12_t *dev = priv;
    if (port == HT12_INDEX) {
        dev->index = val;
        return;
    }
    switch (dev->index) {
        case 0x10: /* Bank and timing configuration, latched for BIOS readback. */
            dev->regs[dev->index] = val;
            break;
        case 0x18:
            dev->regs[dev->index] = val;
            ht12_update_extended(dev);
            break;
        case 0x12:
        case 0x13:
        case 0x14:
        case 0x19:
        case 0x20:
        case 0x21:
        case 0x22:
        case 0x23:
            dev->regs[dev->index] = val;
            ht12_update_shadow_and_ems(dev);
            break;
        default:
            break;
    }
}

static void *
ht12_init(UNUSED(const device_t *info))
{
    ht12_t *dev = calloc(1, sizeof(ht12_t));

    /* AMI INT 15h/AH=87h enables A20 through System Control Port A. */
    device_add(&port_92_device);
    dev->regs[0x10] = 0x06; /* Two 2 MiB banks in this experimental board profile. */
    dev->regs[0x14] = 0x18;
    dev->regs[0x15] = 0x03;
    dev->regs[0x17] = 0x10;
    dev->regs[0x18] = 0x3f;

    /* CPU-only resets preserve the controller state and its reset vector alias. */
    dev->reset_alias.phys = 0xfc000;
    mem_mapping_add(&dev->reset_alias.mapping, 0xffc000, HT12_PAGE,
                    ht12_read_ram, NULL, NULL, ht12_write_ram, NULL, NULL,
                    ram + dev->reset_alias.phys, MEM_MAPPING_INTERNAL, &dev->reset_alias);
    for (unsigned slot = 0; slot < 4; slot++) {
        ht12_window_t *window = &dev->ems[slot];
        mem_mapping_add(&window->mapping, HT12_FRAME + slot * HT12_PAGE, HT12_PAGE,
                        ht12_read_ram, NULL, NULL, ht12_write_ram, NULL, NULL,
                        NULL, MEM_MAPPING_INTERNAL, window);
        mem_mapping_disable(&window->mapping);
    }
    io_sethandler(HT12_INDEX, 1, ht12_read, NULL, NULL, ht12_write, NULL, NULL, dev);
    io_sethandler(HT12_DATA, 1, ht12_read, NULL, NULL, ht12_write, NULL, NULL, dev);
    return dev;
}

const device_t headland_ht12a_device = {
    .name          = "Headland HT12/A (experimental)",
    .internal_name = "headland_ht12a",
    .flags         = 0,
    .local         = 0,
    .init          = ht12_init,
    .close         = free,
    .reset         = NULL,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = NULL
};
