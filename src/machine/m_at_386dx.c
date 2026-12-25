/*
 * 86Box    A hypervisor and IBM PC system emulator that specializes in
 *          running old operating systems and software designed for IBM
 *          PC systems and compatibles from 1981 through fairly recent
 *          system designs based on the PCI bus.
 *
 *          This file is part of the 86Box distribution.
 *
 *          Implementation of 386DX machines.
 *
 * Authors: Miran Grca, <mgrca8@gmail.com>
 *
 *          Copyright 2016-2025 Miran Grca.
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
#include <86box/timer.h>
#include <86box/io.h>
#include <86box/device.h>
#include <86box/chipset.h>
#include <86box/keyboard.h>
#include <86box/mem.h>
#include <86box/nvr.h>
#include <86box/pci.h>
#include <86box/dma.h>
#include <86box/fdd.h>
#include <86box/fdc.h>
#include <86box/fdc_ext.h>
#include <86box/gameport.h>
#include <86box/pic.h>
#include <86box/pit.h>
#include <86box/rom.h>
#include <86box/sio.h>
#include <86box/hdc.h>
#include <86box/port_6x.h>
#include <86box/port_92.h>
#include <86box/video.h>
#include <86box/vid_cga.h>
#include <86box/vid_cga_comp.h>
#include <86box/flash.h>
#include <86box/scsi_ncr53c8xx.h>
#include <86box/hwm.h>
#include <86box/machine.h>
#include <86box/weitek.h>
#include <86box/plat_unused.h>
#include <86box/sound.h>

/* ISA */
/* Bit 3 clear means a Weitek coprocessor is installed, bit 2 clear an 80387. */
uint8_t
machine_compaq_p1_handler(void)
{
    return machine_generic_p1_handler() | (weitek_fitted() ? 0x00 : 0x08) | (hasfpu ? 0x00 : 0x04);
}

static const device_config_t deskpro386_config[] = {
    // clang-format off
    {
        .name           = "bios",
        .description    = "BIOS Version",
        .type           = CONFIG_BIOS,
        .default_string = "deskpro386",
        .default_int    = 0,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = { { 0 } },
        .bios           = {
            {
                .name          = "Compaq BIOS - Revision 09/04/86",
                .internal_name = "deskpro386_09_1986",
                .bios_type     = BIOS_NORMAL,
                .files_no      = 1,
                .local         = 0,
                .size          = 65536,
                .files         = { "roms/machines/deskpro386/1986-09-04-HI.json.bin", "" }
            },
            {
                .name          = "Compaq BIOS - Revision 05/10/88",
                .internal_name = "deskpro386",
                .bios_type     = BIOS_NORMAL,
                .files_no      = 1,
                .local         = 0,
                .size          = 65536,
                .files         = { "roms/machines/deskpro386/1988-05-10.json.bin", "" }
            },
            { .files_no = 0 }
        },
    },
    { .name = "", .description = "", .type = CONFIG_END }
    // clang-format on
};

const device_t deskpro386_device = {
    .name          = "Compaq Deskpro 386",
    .internal_name = "deskpro386",
    .flags         = 0,
    .local         = 0,
    .init          = NULL,
    .close         = NULL,
    .reset         = NULL,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = deskpro386_config
};

int
machine_at_deskpro386_init(const machine_t *model)
{
    int         ret = 0;
    const char *fn;

    /* No ROMs available */
    if (!device_available(model->device))
        return ret;

    device_context(model->device);
    fn  = device_get_bios_file(machine_get_device(machine), device_get_config_bios("bios"), 0);
    ret = bios_load_linearr(fn, 0x000f8000, 65536, 0);

    if (fdc_current[0] == FDC_INTERNAL)
        device_add(&fdc_at_device);

    video_reset(gfxcard[0]);

    device_add(&compaq_386_device);

    machine_at_common_init(model);

    device_add_params(machine_get_kbc_device(machine), (void *) model->kbc_params);

    return ret;
}

