#ifndef EMU_CYRIX_EMC87_H
#define EMU_CYRIX_EMC87_H

#include <stdint.h>
#include <86box/device.h>

void cyrix_emc87_load_single(uint32_t value);
extern const device_t cyrix_emc87_device;

#endif
