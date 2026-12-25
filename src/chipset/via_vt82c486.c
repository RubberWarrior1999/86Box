/*
 * 86Box
 *
 * VIA VT82C486 (GMC) system controller, FIC 386-GT.
 * Experimental register model based on the 10/22/93 Award BIOS.
 */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#define HAVE_STDARG_H
#include <86box/86box.h>
#include "cpu.h"
#include <86box/io.h>
#include <86box/device.h>
#include <86box/mem.h>
#include <86box/timer.h>
#include <86box/port_92.h>
#include <86box/pit.h>
#include <86box/chipset.h>

typedef struct vt82c486_t {
    mem_mapping_t sram_mapping;
    mem_mapping_t first_row;
    mem_mapping_t upper_row;
    uint32_t      bank_base;
    uint32_t      row_mask;
    uint8_t       columns[2];
    uint8_t       sram[0x20000];
    int           relocated_kb;
    uint8_t       index;
    uint8_t       regs[128];
} vt82c486_t;

/* During SRAM sizing the controller exposes the data RAM directly.
   The 386-GT with 128 KiB fitted wraps the upper half of the test
   aperture. Normal cached accesses use the core's wait state model. */
static uint8_t
vt82c486_sram_read(uint32_t addr, void *priv)
{
    const vt82c486_t *dev = priv;

    return dev->sram[addr & (sizeof(dev->sram) - 1)];
}

static void
vt82c486_sram_write(uint32_t addr, uint8_t val, void *priv)
{
    vt82c486_t *dev = priv;

    dev->sram[addr & (sizeof(dev->sram) - 1)] = val;
}

/* Award 3.01, F000:8119. The 256 KiB setting leaves C and F usable
   for shadow RAM. The 384 KiB setting needs the entire hole free. */
static void
vt82c486_relocate(vt82c486_t *dev)
{
    const uint8_t *r = dev->regs;
    int            kb = 0;

    if (!r[0x31] && !(r[0x32] & 0xc0)) {
        if ((r[0x33] & 0x0c) == 0x08)
            kb = 256;
        else if ((r[0x33] & 0x0c) == 0x0c && !r[0x30] && !(r[0x32] & 0x30))
            kb = 384;
    }

    if (kb != dev->relocated_kb) {
        if (dev->relocated_kb)
            mem_remap_top_extended(0);
        if (kb)
            mem_remap_top_extended(kb == 256 ? -256 : kb);
        dev->relocated_kb = kb;
    }
}

/* FIC 386-GT User's Guide, table 3-1. Bank 0 is optional soldered
   4 MiB RAM. Bank 1 is a set of four 30-pin SIMMs. The assignment to
   RX20 follows the VT82C496G column fields and is inferred for this GMC.
   Leave non-board RAM sizes from older configurations linear. */
static void
vt82c486_population(vt82c486_t *dev)
{
    switch (mem_size) {
        case 4096:
        case 5120:
        case 8192:
        case 20480:
            dev->columns[0] = 10;
            break;
        case 1024:
        case 16384:
        case 65536:
            break;
        default:
            return;
    }
    switch (mem_size) {
        case 1024:
        case 5120:
            dev->columns[1] = 9;
            break;
        case 8192:
            dev->columns[1] = 10;
            break;
        case 16384:
        case 20480:
            dev->columns[1] = 11;
            break;
        case 65536:
            dev->columns[1] = 12;
            break;
    }
}

/* Award 3.01 F000:78FB and 7984 probe the first row of each selected
   bank. A 32-bit bank drives four bytes per column. A column pin missing
   from the installed chips folds back onto the same cell. Do not install
   a linear page lookup here: the alias can be smaller than a page. */
static uint8_t
vt82c486_probe_read(uint32_t addr, void *priv)
{
    const vt82c486_t *dev = priv;

    if (!dev->row_mask)
        return 0xff;
    return ram[dev->bank_base + (addr & dev->row_mask)];
}

static void
vt82c486_probe_write(uint32_t addr, uint8_t val, void *priv)
{
    const vt82c486_t *dev = priv;

    if (dev->row_mask) {
        uint32_t phys = dev->bank_base + (addr & dev->row_mask);
        mem_write_ramb_page(phys, val, &pages[phys >> 12]);
    }
}

