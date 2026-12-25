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

void cyrix_emc87_write_single(uint32_t command, uint32_t value);
uint32_t cyrix_emc87_read_single(uint32_t command);
extern const device_t cyrix_emc87_device;

#endif
