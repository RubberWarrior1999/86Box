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

typedef struct {
    mem_mapping_t mapping;
    uint32_t      input_command;
    unsigned      input_remaining;
    uint64_t      input_bits;
    uint32_t      output_command;
    unsigned      output_remaining;
    uint64_t      output_bits;
    uint16_t      output_sign_exp;
} cyrix_emc87_t;

static uint32_t
cyrix_emc87_readl(uint32_t address, void *priv)
{
    cyrix_emc87_t *emc = priv;
    const uint32_t command = address - EMC87_BASE;

    switch (command) {
        case 0x0260: /* FSTP m32 in the High C encoding. */
            return cyrix_emc87_read_single(EMC87_FSTPS);
        case EMC87_FSTS:
        case EMC87_FSTPS:
            return cyrix_emc87_read_single(command);
        case EMC87_FSTD:
        case EMC87_FSTPD:
        case EMC87_FSTPE:
            emc->output_remaining = 0;
            if (!cyrix_emc87_read_wide(command, &emc->output_bits, &emc->output_sign_exp))
                break;
            emc->output_command = command;
            emc->output_remaining = command == EMC87_FSTPE ? 2 : 1;
            return (uint32_t) emc->output_bits;
        case EMC87_FTAR:
            if (emc->output_remaining && emc->output_command != EMC87_FSTPE) {
                emc->output_remaining = 0;
                return (uint32_t) (emc->output_bits >> 32);
            }
            break;
        case EMC87_FMXO:
            if (emc->output_command == EMC87_FSTPE && emc->output_remaining) {
                if (--emc->output_remaining)
                    return (uint32_t) (emc->output_bits >> 32);
                return emc->output_sign_exp;
            }
            break;
        case EMC87_FSTSW:
            return cyrix_emc87_status();
        default:
            break;
    }
    return UINT32_MAX;
}

static void
cyrix_emc87_writeb(uint32_t address, UNUSED(uint8_t value), UNUSED(void *priv))
{
    switch (address - EMC87_BASE) {
        case EMC87_FCHS:
            cyrix_emc87_change_sign();
            break;
        case EMC87_FADDP1:
            cyrix_emc87_addp1();
            break;
        default:
            break;
    }
}

static void
cyrix_emc87_writew(UNUSED(uint32_t address), UNUSED(uint16_t value), UNUSED(void *priv))
{
    /* Do not split a word write into a byte command and a second byte. */
}

static void
cyrix_emc87_writel(uint32_t address, uint32_t value, void *priv)
{
    cyrix_emc87_t *emc = priv;
    uint32_t command = address - EMC87_BASE;

    /* High C emits the low dword with the operation address. FMXO supplies
       the high dword, then the padded sign/exponent dword for m80. */
    if (command == EMC87_FMXO) {
        if (!emc->input_remaining)
            return;
        if (emc->input_remaining == 2 || emc->input_command != EMC87_FLDE)
            emc->input_bits |= (uint64_t) value << 32;
        if (--emc->input_remaining == 0)
            cyrix_emc87_write_wide(emc->input_command, emc->input_bits, (uint16_t) value);
        return;
    }
    if (command == EMC87_FLDD || command == EMC87_FLDE ||
        (command >= EMC87_FADDD && command <= EMC87_FDIVRD && (command & 0x1f) == 0)) {
        emc->input_command = command;
        emc->input_remaining = command == EMC87_FLDE ? 2 : 1;
        emc->input_bits = value;
        return;
    }

    /* High C and FBEMC87 use these dword arithmetic forms with bit 4 clear.
       Keep accepting the distinct forms from the Cyrix CHECKS table. */
    if (command == 0x0200)
        command = EMC87_FLDS;
    else if (command <= 0x00e0 && (command & 0x1f) == 0 && command != 0x0040)
        command += EMC87_FADDS;

    if (command == EMC87_FLDS || command == EMC87_FILD32 ||
        (command <= EMC87_FDIVRS && (command & 0x1f) == EMC87_FADDS))
        cyrix_emc87_write_single(command, value);
}

static void
cyrix_emc87_reset(void *priv)
{
    cyrix_emc87_t *emc = priv;
    emc->input_remaining = 0;
    emc->output_remaining = 0;
}

static void *
cyrix_emc87_init(UNUSED(const device_t *info))
{
    cyrix_emc87_t *emc = calloc(1, sizeof(*emc));
    if (emc != NULL)
        mem_mapping_add(&emc->mapping, EMC87_BASE, EMC87_SIZE,
                        NULL, NULL, cyrix_emc87_readl, cyrix_emc87_writeb, cyrix_emc87_writew, cyrix_emc87_writel,
                        NULL, MEM_MAPPING_EXTERNAL, emc);
    return emc;
}

const device_t cyrix_emc87_device = {
    .name          = "Cyrix FasMath EMC87",
    .internal_name = "cxemc87",
    .init          = cyrix_emc87_init,
    .close         = free,
    .reset         = cyrix_emc87_reset,
};