static void
vt82c486_banks(vt82c486_t *dev)
{
    const unsigned bank0 = (dev->regs[0x20] >> 5) & 7;
    const unsigned bank1 = (dev->regs[0x20] >> 1) & 7;
    const unsigned upper = dev->regs[0x21] & 0xf0;
    int            selected = -1;

    if (!dev->columns[0] && !dev->columns[1])
        return;

    /* Only the oversized single-bank sizing apertures are non-linear.
       The two upper selects on this board have no DRAM connected. */
    if (!bank0 && !bank1 && (upper == 0x70 || upper == 0x80))
        selected = 2;
    else if (!upper && bank0 == 4 && !bank1)
        selected = 0;
    else if (!upper && !bank0 && bank1 == 4)
        selected = 1;

    dev->row_mask  = 0;
    dev->bank_base = 0;
    if (selected == 0 || selected == 1) {
        if (selected && dev->columns[0])
            dev->bank_base = 0x400000;
        if (dev->columns[selected])
            dev->row_mask = (4u << dev->columns[selected]) - 1;
    }

    /* A fully populated 12-bit row already maps linearly. Keep
       normal RAM execution and dirty tracking for the 64 MiB profile. */
    if (selected >= 0 && (dev->row_mask != 0x3fff || dev->bank_base))
        mem_mapping_enable(&dev->first_row);
    else
        mem_mapping_disable(&dev->first_row);
    if (selected == 2 && upper == 0x70 && mem_size > 16384)
        mem_mapping_enable(&dev->upper_row);
    else
        mem_mapping_disable(&dev->upper_row);
    flushmmucache_nopc();
}

/* The 386 board supplies CLK2, twice the CPU clock (JK1).
   Award F000:8063-80E9 writes the divisor with bit 3 cleared, then
   enables it. RX11 encoding inferred from VT82C496G section 1. */
static void
vt82c486_clock(const vt82c486_t *dev)
{
    static const int dividers[8] = { 3, 2, 4, 6, 5, 10, 12, 0 };
    const int        sel = dev->regs[0x11] & 15;
    const int        div = (sel & 8) ? dividers[sel & 7] : 8;
    int              hz;

    if (cpu_busspeed < 1000000.0)
        return;
    hz         = div ? (int) (cpu_busspeed * 2.0 / div) : 7159091;
    isa_cycles = (int) (cpu_busspeed / hz + 0.5);
    if (cpu_isa_speed != hz)
        cpu_set_isa_speed(hz);
}

/* The timing fields match the pattern of the Award tables (7FAA,
   80F6) and VT82C496G sections 5 and 6. This is an estimate of isolated
   accesses, not a cycle-accurate DRAM page or write buffer model. */
void
via_vt82c486_timings(int manual_waitstates)
{
    const vt82c486_t *dev = device_get_priv(&via_vt82c486_device);
    int               read_clocks;
    int               write_clocks;

    if (!dev || cpu_cache_int_enabled)
        return;

    if (cpu_cache_ext_enabled) {
        /* A 386DX performs single transfers. Bits 5 and 4 control
           subsequent beats of a burst, not the first transfer. */
        read_clocks  = 2 + ((dev->regs[0x51] >> 7) & 1);
        write_clocks = 2 + ((dev->regs[0x51] >> 6) & 1);
    } else {
        const uint8_t t = dev->regs[0x22];
        const int     precharge = 1 + (t >> 6);
        const int     ras = 2 + ((t >> 4) & 3);
        const int     delay = 1 + (t & 1);
        const int     cas_read = 1 + ((t >> 2) & 3);
        const int     cas_write = 1 + ((t >> 1) & 1);

        if (manual_waitstates)
            return;
        /* Model the column access within RAS and include precharge.
           Writes can complete at the CPU before the row is closed. */
        read_clocks = precharge + ((ras > delay + cas_read) ? ras : delay + cas_read);
        write_clocks = precharge + delay + cas_write;
    }
    cpu_prefetch_cycles = read_clocks;
    cpu_cycles_read     = read_clocks;
    cpu_cycles_read_l   = read_clocks;
    cpu_cycles_write    = write_clocks;
    cpu_cycles_write_l  = write_clocks;
}

/* Coupled mode holds the local bus for the ISA tail of refresh.
   Approximate the ISA transaction by four bus clocks, overlapping the
   DRAM RAS pulse and precharge. Keep the regular AT refresh indication
   in both modes. There is no independent ISA arbitration in the core. */
static void
vt82c486_refresh(int new_out, int old_out, void *priv)
{
    pit_refresh_timer_at(new_out, old_out, priv);
    if (refresh_at_enable && new_out && !old_out) {
        const vt82c486_t *dev = device_get_priv(&via_vt82c486_device);

        if (dev) {
            const uint8_t t = dev->regs[0x22];
            const int     tail = ISA_CYCLES(4) - (3 + (t >> 6) + ((t >> 4) & 3));

            /* This callback may run after instruction retirement. Advance
               the bus time as well as the processor's cycle budget. */
            if (tail > 0)
                cpu_bus_stall(tail);
        }
    }
}

/* Two bits per window. The lower bit steers writes to RAM and
   the upper bit selects the RAM copy for reads. */
