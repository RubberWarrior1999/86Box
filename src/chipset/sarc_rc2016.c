/*
 * 86Box    A hypervisor and IBM PC system emulator that specializes in
 *          running old operating systems and software designed for IBM
 *          PC systems and compatibles from 1981 through fairly recent
 *          system designs based on the PCI bus.
 *
 *          This file is part of the 86Box distribution.
 *
 *          SARC RC2016A system controller.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include <86box/86box.h>
#include "cpu.h"
#include <86box/device.h>
#include <86box/io.h>
#include <86box/mem.h>
#include <86box/plat_unused.h>

enum {
    SARC_EMS_PAGE_SIZE = 0x4000,
    SARC_EMS_MASK      = SARC_EMS_PAGE_SIZE - 1,
    SARC_EMS_FIRST     = 0xc0000,
    SARC_EMS_WINDOWS   = 12,
    SARC_EMS_FRAMES    = 4,
    SARC_FLASH_BASE   = 0xfe0000,
    SARC_FLASH_MASK   = 0x1ffff,
    SARC_DRAM_BANKS   = 2,
    SARC_DRAM_RANGES  = 2
};

typedef struct sarc_ems_frame_t {
    mem_mapping_t mapping;
    uint32_t      physical;
    int           installed;
    int           bios;
} sarc_ems_frame_t;

typedef struct sarc_dram_window_t {
    mem_mapping_t mapping;
    uint32_t      physical;
} sarc_dram_window_t;

typedef struct sarc_rc2016_t {
    uint8_t          index;
    uint8_t          regs[0x11];
    sarc_ems_frame_t ems[SARC_EMS_FRAMES];
    sarc_dram_window_t dram[SARC_DRAM_BANKS][SARC_DRAM_RANGES];
    unsigned           banks;
    uint32_t           bank_bytes;
} sarc_rc2016_t;

static uint32_t
sarc_dram_addr(uint32_t addr, const sarc_dram_window_t *window)
{
    return window->physical + addr - window->mapping.base;
}

static uint8_t
sarc_dram_read(uint32_t addr, void *priv)
{
    return mem_read_ram(sarc_dram_addr(addr, priv), NULL);
}

static uint16_t
sarc_dram_readw(uint32_t addr, void *priv)
{
    return mem_read_ramw(sarc_dram_addr(addr, priv), NULL);
}

static uint32_t
sarc_dram_readl(uint32_t addr, void *priv)
{
    return mem_read_raml(sarc_dram_addr(addr, priv), NULL);
}

static void
sarc_dram_write(uint32_t addr, uint8_t value, void *priv)
{
    mem_write_ram(sarc_dram_addr(addr, priv), value, NULL);
}

static void
sarc_dram_writew(uint32_t addr, uint16_t value, void *priv)
{
    mem_write_ramw(sarc_dram_addr(addr, priv), value, NULL);
}

static void
sarc_dram_writel(uint32_t addr, uint32_t value, void *priv)
{
    mem_write_raml(sarc_dram_addr(addr, priv), value, NULL);
}

static void
sarc_rc2016_dram(sarc_rc2016_t *dev, int programmed)
{
    static const uint32_t requested_bytes[4] = { 0x80000, 0x100000, 0x200000, 0x800000 };
    static const uint32_t first[SARC_DRAM_RANGES] = { 0, 0x100000 };
    const uint32_t        installed = dev->banks * dev->bank_bytes;
    const uint32_t        last[SARC_DRAM_RANGES] = { MIN(installed, 0xa0000), MIN(installed, SARC_FLASH_BASE) };
    const unsigned        banks = MIN(dev->banks, (dev->regs[1] & 0x40) ? 2u : 1u);
    const uint32_t        span = MIN(dev->bank_bytes, requested_bytes[(dev->regs[1] >> 4) & 3]);
    const int             internal = MEM_READ_INTERNAL | MEM_WRITE_INTERNAL;
    const int             state = programmed ? (MEM_READ_EXTERNAL | MEM_WRITE_EXTERNAL) : internal;

    /* A model of populated banks, excluding the ISA hole and reset ROM.
       This does not reproduce row/column wrap for oversize programming. */
    for (unsigned part = 0; part < SARC_DRAM_RANGES; part++) {
        if (last[part] <= first[part])
            continue;

        mem_set_mem_state_both(first[part], last[part] - first[part], state);
        for (unsigned bank = 0; bank < dev->banks; bank++) {
            sarc_dram_window_t *window = &dev->dram[bank][part];
            const uint32_t      start = MAX(bank * span, first[part]);
            const uint32_t      end = MIN((bank + 1) * span, last[part]);

            mem_mapping_disable(&window->mapping);
            if (!programmed || bank >= banks || start >= end)
                continue;

            window->physical = bank * (dev->bank_bytes - span) + start;
            mem_mapping_set_exec(&window->mapping, ram + window->physical);
            mem_mapping_set_addr(&window->mapping, start, end - start);
            mem_set_mem_state_both(start, end - start, internal);
        }
    }
    flushmmucache();
}

