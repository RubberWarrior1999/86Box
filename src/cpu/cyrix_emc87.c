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

static uint32_t
cyrix_emc87_readl(uint32_t address, UNUSED(void *priv))
{
    const uint32_t command = address - EMC87_BASE;
    if (command == EMC87_FSTS || command == EMC87_FSTPS)
        return cyrix_emc87_read_single(command);
    return UINT32_MAX;
}

static void
cyrix_emc87_writel(uint32_t address, uint32_t value, UNUSED(void *priv))
{
    uint32_t command = address - EMC87_BASE;

    /* The original single-load example uses 0200h (Dr. Dobb's Journal,
       May 1991). CHECKS uses 0210h. Keep both known encodings. */
    if (command == 0x0200)
        command = EMC87_FLDS;
    if (command == EMC87_FLDS ||
        (command <= EMC87_FDIVRS && (command & 0x1f) == EMC87_FADDS))
        cyrix_emc87_write_single(command, value);
}

static void *
cyrix_emc87_init(UNUSED(const device_t *info))
{
    mem_mapping_t *mapping = calloc(1, sizeof(*mapping));
    if (mapping != NULL)
        mem_mapping_add(mapping, EMC87_BASE, EMC87_SIZE,
                        NULL, NULL, cyrix_emc87_readl, NULL, NULL, cyrix_emc87_writel,
                        NULL, MEM_MAPPING_EXTERNAL, NULL);
    return mapping;
}

const device_t cyrix_emc87_device = {
    .name          = "Cyrix FasMath EMC87",
    .internal_name = "cxemc87",
    .init          = cyrix_emc87_init,
    .close         = free,
};