int
machine_at_portableiii386_init(const machine_t *model)
{
    int ret;

    ret = bios_load_interleavedr("roms/machines/portableiii/copq_porti_386_typ1_even_210mb_6abc.bin",
                                 "roms/machines/portableiii/copq_porti_386_typ1_odd_210mb_aa94.bin",
                                 0x000f0000, 131072, 0);

    if (bios_only || !ret)
        return ret;

    if (fdc_current[0] == FDC_INTERNAL)
        device_add(&fdc_at_compaq_device);

    video_reset(gfxcard[0]);

    if (hdc_current[0] == HDC_INTERNAL)
        device_add(&ide_isa_device);

    if (gfxcard[0] == VID_INTERNAL)
        device_add(&compaq_plasma_device);

    device_add(&compaq_386_device);

    machine_at_common_init(model);

    device_add_params(machine_get_kbc_device(machine), (void *) model->kbc_params);

    return ret;
}

int
machine_at_micronics386_init(const machine_t *model)
{
    int ret;

    ret = bios_load_interleaved("roms/machines/micronics386/386-Micronics-09-00021-EVEN.BIN",
                                "roms/machines/micronics386/386-Micronics-09-00021-ODD.BIN",
                                0x000f0000, 65536, 0);

    if (bios_only || !ret)
        return ret;

    machine_at_init(model);

    device_add(&port_92_device);

    if (fdc_current[0] == FDC_INTERNAL)
        device_add(&fdc_at_device);

    return ret;
}

int
machine_at_micronics386px_init(const machine_t *model)
{
    int ret;

    ret = bios_load_interleaved("roms/machines/micronics386/386-Micronics-09-00021-LO.BIN",
                                "roms/machines/micronics386/386-Micronics-09-00021-HI.BIN",
                                0x000f0000, 65536, 0);

    if (bios_only || !ret)
        return ret;

    machine_at_init(model);

    device_add(&port_92_device);

    if (fdc_current[0] == FDC_INTERNAL)
        device_add(&fdc_at_device);

    return ret;
}

/* ACC 2168 */
int
machine_at_acc386_init(const machine_t *model)
{
    int ret;

    ret = bios_load_linear("roms/machines/acc386/acc386.BIN",
                           0x000f0000, 65536, 0);

    if (bios_only || !ret)
        return ret;

    machine_at_common_init(model);

    device_add(&acc2168_device);

    device_add_params(machine_get_kbc_device(machine), (void *) model->kbc_params);

    if (fdc_current[0] == FDC_INTERNAL)
        device_add(&fdc_at_device);

    return ret;
}

/* C&T 386/AT */
int
machine_at_ecs386_init(const machine_t *model)
{
    int ret;

    ret = bios_load_interleaved("roms/machines/ecs386/AMI BIOS for ECS-386_32 motherboard - L chip.bin",
                                "roms/machines/ecs386/AMI BIOS for ECS-386_32 motherboard - H chip.bin",
                                0x000f0000, 65536, 0);

    if (bios_only || !ret)
        return ret;

    machine_at_common_init(model);

    device_add(&cs8230_device);

    if (fdc_current[0] == FDC_INTERNAL)
        device_add(&fdc_at_device);

    device_add_params(machine_get_kbc_device(machine), (void *) model->kbc_params);

    return ret;
}

int
machine_at_spc6000a_init(const machine_t *model)
{
    int ret;

    ret = bios_load_interleaved("roms/machines/spc6000a/3c80.u27",
                                "roms/machines/spc6000a/9f80.u26",
                                0x000f8000, 32768, 0);

    if (bios_only || !ret)
        return ret;

    machine_at_common_init(model);

    device_add(&cs8230_device);

    if (fdc_current[0] == FDC_INTERNAL)
        device_add(&fdc_at_device);

    device_add_params(machine_get_kbc_device(machine), (void *) model->kbc_params);

    return ret;
}