static void
sarc_rc2016_shadow(const sarc_rc2016_t *dev)
{
    const uint8_t *regs = dev->regs;
    const int      sys_shadow = regs[1] & 1;

    for (unsigned group = 0; group < 3; group++) {
        const uint8_t mode = regs[3 + group];
        for (unsigned i = 0; i < 4; i++) {
            const unsigned shift = 3 - i;
            const unsigned addr = 0xc0000u + group * 0x10000u + i * 0x4000u;
            /* Award sets the high nibble before copying from ROM to RAM. */
            const int read = (mode & (1u << shift)) ? MEM_READ_INTERNAL : MEM_READ_EXTANY;
            const int write = (mode & (0x10u << shift)) ? MEM_WRITE_INTERNAL : MEM_WRITE_EXTANY;
            mem_set_mem_state_both(addr, 0x4000, read | write);
        }
    }

    const int read = (sys_shadow && (regs[2] & 0x10)) ? MEM_READ_INTERNAL : MEM_READ_EXTANY;
    const int write = (sys_shadow && (regs[2] & 0x20)) ? MEM_WRITE_INTERNAL : MEM_WRITE_EXTANY;
    mem_set_mem_state_both(0xf0000, 0x10000, read | write);
}

static uint8_t
sarc_ems_read(uint32_t addr, void *priv)
{
    const sarc_ems_frame_t *frame = priv;
    const uint32_t          physical = frame->physical + (addr & SARC_EMS_MASK);

    if (frame->bios) {
        const uint32_t       alias = SARC_FLASH_BASE | (physical & SARC_FLASH_MASK);
        const mem_mapping_t *rom = mem_read_mapping_at(alias);

        /* Access the live flash through its unshadowed 386SX reset alias. */
        if (rom && (rom->flags & MEM_MAPPING_ROMCS) && rom->read_b)
            return rom->read_b(alias, rom->priv);
        return 0xff;
    }

    if (!frame->installed)
        return 0xff;

    return mem_read_ram(physical, NULL);
}

static void
sarc_ems_write(uint32_t addr, uint8_t value, void *priv)
{
    const sarc_ems_frame_t *frame = priv;

    if (!frame->bios && frame->installed)
        mem_write_ram(frame->physical + (addr & SARC_EMS_MASK), value, NULL);
}

static void
sarc_rc2016_remap(sarc_rc2016_t *dev)
{
    uint8_t claimed[SARC_EMS_WINDOWS] = { 0 };

    for (unsigned i = 0; i < SARC_EMS_FRAMES; i++) {
        const unsigned config = dev->regs[8 + i * 2];
        const unsigned window = config & 0x0f;

        mem_mapping_disable(&dev->ems[i].mapping);
        if (window < SARC_EMS_WINDOWS && (config >> 6) != 0)
            claimed[window]++;
    }

    sarc_rc2016_shadow(dev);
    for (unsigned i = 0; i < SARC_EMS_FRAMES; i++) {
        sarc_ems_frame_t *frame = &dev->ems[i];
        const unsigned    config = dev->regs[8 + i * 2];
        const unsigned    window = config & 0x0f;
        const unsigned    mode = config >> 6;
        const uint32_t    addr = SARC_EMS_FIRST + window * SARC_EMS_PAGE_SIZE;

        /* Window encodings C–F and simultaneous claims are undocumented. */
        if (window >= SARC_EMS_WINDOWS || claimed[window] != 1)
            continue;

        if (mode == 2) {
            mem_set_mem_state_both(addr, SARC_EMS_PAGE_SIZE, MEM_READ_EXTERNAL | MEM_WRITE_EXTERNAL);
        } else if (mode != 0) {
            frame->physical = ((uint32_t) dev->regs[9 + i * 2] << 16) | ((config & 0x30) << 10);
            frame->bios = mode == 1;
            frame->installed = !frame->bios && (frame->physical + SARC_EMS_PAGE_SIZE <= (uint32_t) mem_size * 1024);
            mem_set_mem_state_both(addr, SARC_EMS_PAGE_SIZE, MEM_READ_INTERNAL | MEM_WRITE_INTERNAL);
            mem_mapping_set_addr(&frame->mapping, addr, SARC_EMS_PAGE_SIZE);
        }
    }
    flushmmucache();
}

static uint8_t
sarc_rc2016_read(uint16_t port, void *priv)
{
    const sarc_rc2016_t *dev = priv;
    if (port == 0x22)
        return dev->index;
    if (dev->index < 0x80 || dev->index > 0x90)
        return 0xff;
    if (dev->index == 0x80)
        return 0x01 | (hasfpu ? 0x08 : 0);
    if (dev->index == 0x90)
        return dev->regs[0x10] | 0x40;
    return dev->regs[dev->index - 0x80];
}

