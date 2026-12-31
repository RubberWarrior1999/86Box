# Arithmetic correction candidates

Ten reviewed candidates, applied to 23 source lines across nine files. Base
revision: `dc47c5cb0ac477f772d0792c22f6eb7aad3fd18c`. The source changes are already
applied on this branch; the individual patches below describe the same changes
against that base. Do not apply them again to this branch.

| Patch | Change | Reason |
| --- | --- | --- |
| [01](01-cpu-mask-bit31.patch) | CPU paging mask: `1 << 31` to `1u << 31` | Construct the bit mask with an unsigned operand. |
| [02](02-seg-load-fields-uint32.patch) | Segment base: `(uint32_t)(word3 >> 8)` before `<< 24` | Avoid shifting a promoted signed value into bit 31. |
| [03](03-mul16-unsigned-intermediate.patch) | Both MUL16 addressing forms: `(uint32_t) AX * dst` | Two uint16_t operands can promote to int and overflow before assignment to uint32_t. |
| [04](04-audiopci-wide-mix.patch) | AudioPCI PCM products: cast the first operand to int64_t | Keep the PCM and master gain intermediates wide before shifting and saturation. |
| [05](05-aztech-bit31.patch) | Aztech IRQ15 configuration: `1u << 31` | Construct the unsigned configuration bit without a signed shift. |
| [06](06-via-ac97-wide-mix.patch) | VIA PCM products: cast the sample to int64_t in both preprocessor branches | Codec gain can reach 130448, exceeding the signed 32-bit intermediate range. |
| [07](07-emu8k-linear-wide-product.patch) | EMU8K LINEAR: `(dat2 - (int64_t) dat1) * fract` | A difference of 65535 multiplied by a uint16_t fraction can exceed int32_t. |
| [08](08-ad1848-wide-volume.patch) | AD1848 volume: cast the sample to int64_t in PIO/DMA, L/R | CS4236B seven-bit PCM volume includes positive gains up to approximately 260903. |
| [09](09-ym7128-wide-products.patch) | Six YM7128 gain expressions: use int64_t intermediates | Signed gains, accumulated taps and the final factor of two can exceed int32_t. |
| [10](10-emu8k-wide-current-volume.patch) | EMU8K current volume: `(int64_t) dat * cvcf_curr_volume` | Cubic interpolation can produce values outside the int16_t sample range before volume scaling. |

The existing divisors, shifts, final conversions and saturation remain in place.
All changed source files and these documents use LF with a final newline.

## Validation performed

The changed production units were compiled with GCC 16.2. Numerical tests using
UBSan and wider reference arithmetic completed 9,252,746 case executions with
no failed checks. This count includes repeated cases across build variants.

The complete 86Box executable was then linked and exercised with a synthetic
boot-sector guest and device I/O diagnostics. Ten selected integration records
passed, including:

- Interpreter and dynarec: 30,000 MUL16 instructions per selected CPU run,
  checking AX/DX and CF/OF, register/a16 and memory/a32 addressing.
- Protected FS descriptor base `0x81000000`, verified through the segment cache.
- RDMSR `0x80000018` returning 4 with paging disabled and 8 with paging enabled.
- Aztech configuration readback `0x81003c88`, including IRQ15/bit 31.
- VIA AC97 stereo DMA at maximum PCM gain, retaining the expected polarity.
- AudioPCI ES1373 DAC1 and DAC2 tested separately at high gain: recorded output
  L=16383 and R=-16384 on both selected captures after output scaling.
- Crystal CS4236B +12 dB PCM volume through PIO and DMA, both output channels,
  matching the wide arithmetic reference within two output units.
- EMU8K full LINEAR diagnostic build: observed intermediate product
  `-65535 * 49152 = -3221176320` while rendering RAM samples.
- EMU8K full CUBIC diagnostic build: observed current-volume product
  `38910 * 65535 = 2549966850`. The default BSPLINE4 build also rendered PCM.
- AdLib Gold/YM7128 with six active taps per output: final products
  `24192 * 131072 = 3170893824`. The production and diagnostic `main` WAV
  captures matched byte for byte.

The main integrated executable's SHA-256 was
`aab9163fe54a0522a24c9ce984512d59616b6f71c4a6ba5412bbe13af53dc997`.
LINEAR and CUBIC were separate complete diagnostic builds with coverage logging;
the default build used BSPLINE4. The source files committed here match the
corresponding tested production files byte for byte, without diagnostic logging.

## Scope and remaining validation

Integration used a synthetic boot guest and numeric PCM patterns. Windows,
application workloads, performance, listening comparisons and physical hardware
comparisons have not been tested. Full-emulator ASan/UBSan was not run; UBSan
coverage belongs to the separate numerical tests. The VIA OLD_CODE branch was
compiled and numerically tested, but the VM used its default branch. YM7128 VM
coverage demonstrated the final-product extremes; the numerical bank covered
the extreme operands of all six changed expressions.

The local integration snapshot retained a pre-existing, unrelated `vx0.c` change;
that file is excluded from this candidate branch. Harnesses, full logs, receipts
and numeric PCM captures remain in the local review delivery. This branch
contains the source candidates and their patch/validation documentation.
