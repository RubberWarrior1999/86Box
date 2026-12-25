/*
 * 86Box    A hypervisor and IBM PC system emulator.
 *
 *          Experimental Cyrix FasMath EMC87 memory-mapped interface.
 */

#include <stdint.h>
#include <stdlib.h>
#include <86box/cyrix_emc87.h>
#include <86box/mem.h>
#include <86box/plat_unused.h>

#define EMC87_BASE UINT32_C(0xc0000000)
#define EMC87_SIZE UINT32_C(0x1000)
#define EMC87_FLDS UINT32_C(0x0200)

static void
cyrix_emc87_writel(uint32_t address, uint32_t value, UNUSED(void *priv))
{
    /* John Letcher, Dr. Dobb's Journal, May 1991, example 3.
       Other FCODE.INC entries and the mode/status protocol are pending. */
    if (address == EMC87_BASE + EMC87_FLDS)
        cyrix_emc87_load_single(value);
}

static void *
cyrix_emc87_init(UNUSED(const device_t *info))
{
    mem_mapping_t *mapping = calloc(1, sizeof(*mapping));
    if (mapping != NULL)
        mem_mapping_add(mapping, EMC87_BASE, EMC87_SIZE,
                        NULL, NULL, NULL, NULL, NULL, cyrix_emc87_writel,
                        NULL, MEM_MAPPING_EXTERNAL, NULL);
    return mapping;
}

const device_t cyrix_emc87_device = {
    .name          = "Cyrix FasMath EMC87",
    .internal_name = "cxemc87",
    .init          = cyrix_emc87_init,
    .close         = free,
};