int
machine_at_tandy4000_init(const machine_t *model)
{
    int ret;

    ret = bios_load_linear("roms/machines/tandy4000/BIOS Tandy 4000 v1.03.01.bin",
                           0x000f8000, 32768, 0);

    if (bios_only || !ret)
        return ret;

    machine_at_common_init(model);

    device_add(&cs8230_device);

    device_add_params(machine_get_kbc_device(machine), (void *) model->kbc_params);

    if (fdc_current[0] == FDC_INTERNAL)
        device_add(&fdc_at_device);

    return ret;
}

/* ALi M1429 */
int
machine_at_ecs386v_init(const machine_t *model)
{
    int ret;

    ret = bios_load_linear("roms/machines/ecs386v/PANDA_386V.BIN",
                           0x000f0000, 65536, 0);

    if (bios_only || !ret)
        return ret;

    machine_at_common_init(model);

    device_add(&ali1429_device);

    device_add_params(machine_get_kbc_device(machine), (void *) model->kbc_params);

    if (fdc_current[0] == FDC_INTERNAL)
        device_add(&fdc_at_device);

    return ret;
}

/* OPTi 391 */
static const device_config_t dataexpert386wb_config[] = {
    // clang-format off
    {
        .name           = "bios",
        .description    = "BIOS Version",
        .type           = CONFIG_BIOS,
        .default_string = "dataexpert386wb",
        .default_int    = 0,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = { { 0 } },
        .bios = {
            {
                .name          = "AMIBIOS 050591",
                .internal_name = "dataexpert386wb_050591",
                .bios_type     = BIOS_NORMAL,
                .files_no      = 1,
                .local         = 0,
                .size          = 65536,
                .files         = { "roms/machines/dataexpert386wb/386-OPTI-386WB-10.BIN", "" }
            },
            {
                .name          = "MR BIOS V1.26",
                .internal_name = "dataexpert386wb",
                .bios_type     = BIOS_NORMAL,
                .files_no      = 1,
                .local         = 0,
                .size          = 65536,
                .files         = { "roms/machines/dataexpert386wb/st0386-wb-ver2-0-618f078c738cb397184464.bin", "" }
            },
            { .files_no = 0 }
        }
    },
    { .name = "", .description = "", .type = CONFIG_END }
    // clang-format on
};

const device_t dataexpert386wb_device = {
    .name          = "DataExpert 386C",
    .internal_name = "dataexpert386wb",
    .flags         = 0,
    .local         = 0,
    .init          = NULL,
    .close         = NULL,
    .reset         = NULL,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = dataexpert386wb_config
};

int
machine_at_dataexpert386wb_init(const machine_t *model)
{
    int         ret = 0;
    const char *fn;

    /* No ROMs available */
    if (!device_available(model->device))
        return ret;

    device_context(model->device);
    fn  = device_get_bios_file(machine_get_device(machine), device_get_config_bios("bios"), 0);
    ret = bios_load_linear(fn, 0x000f0000, 65536, 0);

    machine_at_common_init(model);

    device_add(&opti391_device);

    device_add_params(machine_get_kbc_device(machine), (void *) model->kbc_params);

    if (fdc_current[0] == FDC_INTERNAL)
        device_add(&fdc_at_device);

    return ret;
}

/* OPTi 495SLC */
int
machine_at_opti495_init(const machine_t *model)
{
    int ret;

    ret = bios_load_linear("roms/machines/award495/opt495s.awa",
                           0x000f0000, 65536, 0);

    if (bios_only || !ret)
        return ret;

    machine_at_common_init(model);

    device_add(&opti495slc_device);

    device_add_params(machine_get_kbc_device(machine), (void *) model->kbc_params);

    if (fdc_current[0] == FDC_INTERNAL)
        device_add(&fdc_at_device);

    return ret;
}

/* SiS 310 */
int
machine_at_asus3863364k_init(const machine_t *model)
{
    int ret;

    ret = bios_load_linear("roms/machines/asus3863364k/am27c512dip28-64b53c26be3d8160533563.bin",
                           0x000f0000, 65536, 0);

    if (bios_only || !ret)
        return ret;

    machine_at_common_init(model);

    device_add(&rabbit_device);

    device_add_params(machine_get_kbc_device(machine), (void *) model->kbc_params);

    if (fdc_current[0] == FDC_INTERNAL)
        device_add(&fdc_at_device);

    return ret;
}