static void
vt82c486_shadow(vt82c486_t *dev)
{
    vt82c486_relocate(dev);
    for (int i = 0; i < 10; i++) {
        const uint32_t size = (i < 8) ? 0x4000 : 0x10000;
        const uint32_t base = (i < 8) ? 0xc0000 + i * size : 0xe0000 + (i - 8) * size;
        const int      shift = (i < 8) ? 2 * (i & 3) : (i == 8) ? 6 : 4;
        const int      mode = (dev->regs[0x30 + (i >> 2)] >> shift) & 3;
        const int      protect = (i < 2) ? 0x80 : (i == 8) ? 0x20 : (i == 9) ? 0x40 : 0;
        int            state = (mode & 2) ? MEM_READ_INTERNAL : MEM_READ_EXTANY;

        /* As on the VT82C49x, cacheable BIOS regions are write protected. */
        if (dev->regs[0x40] & protect)
            state |= MEM_WRITE_DISABLED;
        else if (mode & 1)
            state |= MEM_WRITE_INTERNAL;
        else
            state |= (mode & 2) ? MEM_WRITE_DISABLED : MEM_WRITE_EXTANY;
        if (i == 9) {
            shadowbios = !!(mode & 2);
            shadowbios_write = !!(state & MEM_WRITE_INTERNAL);
        }
        mem_set_mem_state_both(base, size, state);
    }
    flushmmucache_nopc();
}

static void
vt82c486_write(uint16_t port, uint8_t val, void *priv)
{
    vt82c486_t *dev = priv;
    if (port == 0xa8) {
        dev->index = val;
        return;
    }
    const uint8_t reg = dev->index;

    /* Repeated writes of zero select the default divider at 33/50 MHz. */
    if (reg == 0x11) {
        dev->regs[reg] = val;
        vt82c486_clock(dev);
        return;
    }
    if (reg >= sizeof(dev->regs) || dev->regs[reg] == val)
        return;
    dev->regs[reg] = val;
    switch (reg) {
        case 0x03:
            pit_devs[0].set_out_func(pit_devs[0].data, 1,
                                     (val & 1) ? pit_refresh_timer_at : vt82c486_refresh);
            break;
        case 0x20:
        case 0x21:
            vt82c486_banks(dev);
            break;
        case 0x30:
        case 0x31:
        case 0x32:
        case 0x33:
        case 0x40:
            vt82c486_shadow(dev);
            break;
        case 0x22:
        case 0x51:
            cpu_update_waitstates();
            break;
        case 0x50:
            /* F000:7A65 selects the SRAM test window with bits 7:5 = 001. */
            if ((val & 0xe0) == 0x20)
                mem_mapping_enable(&dev->sram_mapping);
            else
                mem_mapping_disable(&dev->sram_mapping);
            /* F000:7C32 enables cache after sizing, 7C9B disables it. */
            cpu_cache_ext_enabled = !!(val & 0x80);
            cpu_update_waitstates();
            break;
        default:
            break;
    }
}

static uint8_t
vt82c486_read(uint16_t port, void *priv)
{
    const vt82c486_t *dev = priv;
    if (port != 0xa9 || dev->index >= sizeof(dev->regs))
        return 0xff;
    return dev->regs[dev->index];
}

static void
vt82c486_reset(void *priv)
{
    vt82c486_t *dev = priv;
    dev->index     = 0;
    dev->bank_base = 0;
    dev->row_mask  = 0;
    pit_devs[0].set_out_func(pit_devs[0].data, 1, vt82c486_refresh);
    memset(dev->regs, 0, sizeof(dev->regs));
    mem_mapping_disable(&dev->sram_mapping);
    mem_mapping_disable(&dev->first_row);
    mem_mapping_disable(&dev->upper_row);
    vt82c486_shadow(dev);
    cpu_cache_ext_enabled = 0;
    cpu_update_waitstates();
}

static void *
vt82c486_init(const device_t *info)
{
    vt82c486_t *dev = calloc(1, sizeof(*dev));
    (void) info;
    vt82c486_population(dev);
    mem_mapping_add(&dev->first_row, 0, 0x4000,
                    vt82c486_probe_read, NULL, NULL, vt82c486_probe_write, NULL, NULL,
                    NULL, MEM_MAPPING_INTERNAL, dev);
    mem_mapping_add(&dev->upper_row, 0x1000000, 0x4000,
                    vt82c486_probe_read, NULL, NULL, vt82c486_probe_write, NULL, NULL,
                    NULL, MEM_MAPPING_INTERNAL, dev);
    mem_mapping_add(&dev->sram_mapping, 0, 0x40000,
                    vt82c486_sram_read, NULL, NULL, vt82c486_sram_write, NULL, NULL,
                    NULL, MEM_MAPPING_INTERNAL, dev);
    vt82c486_reset(dev);
    device_add(&port_92_device);
    io_sethandler(0xa8, 2, vt82c486_read, NULL, NULL, vt82c486_write, NULL, NULL, dev);
    return dev;
}

const device_t via_vt82c486_device = {
    .name          = "VIA VT82C486",
    .internal_name = "via_vt82c486",
    .init          = vt82c486_init,
    .close         = free,
    .reset         = vt82c486_reset
};
