#ifndef EMU_CYRIX_EMC87_H
#define EMU_CYRIX_EMC87_H

#include <stdint.h>
#include <86box/device.h>

/* Physical aperture offsets in Cyrix CHECKS.EXE from the FasMath diagnostic disk. */
enum {
    EMC87_FADDS  = 0x0010,
    EMC87_FMULS  = 0x0030,
    EMC87_FCOMS  = 0x0050,
    EMC87_FCOMPS = 0x0070,
    EMC87_FSUBS  = 0x0090,
    EMC87_FSUBRS = 0x00b0,
    EMC87_FDIVS  = 0x00d0,
    EMC87_FDIVRS = 0x00f0,
    EMC87_FLDS   = 0x0210,
    EMC87_FSTS   = 0x0250,
    EMC87_FSTPS  = 0x0270,
};

/* MMIO layout from MetaWare High C 1.73 and the Cyrix CHECKS instruction table. */
enum {
    EMC87_FCHS   = 0x0380,
    EMC87_FILD32 = 0x0600,
    EMC87_FLDE   = 0x0650,
    EMC87_FSTPE  = 0x06e0,
    EMC87_FADDD  = 0x0800,
    EMC87_FMULD  = 0x0820,
    EMC87_FCOMD  = 0x0840,
    EMC87_FCOMPD = 0x0860,
    EMC87_FSUBD  = 0x0880,
    EMC87_FSUBRD = 0x08a0,
    EMC87_FDIVD  = 0x08c0,
    EMC87_FDIVRD = 0x08e0,
    EMC87_FLDD   = 0x0a00,
    EMC87_FMXO   = 0x0a20,
    EMC87_FSTD   = 0x0a40,
    EMC87_FSTPD  = 0x0a60,
    EMC87_FTAR   = 0x0aa0,
    EMC87_FSTSW  = 0x0ae0,
    EMC87_FADDP1 = 0x0d04,
};

void cyrix_emc87_write_single(uint32_t command, uint32_t value);
uint32_t cyrix_emc87_read_single(uint32_t command);
void cyrix_emc87_write_wide(uint32_t command, uint64_t bits, uint16_t sign_exp);
int cyrix_emc87_read_wide(uint32_t command, uint64_t *bits, uint16_t *sign_exp);
void cyrix_emc87_addp1(void);
void cyrix_emc87_change_sign(void);
uint16_t cyrix_emc87_status(void);
extern const device_t cyrix_emc87_device;

#endif