int
machine_at_asus386_init(const machine_t *model)
{
    int ret;

    ret = bios_load_linear("roms/machines/asus386/ASUS_ISA-386C_BIOS.bin",
                           0x000f0000, 65536, 0);

    if (bios_only || !ret)
        return ret;

    machine_at_common_init(model);

    device_add(&rabbit_device);

    device_add_params(machine_get_kbc_device(machine), (void *) model->kbc_params);

    if (fdc_current[0] == FDC_INTERNAL)
        device_add(&fdc_at_device);

    return ret;
}

int
machine_at_asus386siq_init(const machine_t *model)
{
    int ret;

    ret = bios_load_linear("roms/machines/asus386siq/bios-657e297a703d5076313977.bin",
                           0x000f0000, 65536, 0);

    if (bios_only || !ret)
        return ret;

    machine_at_common_init(model);

    device_add(&sis_85c460_device);

    device_add_params(machine_get_kbc_device(machine), (void *) model->kbc_params);

    if (fdc_current[0] == FDC_INTERNAL)
        device_add(&fdc_at_device);

    return ret;
}

/* PC Chips M326 v5.2. Based on the board's AMI and Award firmware.
   The high ports are independent of the Cyrix CPU's 22h/23h pair. */
typedef struct m326_chipset_t {
    mem_mapping_t top[6];
    uint32_t      source[6];
    uint8_t       index;
    uint8_t       regs[256];
} m326_chipset_t;

/* AMI F000:1E73..1EAA counts 384 KiB minus a complete 64 KiB
   bank for each shadowed segment. Pack only unreserved banks above
   installed memory, including at 16 MiB on a 32-bit bus. */
static uint8_t
m326_top_read(uint32_t addr, void *priv)
{
    return mem_read_ram(*(const uint32_t *) priv + (addr & 0xffff), NULL);
}

static void
m326_top_write(uint32_t addr, uint8_t val, void *priv)
{
    mem_write_ram(*(const uint32_t *) priv + (addr & 0xffff), val, NULL);
}

static void
m326_remap(m326_chipset_t *dev)
{
    const uint32_t start = mem_size << 10;
    const uint8_t reserved[] = {
        0, 0, dev->regs[0xcd], dev->regs[0xce],
        dev->regs[0xcc] & 0x30, dev->regs[0xcc] & 0xc0
    };
    int count = 0;

    for (int i = 0; i < 6; i++) {
        if (!(dev->regs[0xcb] & 0x80) || reserved[i])
            continue;
        dev->source[count] = 0xa0000 + i * 0x10000;
        mem_mapping_set_exec(&dev->top[count], ram + dev->source[count]);
        mem_mapping_enable(&dev->top[count]);
        count++;
    }
    for (int i = count; i < 6; i++)
        mem_mapping_disable(&dev->top[i]);
    if (count)
        mem_set_mem_state_both(start, count * 0x10000, MEM_READ_INTERNAL | MEM_WRITE_INTERNAL);
    if (count < 6)
        mem_set_mem_state_both(start + count * 0x10000, (6 - count) * 0x10000,
                               MEM_READ_EXTANY | MEM_WRITE_EXTANY);
    flushmmucache();
}

/* The PIT callback receives the PIT's private data. These counters
   belong to channel 1 and are reset whenever this board is configured.
   AMI stores the Refresh Divider in CMOS 50h and loads D0h at
   F000:20A8. Model it at the AT refresh indication, not DRAM decay. */
static unsigned int m326_refresh_period;
static unsigned int m326_refresh_ticks;

static void
m326_refresh(int new_out, int old_out, void *priv)
{
    if (new_out && !old_out && (++m326_refresh_ticks >= m326_refresh_period)) {
        m326_refresh_ticks = 0;
        pit_refresh_timer_at(new_out, old_out, priv);
    }
}

