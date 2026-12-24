# Alsea River 386SX

The Alsea River is Sergey Kiselev's SARC RC2016A-based motherboard derived from the
PC Chips M396F. This profile follows the revision 2.3 schematic and uses the
VIA VT82C42N-compatible configuration of the AT keyboard controller. It
models JP6 in position 1–2, which routes the PS/2 auxiliary device to IRQ12.
Video and floppy/IDE controllers are ISA expansion cards on this board.

The Award 4.50 image provided by the board project is a 128 KiB image. Place
it at `roms/machines/alseariver386sx/SARC_RC2016-Award-4.50.bin`. The board
decodes it at E0000h–FFFFFh and aliases it at the top of the 386SX address
space for reset. The first tested CPU/RAM configuration is an Intel 386SX
at 33 MHz with 4 MiB of RAM.

## Chipset model

The model exposes the indexed registers at 22h/23h. It implements FPU status,
front-panel Turbo switch status, shadow RAM selection, the chipset A20 request
and CPU reset. The keyboard controller retains its separate A20 request.
In the Award POST, register 82h moves from 0Fh to 2Fh and then 3Fh while
copying and switching the system ROM. Register 83h moves from 00h to C0h
and then CCh for the first 32 KiB of the video ROM. In both paths the
first stage allows ROM reads and routes writes to RAM.

The PC/AT core provides the PICs, PIT, DMA, RTC and memory. Register 81h
selects the number of visible banks and limits their addressable size. For
documented total capacities from 512 KiB to 16 MiB, the model uses one
representative SIMM population per capacity (two banks at 1, 4, and 16 MiB).
It clips the programmed span to each populated bank and maps the banks
consecutively, preserving the ISA memory hole and the reset ROM. This is
a decoded-bank model. It leaves undocumented physical row/column wrap
unmodeled. Other RAM sizes continue using the flat PC/AT mapping.

Registers 88h–8Fh can map 16 KiB of DRAM,
select the AT bus, or alias live system flash into C0000h–EFFFFh.
Disabling a frame restores normal shadow and device decoding. An enabled
DRAM frame outside installed memory reads FFh and drops writes.
The BIOS alias uses the programmed address lines A16–A14 and reads through
the flash's unshadowed 386SX reset mapping. This candidate leaves writes to
the alias disabled. The page-selection rule follows the register fields
and the board wiring. Verification on silicon, overlapping frame definitions,
and window encodings Ch–Fh need further characterization.

The SST39SF010 flash device replaces the initial ROM mapping. Its
programming and 4 KiB sector erase commands update the machine's private
NVR image. The original firmware image supplies the initial flash contents.

The DRAM timing model accounts for the wait state and RAS-to-CAS settings
in 90h, the RAS-to-CAS and precharge settings in 86h, and the refresh rate
and burst length in 86h. It approximates the total time in CPU clocks.
The front-panel Turbo switch setting drives 80h bit 4 and 90h bit 6. An
open switch or a clear 87h bit 5 adds a provisional READY wait. The LED
control in 87h bit 4 remains readable independently. CLK2 and the PIT rate
stay fixed in the model.

ISA BCLK is 7.15909 MHz. The I/O timing model uses 4.5 BCLK for a byte
strobe and 1.5 BCLK for an aligned word strobe. It estimates transfer widths
from the I/O handler and relies on the expansion device's existing memory
timing. ISA refresh is modeled as bus occupancy on PIT channel 1 when
87h bit 7 is clear, independent of the port 61h indicator. Award 4.50 Setup
programs this polarity. The PIT trigger and the length of the bus grant
require hardware confirmation. Bit 6 of 87h remains a latch pending a
description or measurement of the ATBUS stepping effect.

The tested firmware uses the standard keyboard-controller path to enable
A20 during the extended-memory test.

## References

- [Alsea River hardware project and schematics](https://github.com/skiselev/mb386sx-rc2016).
- [SARC RC2016 register and pin reference](https://github.com/skiselev/mb386sx-rc2016/blob/main/SARC_RC2016.md).
- [Hardware setup and IRQ12 selection](https://github.com/skiselev/mb386sx-rc2016/blob/main/User_Guide.md#jp6---irq12-source-select).