static void
sarc_rc2016_update_timing(const sarc_rc2016_t *dev)
{
    const int wait_90 = !(dev->regs[0x10] & 0x10);
    /* An experimental READY penalty for the software-selected slow mode.
       CLK2 remains on the board's fixed oscillator. */
    const int slow_mode = !(dev->regs[7] & 0x20);

    cpu_set_board_dram_waitstates(wait_90 + slow_mode);
}

static void
sarc_rc2016_write(uint16_t port, uint8_t value, void *priv)
{
    sarc_rc2016_t *dev = priv;
    if (port == 0x22) {
        dev->index = value;
        return;
    }
    if (dev->index < 0x81 || dev->index > 0x90)
        return;

    dev->regs[dev->index - 0x80] = value;
    if (dev->index == 0x81 && dev->banks)
        sarc_rc2016_dram(dev, 1);
    if (dev->index <= 0x85 || (dev->index >= 0x88 && dev->index <= 0x8f))
        sarc_rc2016_remap(dev);
    else if (dev->index == 0x87) {
        dev->regs[7] &= 0xfe;
        /* The keyboard controller has its own GATE_A20 input to the SARC. */
        mem_a20_chipset = value & 2;
        mem_a20_recalc();
        sarc_rc2016_update_timing(dev);
        if (value & 1)
            softresetx86();
    } else if (dev->index == 0x90)
        sarc_rc2016_update_timing(dev);
}

static void
sarc_rc2016_reset(void *priv)
{
    sarc_rc2016_t *dev = priv;
    dev->index = 0;
    memset(dev->regs, 0, sizeof(dev->regs));
    /* Keep startup at the CPU profile's base timing until BIOS programs it. */
    cpu_set_board_dram_waitstates(0);
    if (dev->banks)
        sarc_rc2016_dram(dev, 0);
    sarc_rc2016_remap(dev);
    mem_a20_chipset = 0;
    mem_a20_recalc();
}

static void *
sarc_rc2016_init(UNUSED(const device_t *info))
{
    sarc_rc2016_t *dev = calloc(1, sizeof(sarc_rc2016_t));

    /* The RAM selector gives capacity, not SIMM population. Pick one of
       the documented populations when two yield the same capacity. */
    switch (mem_size) {
        case 1024:
        case 4096:
        case 16384:
            dev->banks = 2;
            break;
        case 512:
        case 2048:
        case 8192:
            dev->banks = 1;
            break;
        default:
            break;
    }
    if (dev->banks)
        dev->bank_bytes = (uint32_t) mem_size * 1024 / dev->banks;

    for (unsigned bank = 0; bank < dev->banks; bank++) {
        for (unsigned part = 0; part < SARC_DRAM_RANGES; part++) {
            sarc_dram_window_t *window = &dev->dram[bank][part];

            mem_mapping_add(&window->mapping, 0, 0, sarc_dram_read, sarc_dram_readw, sarc_dram_readl,
                            sarc_dram_write, sarc_dram_writew, sarc_dram_writel,
                            NULL, MEM_MAPPING_INTERNAL, window);
        }
    }
    for (unsigned i = 0; i < SARC_EMS_FRAMES; i++) {
        sarc_ems_frame_t *frame = &dev->ems[i];

        mem_mapping_add(&frame->mapping, 0, 0, sarc_ems_read, NULL, NULL,
                        sarc_ems_write, NULL, NULL, NULL, MEM_MAPPING_INTERNAL, frame);
    }
    sarc_rc2016_reset(dev);
    io_sethandler(0x0022, 0x0002, sarc_rc2016_read, NULL, NULL,
                  sarc_rc2016_write, NULL, NULL, dev);
    return dev;
}

static void
sarc_rc2016_close(void *priv)
{
    sarc_rc2016_t *dev = priv;

    io_removehandler(0x0022, 0x0002, sarc_rc2016_read, NULL, NULL,
                     sarc_rc2016_write, NULL, NULL, priv);
    for (unsigned i = 0; i < SARC_EMS_FRAMES; i++)
        mem_mapping_disable(&dev->ems[i].mapping);
    for (unsigned bank = 0; bank < dev->banks; bank++)
        for (unsigned part = 0; part < SARC_DRAM_RANGES; part++)
            mem_mapping_disable(&dev->dram[bank][part].mapping);
    cpu_set_board_dram_waitstates(0);
    free(dev);
}

const device_t sarc_rc2016a_device = {
    .name          = "SARC RC2016A",
    .internal_name = "sarc_rc2016a",
    .flags         = 0,
    .local         = 0,
    .init          = sarc_rc2016_init,
    .close         = sarc_rc2016_close,
    .reset         = sarc_rc2016_reset,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = NULL
};