/* AMI 10/01/93 F000:2F19 and 2F80 stage the ROM in conventional
   memory, select mode 3, copy it back, then select 2. Award selects
   1 after copying. Treat both final modes as protected shadows. */
static void
m326_shadow(uint8_t reg, uint8_t val, uint8_t changed)
{
    const uint32_t base = (reg == 0xcc) ? 0xf0000 : (reg == 0xcd) ? 0xc0000 : 0xd0000;
    const uint32_t size = (reg == 0xcc) ? 0x10000 : 0x4000;
    const int      count = (reg == 0xcc) ? 2 : 4;

    for (int i = 0; i < count; i++) {
        const int      shift = 6 - 2 * i;
        const int      mode  = (val >> shift) & 3;
        const uint32_t addr  = (reg == 0xcc) ? base - i * size : base + i * size;

        if (!(changed & (3 << shift)))
            continue;
        if (addr == 0xf0000) {
            shadowbios       = !!mode;
            shadowbios_write = (mode == 3);
        }
        if (!mode)
            mem_set_mem_state_both(addr, size, MEM_READ_EXTANY | MEM_WRITE_EXTANY);
        else
            mem_set_mem_state_both(addr, size, MEM_READ_INTERNAL |
                                   ((mode == 3) ? MEM_WRITE_INTERNAL : MEM_WRITE_DISABLED));
    }
    flushmmucache_nopc();
}

/* AT Clock Select, AMI F000:9100..9160. Setup skips code 5. */
static void
m326_at_clock(uint8_t val)
{
    const unsigned int code = val & 7;

    if (code <= 4)
        cpu_set_isa_speed((int) (cpu_busspeed / (6 - code)));
    else if (code == 6)
        cpu_set_isa_speed(7159091);
    else if (code == 7)
        cpu_set_isa_speed((int) (cpu_busspeed / 8));
    else
        cpu_set_isa_speed(0);
}

/* AMI F000:90AB maps DRAM codes 1, 2 and 3 to 2, 1 and 0 WS.
   Respect the user's memory timing override. 86Box uses a global
   cache timing path, without modelling individual SRAM lines. */
static void
m326_timing(const m326_chipset_t *dev)
{
    const int code  = dev->regs[0xc1] & 3;
    const int saved = cpu_waitstates;

    cpu_cache_ext_enabled = dev->regs[0xc2] & 1;
    if (!saved && code)
        cpu_waitstates = 4 - code;
    cpu_update_waitstates();
    cpu_waitstates = saved;
}

static uint8_t
m326_read(UNUSED(uint16_t port), void *priv)
{
    const m326_chipset_t *dev = priv;

    return dev->regs[dev->index];
}

static void
m326_write(uint16_t port, uint8_t val, void *priv)
{
    m326_chipset_t *dev = priv;

    if (port == 0x8022) {
        dev->index = val;
        return;
    }

    const uint8_t reg     = dev->index;
    const uint8_t changed = dev->regs[reg] ^ val;
    dev->regs[reg] = val;
    if (!changed)
        return;

    switch (reg) {
        case 0xc1:
        case 0xc2:
            if (changed & ((reg == 0xc1) ? 3 : 1))
                m326_timing(dev);
            break;
        case 0xcb:
            /* F000:2E3D copies CMOS 4B.7. */
            if (changed & 0x80)
                m326_remap(dev);
            break;
        case 0xcc:
        case 0xcd:
        case 0xce:
            m326_shadow(reg, val, changed);
            if (dev->regs[0xcb] & 0x80)
                m326_remap(dev);
            break;
        case 0xd0:
            if (changed & 0x3f) {
                m326_refresh_period = (val & 0x3f) ? (val & 0x3f) : 64;
                m326_refresh_ticks  = 0;
            }
            break;
        case 0xd1:
            if (changed & 7)
                m326_at_clock(val);
            break;
        default:
            /* Retain unverified fields for firmware readback. */
            break;
    }
}

static void
m326_reset(void *priv)
{
    m326_chipset_t *dev = priv;

    dev->index = 0;
    memset(dev->regs, 0, sizeof(dev->regs));
    m326_remap(dev);
    m326_refresh_period = 1;
    m326_refresh_ticks  = 0;
    dev->regs[0xd0]     = 1;
    for (int reg = 0xcc; reg <= 0xce; reg++)
        m326_shadow(reg, 0, 0xff);
    m326_timing(dev);
    cpu_set_isa_speed(0);
}

static void *
m326_chipset_init(UNUSED(const device_t *info))
{
    m326_chipset_t *dev = calloc(1, sizeof(*dev));

    for (int i = 0; i < 6; i++)
        mem_mapping_add(&dev->top[i], (mem_size << 10) + i * 0x10000, 0x10000,
                        m326_top_read, NULL, NULL, m326_top_write, NULL, NULL,
                        NULL, MEM_MAPPING_INTERNAL, &dev->source[i]);
    m326_reset(dev);
    pit_devs[0].set_out_func(pit_devs[0].data, 1, m326_refresh);
    io_sethandler(0x8022, 1, NULL, NULL, NULL, m326_write, NULL, NULL, dev);
    io_sethandler(0x8024, 1, m326_read, NULL, NULL, m326_write, NULL, NULL, dev);

    return dev;
}

static const device_t m326_chipset_device = {
    .name          = "PC Chips M326 chipset",
    .internal_name = "m326_chipset",
    .init          = m326_chipset_init,
    .reset         = m326_reset,
    .close         = free
};

static const device_config_t m326_config[] = {
    // clang-format off
    {
        .name           = "bios",
        .description    = "BIOS Version",
        .type           = CONFIG_BIOS,
        .default_string = "m326_ami",
        .default_int    = 0,
        .file_filter    = NULL,
        .spinner        = { 0 },
        .selection      = { { 0 } },
        .bios = {
            {
                .name          = "AMI 10/01/93",
                .internal_name = "m326_ami",
                .bios_type     = BIOS_NORMAL,
                .files_no      = 1,
                .local         = 0,
                .size          = 65536,
                .files         = { "roms/machines/m326/3sam005.bin", "" }
            },
            {
                .name          = "Award 4.50",
                .internal_name = "m326",
                .bios_type     = BIOS_NORMAL,
                .files_no      = 1,
                .local         = 0,
                .size          = 65536,
                .files         = { "roms/machines/m326/m326_v5.2_m601-326.bin", "" }
            },
            { .files_no = 0 }
        }
    },
    { .name = "", .description = "", .type = CONFIG_END }
    // clang-format on
};

const device_t m326_device = {
    .name          = "PC Chips M326 v5.2",
    .internal_name = "m326",
    .flags         = 0,
    .local         = 0,
    .init          = NULL,
    .close         = NULL,
    .reset         = NULL,
    .available     = NULL,
    .speed_changed = NULL,
    .force_redraw  = NULL,
    .config        = m326_config
};

int
machine_at_m326_init(const machine_t *model)
{
    int         ret = 0;
    const char *fn;

    if (!device_available(model->device))
        return ret;

    device_context(model->device);
    fn  = device_get_bios_file(machine_get_device(machine), device_get_config_bios("bios"), 0);
    ret = bios_load_linear(fn, 0x000f0000, 65536, 0);

    if (bios_only || !ret)
        return ret;

    machine_at_common_init(model);
    device_add(&m326_chipset_device);
    device_add(&port_92_device);
    device_add_params(machine_get_kbc_device(machine), (void *) model->kbc_params);

    if (fdc_current[0] == FDC_INTERNAL)
        device_add(&fdc_at_device);

    return ret;
}

/* 386IS-B rev. 6.2, external ISA floppy controller. */
int
machine_at_386isb_init(const machine_t *model)
{
    int ret = bios_load_linear("roms/machines/386isb/386isb-62-ami.bin",
                               0x000f0000, 65536, 0);

    if (bios_only || !ret)
        return ret;

    machine_at_common_init(model);
    device_add(&sis_85c460_device);
    device_add_params(machine_get_kbc_device(machine), (void *) model->kbc_params);

    return ret;
}

/* UNIchip U4800-VLX, partial model based on the 367C AMI firmware.
   Index numbers below are chipset registers, not port numbers. */

typedef struct u4800_t {
    mem_mapping_t alias[4];
    uint8_t index;
    uint8_t regs[16];
} u4800_t;

/* AMI 2.0A F000:266C..2853 copies C000..EFFF one 16 KiB page at a
   time. Each pair selects disabled, shadow, copy, or shadow + WP. */
static void
u4800_window(uint8_t reg, uint8_t value, uint8_t changed)
{
    static const uint32_t access[4] = {
        MEM_READ_EXTANY   | MEM_WRITE_EXTANY,
        MEM_READ_INTERNAL | MEM_WRITE_INTERNAL,
        MEM_READ_EXTANY   | MEM_WRITE_INTERNAL,
        MEM_READ_INTERNAL | MEM_WRITE_DISABLED
    };
    uint32_t base = 0xc0000 + ((reg - 0x22) << 16);

    for (int i = 0; i < 4; i++) {
        if (changed & (3 << (i * 2)))
            mem_set_mem_state_both(base + i * 0x4000, 0x4000, access[(value >> (i * 2)) & 3]);
    }
    flushmmucache_nopc();
}

/* F000:263F copies 64 KiB with bit 0 set, then clears it. */
static void
u4800_bios(uint8_t value)
{
    shadowbios_write = value & 1;
    shadowbios       = !shadowbios_write;
    if (shadowbios_write)
        mem_set_mem_state_both(0xf0000, 0x10000, MEM_READ_EXTANY | MEM_WRITE_INTERNAL);
    else
        mem_set_mem_state_both(0xf0000, 0x10000, MEM_READ_INTERNAL | MEM_WRITE_DISABLED);
    flushmmucache_nopc();
}

static uint8_t
u4800_read(uint16_t port, void *priv)
{
    const u4800_t *dev = priv;

    if (port != 0x23 || dev->index < 0x20 || dev->index > 0x2f)
        return 0xff;

    return dev->regs[dev->index - 0x20];
}

/* The photographed board has four 32K x 8 data SRAMs. With a larger
   cache selected the missing address lines cause index aliases. This
   experimental approximation covers the conventional-memory aperture
   during sizing, not cache tags, eviction or cycle-level behaviour. */
static uint8_t
u4800_alias_read(uint32_t addr, void *priv)
{
    return mem_read_ram(addr & 0x1ffff, priv);
}

static uint16_t
u4800_alias_readw(uint32_t addr, void *priv)
{
    return mem_read_ramw(addr & 0x1ffff, priv);
}

static uint32_t
u4800_alias_readl(uint32_t addr, void *priv)
{
    return mem_read_raml(addr & 0x1ffff, priv);
}

static void
u4800_alias_write(uint32_t addr, uint8_t val, void *priv)
{
    mem_write_ram(addr & 0x1ffff, val, priv);
}

static void
u4800_alias_writew(uint32_t addr, uint16_t val, void *priv)
{
    mem_write_ramw(addr & 0x1ffff, val, priv);
}

static void
u4800_alias_writel(uint32_t addr, uint32_t val, void *priv)
{
    mem_write_raml(addr & 0x1ffff, val, priv);
}

static void
u4800_cache(u4800_t *dev, uint8_t value)
{
    const unsigned int size = (value >> 1) & 7;
    const int oversized = (value & 0x80) && size >= 3 && size <= 5;

    for (int i = 0; i < 4; i++) {
        if (oversized)
            mem_mapping_enable(&dev->alias[i]);
        else
            mem_mapping_disable(&dev->alias[i]);
    }
    flushmmucache();
}

/* AMI 2.0A F000:2B9A, BIOS 1.0 table at 3A43h. The 386 uses
   CLK2 (twice the CPU clock). Only the Setup-selectable codes. */
static void
u4800_at_clock(uint8_t value)
{
    switch (value & 7) {
        case 1:
        case 2:
        case 3:
            cpu_set_isa_speed((int) (cpu_busspeed / (2 + (value & 7))));
            break;
        case 6:
            cpu_set_isa_speed(7159091);
            break;
        default:
            break;
    }
}

static void
u4800_waitstates(const u4800_t *dev)
{
    /* The UI uses 0 for Auto, n+1 for n wait states. A user override
       takes priority. Never persist a chipset register in the config. */
    const int saved = cpu_waitstates;

    if (!saved)
        cpu_waitstates = 1 + (dev->regs[6] >> 6);
    cpu_update_waitstates();
    cpu_waitstates = saved;
}

static void
u4800_write(uint16_t port, uint8_t value, void *priv)
{
    u4800_t *dev = priv;

    if (port == 0x22) {
        dev->index = value;
        return;
    }
    if (dev->index < 0x20 || dev->index > 0x2f)
        return;

    const uint8_t reg     = dev->index;
    const uint8_t changed = dev->regs[reg - 0x20] ^ value;
    dev->regs[reg - 0x20] = value;
    if (!changed)
        return;

    switch (reg) {
        case 0x21:
            /* External cache enable, AMI F000:8D01 and F000:8D45. */
            if (changed & 0x8e)
                u4800_cache(dev, value);
            if (changed & 0x80) {
                cpu_cache_ext_enabled = !!(value & 0x80);
                u4800_waitstates(dev);
            }
            break;
        case 0x22:
        case 0x23:
        case 0x24:
            u4800_window(reg, value, changed);
            break;
        case 0x25:
            if (changed & 1)
                u4800_bios(value);
            break;
        case 0x26:
            if (changed & 0xc0)
                u4800_waitstates(dev);
            break;
        case 0x27:
            if (changed & 7)
                u4800_at_clock(value);
            break;
        default:
            /* Unconfirmed fields retain readback only. */
            break;
    }
}

static void
u4800_reset(void *priv)
{
    u4800_t *dev = priv;

    dev->index = 0;
    memset(dev->regs, 0, sizeof(dev->regs));
    u4800_cache(dev, 0);
    dev->regs[5] = 1;
    for (int reg = 0x22; reg <= 0x24; reg++)
        u4800_window(reg, 0, 0xff);
    u4800_bios(1);
    cpu_cache_ext_enabled = 0;
    cpu_update_waitstates();
}

static void *
u4800_init(UNUSED(const device_t *info))
{
    u4800_t *dev = calloc(1, sizeof(*dev));

    for (int i = 0; i < 4; i++)
        mem_mapping_add(&dev->alias[i], (i + 1) * 0x20000, 0x20000,
                        u4800_alias_read, u4800_alias_readw, u4800_alias_readl,
                        u4800_alias_write, u4800_alias_writew, u4800_alias_writel,
                        ram, MEM_MAPPING_INTERNAL, dev);
    u4800_reset(dev);
    io_sethandler(0x0022, 2, u4800_read, NULL, NULL, u4800_write, NULL, NULL, dev);
    return dev;
}

static const device_t u4800_device = {
    .name          = "UNIchip U4800-VLX (experimental)",
    .internal_name = "u4800vlx",
    .init          = u4800_init,
    .close         = free,
    .reset         = u4800_reset,
};

/* Laboratory board for firmware bring-up with ordinary AT peripherals. */
int
machine_at_uni367c_probe_init(const machine_t *model)
{
    int ret = bios_load_linear("roms/machines/uni367cprobe/367c.bin", 0x000f0000, 65536, 0);

    if (bios_only || !ret)
        return ret;

    machine_at_common_init(model);
    device_add_params(machine_get_kbc_device(machine), (void *) model->kbc_params);

    device_add(&u4800_device);

    if (fdc_current[0] == FDC_INTERNAL)
        device_add(&fdc_at_device);

    return ret;
}
