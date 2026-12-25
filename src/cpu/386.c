#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <wchar.h>
#include <math.h>
#ifndef INFINITY
#    define INFINITY (__builtin_inff())
#endif

#define HAVE_STDARG_H
#include <86box/86box.h>
#include "cpu.h"
#include "x86.h"
#include "x86_ops.h"
#include "x86seg_common.h"
#include "x87_sf.h"
#include "x87.h"
#include <86box/io.h>
#include <86box/nmi.h>
#include <86box/mem.h>
#include <86box/pic.h>
#include <86box/timer.h>
#include <86box/pit.h>
#include <86box/fdd.h>
#include <86box/fdc.h>
#include <86box/machine.h>
#include <86box/plat_fallthrough.h>
#include <86box/plat_unused.h>
#include <86box/gdbstub.h>
#include <86box/debugger.h>
#include <86box/automation.h>
#include <86box/cyrix_emc87.h>
#ifndef OPS_286_386
#    define OPS_286_386
#endif
#include "x86seg.h"
#include "386_common.h"
#ifdef USE_DYNAREC
#    include "codegen.h"
#endif

#undef CPU_BLOCK_END
#define CPU_BLOCK_END()

extern int codegen_flags_changed;

#ifdef ENABLE_386_LOG
int x386_do_log = ENABLE_386_LOG;

void
x386_log(const char *fmt, ...)
{
    va_list ap;

    if (x386_do_log) {
        va_start(ap, fmt);
        pclog_ex(fmt, ap);
        va_end(ap);
    }
}
#else
#    define x386_log(fmt, ...)
#endif

#undef CPU_BLOCK_END
#define CPU_BLOCK_END()

#define getbytef()          \
    ((uint8_t) (fetchdat)); \
    cpu_state.pc++
#define getwordf()           \
    ((uint16_t) (fetchdat)); \
    cpu_state.pc += 2
#define getbyte2f()              \
    ((uint8_t) (fetchdat >> 8)); \
    cpu_state.pc++
#define getword2f()               \
    ((uint16_t) (fetchdat >> 8)); \
    cpu_state.pc += 2

static __inline void
fetch_ea_32_long(uint32_t rmdat)
{
    easeg         = cpu_state.ea_seg->base;
    if (cpu_rm == 4) {
        uint8_t sib = rmdat >> 8;

        switch (cpu_mod) {
            case 0:
                cpu_state.eaaddr = cpu_state.regs[sib & 7].l;
                cpu_state.pc++;
                break;
            case 1:
                cpu_state.pc++;
                cpu_state.eaaddr = ((uint32_t) (int8_t) getbyte()) + cpu_state.regs[sib & 7].l;
                break;
            case 2:
                cpu_state.eaaddr = (fastreadl(cs + cpu_state.pc + 1)) + cpu_state.regs[sib & 7].l;
                cpu_state.pc += 5;
                break;
        }
        /*SIB byte present*/
        if ((sib & 7) == 5 && !cpu_mod)
            cpu_state.eaaddr = getlong();
        else if ((sib & 6) == 4 && !cpu_state.ssegs) {
            easeg            = ss;
            cpu_state.ea_seg = &cpu_state.seg_ss;
        }
        if (((sib >> 3) & 7) != 4)
            cpu_state.eaaddr += cpu_state.regs[(sib >> 3) & 7].l << (sib >> 6);
    } else {
        cpu_state.eaaddr = cpu_state.regs[cpu_rm].l;
        if (cpu_mod) {
            if (cpu_rm == 5 && !cpu_state.ssegs) {
                easeg            = ss;
                cpu_state.ea_seg = &cpu_state.seg_ss;
            }
            if (cpu_mod == 1) {
                cpu_state.eaaddr += ((uint32_t) (int8_t) (rmdat >> 8));
                cpu_state.pc++;
            } else {
                cpu_state.eaaddr += getlong();
            }
        } else if (cpu_rm == 5) {
            cpu_state.eaaddr = getlong();
        }
    }
}

static __inline void
fetch_ea_16_long(uint32_t rmdat)
{
    easeg         = cpu_state.ea_seg->base;
    if (!cpu_mod && cpu_rm == 6) {
        cpu_state.eaaddr = getword();
    } else {
        switch (cpu_mod) {
            case 0:
                cpu_state.eaaddr = 0;
                break;
            case 1:
                cpu_state.eaaddr = (uint16_t) (int8_t) (rmdat >> 8);
                cpu_state.pc++;
                break;
            case 2:
                cpu_state.eaaddr = getword();
                break;
        }
        cpu_state.eaaddr += (*mod1add[0][cpu_rm]) + (*mod1add[1][cpu_rm]);
        if (mod1seg[cpu_rm] == &ss && !cpu_state.ssegs) {
            easeg            = ss;
            cpu_state.ea_seg = &cpu_state.seg_ss;
        }
        cpu_state.eaaddr &= 0xFFFF;
    }
}

#define fetch_ea_16(rmdat)       \
    cpu_state.pc++;              \
    cpu_mod = (rmdat >> 6) & 3;  \
    cpu_reg = (rmdat >> 3) & 7;  \
    cpu_rm  = rmdat & 7;         \
    if (cpu_mod != 3) {          \
        fetch_ea_16_long(rmdat); \
        if (cpu_state.abrt)      \
            return 1;            \
    }
#define fetch_ea_32(rmdat)       \
    cpu_state.pc++;              \
    cpu_mod = (rmdat >> 6) & 3;  \
    cpu_reg = (rmdat >> 3) & 7;  \
    cpu_rm  = rmdat & 7;         \
    if (cpu_mod != 3) {          \
        fetch_ea_32_long(rmdat); \
    }                            \
    if (cpu_state.abrt)          \
    return 1

#include "x86_flags.h"

#define PREFETCH_RUN(instr_cycles, bytes, modrm, reads, reads_l, writes, writes_l, ea32)      \
    do {                                                                                      \
        if (cpu_prefetch_cycles)                                                              \
            prefetch_run(instr_cycles, bytes, modrm, reads, reads_l, writes, writes_l, ea32); \
    } while (0)

#define PREFETCH_PREFIX()        \
    do {                         \
        if (cpu_prefetch_cycles) \
            prefetch_prefixes++; \
    } while (0)
#define PREFETCH_FLUSH() prefetch_flush()

#ifndef FPU_CYCLES
#    define FPU_CYCLES
#endif

#define OP_TABLE(name) ops_2386_##name
#define CLOCK_CYCLES(c)               \
    {                                 \
        if (fpu_cycles > 0) {         \
            fpu_cycles -= (c);        \
            if (fpu_cycles < 0) {     \
                cycles += fpu_cycles; \
            }                         \
        } else {                      \
            cycles -= (c);            \
        }                             \
    }

#define CLOCK_CYCLES_FPU(c)    cycles -= (c)
#define CONCURRENCY_CYCLES(c)  fpu_cycles = (c)

#define CLOCK_CYCLES_ALWAYS(c) cycles -= (c)

#define CHECK_READ_CS(size)                                                            \
    if (msw & 1 && !(cpu_state.eflags & VM_FLAG) && !(cpu_state.seg_cs.access & 0x80)) \
        x86np("Read from seg not present", cpu_state.seg_cs.seg & 0xfffc);             \
    else if ((cpu_state.pc < cpu_state.seg_cs.limit_low) ||                            \
        ((cpu_state.pc + size - 1) > cpu_state.seg_cs.limit_high))                     \
        x86gpf("Limit check (READ CS)", 0);

#include "386_ops.h"

static void
cyrix_emc87_arithmetic(uint32_t command, uint64_t value, int double_precision,
                      struct softfloat_status_t *status)
{
    if (IS_TAG_EMPTY(0)) {
        FPU_stack_underflow(0, 0, 0);
        return;
    }

    const floatx80 a = FPU_read_regi(0);
    floatx80 result;
    const int handled_nan = double_precision ? FPU_handle_NaN64(a, value, &result, status)
                                            : FPU_handle_NaN32(a, (uint32_t) value, &result, status);
    if (!handled_nan) {
        const floatx80 b = double_precision ? f64_to_extF80(value, status)
                                            : f32_to_extF80((uint32_t) value, status);
        switch (command) {
            case EMC87_FADDS:  result = extF80_add(a, b, status); break;
            case EMC87_FMULS:  result = extF80_mul(a, b, status); break;
            case EMC87_FSUBS:  result = extF80_sub(a, b, status); break;
            case EMC87_FSUBRS: result = extF80_sub(b, a, status); break;
            case EMC87_FDIVS:  result = extF80_div(a, b, status); break;
            case EMC87_FDIVRS: result = extF80_div(b, a, status); break;
            default:           return;
        }
    }
    if (!FPU_exception(0, status->softfloat_exceptionFlags, 0))
        FPU_save_regi(result, 0);
}

static void
cyrix_emc87_compare(uint32_t command, uint64_t value, int double_precision,
                   struct softfloat_status_t *status)
{
    int relation = softfloat_relation_unordered;
    uint16_t exceptions;

    if (IS_TAG_EMPTY(0)) {
        exceptions = FPU_EX_Stack_Underflow;
    } else {
        const floatx80 a = FPU_read_regi(0);
        const int operand_is_nan = double_precision ? f64_isNaN(value) : f32_isNaN((uint32_t) value);
        if (extF80_isNaN(a) || extF80_isUnsupported(a) || operand_is_nan)
            softfloat_raiseFlags(status, softfloat_flag_invalid);
        else
            relation = extF80_compare_normal(a, double_precision ? f64_to_extF80(value, status)
                                                               : f32_to_extF80((uint32_t) value, status), status);
        exceptions = status->softfloat_exceptionFlags;
    }
    if (!(exceptions & FPU_EX_Invalid) || is_IA_masked())
        setcc(FPU_status_word_flags_fpu_compare(relation));
    if (!FPU_exception(0, exceptions, 0) && command == EMC87_FCOMPS)
        FPU_pop();
}

/* These mapped commands share the x87 stack. A guest MOV does not pass
   through the ESC decoder or replace the saved x87 operand pointer. */
void
cyrix_emc87_write_single(uint32_t command, uint32_t value)
{
    const uint16_t saved_op = x87_op;
    if (!fpu_softfloat)
        x87_legacy_to_sf();

    if (!(fpu_state.swd & FPU_SW_Summary)) {
        struct softfloat_status_t status = i387cw_to_softfloat_status_word(i387_get_control_word());
        clear_C1();
        if (command == EMC87_FLDS) {
            x87_op = 0x100; /* D9 /0: load-class exception handling. */
            if (IS_TAG_EMPTY(-1)) {
                const floatx80 result = f32_to_extF80(value, &status);
                if (!(FPU_exception(0, status.softfloat_exceptionFlags, 0) & FPU_EX_Invalid)) {
                    FPU_push();
                    FPU_save_regi(result, 0);
                }
            } else
                FPU_stack_overflow(0);
        } else {
            x87_op = (command - EMC87_FADDS) >> 2; /* Equivalent D8 /n. */
            if (command == EMC87_FCOMS || command == EMC87_FCOMPS)
                cyrix_emc87_compare(command, value, 0, &status);
            else
                cyrix_emc87_arithmetic(command, value, 0, &status);
        }
    }

    if (!fpu_softfloat)
        x87_sf_to_legacy();
    x87_op = saved_op;
}

uint32_t
cyrix_emc87_read_single(uint32_t command)
{
    const uint16_t saved_op = x87_op;
    uint32_t value = UINT32_MAX;

    if (!fpu_softfloat)
        x87_legacy_to_sf();

    if (!(fpu_state.swd & FPU_SW_Summary)) {
        uint16_t exceptions;
        x87_op = command == EMC87_FSTPS ? 0x118 : 0x110; /* D9 /3 or D9 /2. */
        clear_C1();
        if (IS_TAG_EMPTY(0)) {
            value      = float32_default_nan;
            exceptions = FPU_EX_Stack_Underflow;
        } else {
            struct softfloat_status_t status = i387cw_to_softfloat_status_word(i387_get_control_word());
            value      = extF80_to_f32(FPU_read_regi(0), &status);
            exceptions = status.softfloat_exceptionFlags;
        }
        if (FPU_exception(0, exceptions, 1)) {
            value = UINT32_MAX;
        } else {
            x87_ferr_store_done();
            if (command == EMC87_FSTPS)
                FPU_pop();
        }
    }

    if (!fpu_softfloat)
        x87_sf_to_legacy();
    x87_op = saved_op;
    return value;
}

void
cyrix_emc87_write_wide(uint32_t command, uint64_t bits, uint16_t sign_exp)
{
    const uint16_t saved_op = x87_op;
    if (!fpu_softfloat)
        x87_legacy_to_sf();

    if (!(fpu_state.swd & FPU_SW_Summary)) {
        struct softfloat_status_t status = i387cw_to_softfloat_status_word(i387_get_control_word());
        clear_C1();

        if (command == EMC87_FLDD || command == EMC87_FLDE) {
            x87_op = command == EMC87_FLDD ? 0x500 : 0x328; /* DD /0 or DB /5. */
            if (!IS_TAG_EMPTY(-1)) {
                FPU_stack_overflow(0);
            } else {
                floatx80 value;
                if (command == EMC87_FLDD)
                    value = f64_to_extF80(bits, &status);
                else {
                    value.signif = bits;
                    value.signExp = sign_exp;
                }
                if (!(FPU_exception(0, status.softfloat_exceptionFlags, 0) & FPU_EX_Invalid)) {
                    FPU_push();
                    FPU_save_regi(value, 0);
                }
            }
        } else {
            x87_op = 0x400 | ((command - EMC87_FADDD) >> 2); /* DC /n. */
            const uint32_t operation = EMC87_FADDS + command - EMC87_FADDD;
            if (command == EMC87_FCOMD || command == EMC87_FCOMPD)
                cyrix_emc87_compare(operation, bits, 1, &status);
            else
                cyrix_emc87_arithmetic(operation, bits, 1, &status);
        }
    }

    if (!fpu_softfloat)
        x87_sf_to_legacy();
    x87_op = saved_op;
}

int
cyrix_emc87_read_wide(uint32_t command, uint64_t *bits, uint16_t *sign_exp)
{
    const int extended = command == EMC87_FSTPE;
    const uint16_t saved_op = x87_op;
    int transferred = 0;

    if (!fpu_softfloat)
        x87_legacy_to_sf();

    if (!(fpu_state.swd & FPU_SW_Summary)) {
        uint16_t exceptions = 0;
        x87_op = extended ? 0x338 : (command == EMC87_FSTPD ? 0x518 : 0x510);
        clear_C1();
        if (IS_TAG_EMPTY(0)) {
            *bits = extended ? floatx80_default_nan_fraction : float64_default_nan;
            *sign_exp = extended ? floatx80_default_nan_exp : 0;
            exceptions = FPU_EX_Stack_Underflow;
        } else if (extended) {
            const floatx80 value = FPU_read_regi(0);
            *bits = value.signif;
            *sign_exp = value.signExp;
        } else {
            struct softfloat_status_t status = i387cw_to_softfloat_status_word(i387_get_control_word());
            *bits = extF80_to_f64(FPU_read_regi(0), &status);
            *sign_exp = 0;
            exceptions = status.softfloat_exceptionFlags;
        }
        if (!FPU_exception(0, exceptions, !extended)) {
            x87_ferr_store_done();
            if (command != EMC87_FSTD)
                FPU_pop();
            transferred = 1;
        }
    }

    if (!fpu_softfloat)
        x87_sf_to_legacy();
    x87_op = saved_op;
    return transferred;
}

void
cyrix_emc87_addp1(void)
{
    const uint16_t saved_op = x87_op;
    if (!fpu_softfloat)
        x87_legacy_to_sf();

    if (!(fpu_state.swd & FPU_SW_Summary)) {
        x87_op = 0x6c1; /* DE C1: FADDP ST(1), ST(0). */
        clear_C1();
        if (IS_TAG_EMPTY(0) || IS_TAG_EMPTY(1)) {
            FPU_stack_underflow(0, 1, 1);
        } else {
            struct softfloat_status_t status = i387cw_to_softfloat_status_word(i387_get_control_word());
            const floatx80 result = extF80_add(FPU_read_regi(1), FPU_read_regi(0), &status);
            if (!FPU_exception(0, status.softfloat_exceptionFlags, 0)) {
                FPU_save_regi(result, 1);
                FPU_pop();
            }
        }
    }

    if (!fpu_softfloat)
        x87_sf_to_legacy();
    x87_op = saved_op;
}

uint16_t
cyrix_emc87_status(void)
{
    if (fpu_softfloat)
        return i387_get_status_word();

    return (cpu_state.npxs & ~FPU_SW_Top) | ((cpu_state.TOP << 11) & FPU_SW_Top);
}

/* What the tables above hold for an opcode the processor does not have, so
   that a debugger can tell. */
const OpFn x86_2386_illegal_op = ILLEGAL;
/* And for the x87 opcodes, 16- and 32-bit addressing. */
const OpFn x86_2386_fpu_illegal_op[2] = { FPU_ILLEGAL_a16, FPU_ILLEGAL_a32 };

void
cpu_bus_stall(int clocks)
{
    if (clocks <= 0)
        return;
    cycles -= clocks;
    /* A memory grant advances device time immediately, including inside an
     * opcode. Interpreter retirement and dynarec accounting subtract this
     * interim TSC delta instead of charging it a second time. */
    tsc += (uint32_t) clocks;
}

static int32_t
cpu_bus_period(void)
{
    /* RESET can leave the instruction loop before its timer epilogue.
     * A synchronous bus wait may already have crossed the deadline: dispatch
     * it before computing a period, otherwise a negative period spins forever. */
    if (TIMER_VAL_LESS_THAN_VAL(timer_target, tsc))
        timer_process();
    return (int32_t) (timer_target - tsc) + 1;
}

void
exec386_2386(int32_t cycs)
{
    int      ol;

    int      vector;
    int      tempi;
    int32_t  cycdiff;
    int32_t  oldcyc;
    int32_t  cycle_period;
    int32_t  ins_cycles;
    uint64_t ins_tsc;
    uint32_t addr;

    cycles += cycs;

    while (cycles > 0) {
        cycle_period = cpu_bus_period();

        x86_was_reset = 0;
        cycdiff       = 0;
        oldcyc        = cycles;
        while (cycdiff < cycle_period) {
            int ins_fetch_fault = 0;
            ins_cycles = cycles;
            ins_tsc             = tsc;

            oldcs  = CS;
            oldcpl = CPL;
            cpu_state.oldpc = cpu_state.pc;
            cpu_state.op32  = use32;

            cpu_state.ea_seg = &cpu_state.seg_ds;
            cpu_state.ssegs  = 0;

            if (inboard386_present)
                inboard_post_fixups();

            fetchdat = fastreadl_fetch(cs + cpu_state.pc);
            ol = opcode_min_length[fetchdat & 0xff];
            if ((ol == 3) && opcode_has_modrm[fetchdat & 0xff] && (((fetchdat >> 14) & 0x03) == 0x03))
                ol = 2;

            /* Breakpoint fault has priority over other faults. x86gen() delivers
               #DB right away, so fold any still-pending trap into the same DR6
               image and clear it, otherwise the epilogue raises a second #DB. A
               pending BS is always stale here - trap's TF bit is only set further
               down, once an instruction is about to retire - so it is dropped. */
            if ((cpu_state.abrt == 0) && is386 && cpu_386_check_instruction_fault()) {
                if (trap & 2)
                    dr[6] |= 0x8000;
                if (trap & 16)
                    dr[6] |= 0x2000;
                trap = 0;
                /* RF must be set in the EFLAGS image x86gen() pushes, so the
                handler's IRET resumes the instruction instead of faulting on it
                again; delivery itself leaves RF clear for the handler. */
                cpu_state.eflags |= RF_FLAG;
                x86gen();
                cpu_state.eflags &= ~RF_FLAG;
                /* No instructions executed at this point. */
                break;
            } else if (cpu_16bitbus) {
                CHECK_READ_CS(MIN(ol, 2));
            } else {
                CHECK_READ_CS(MIN(ol, 4));
            }

            if (!cpu_state.abrt) {
                /* Temp variables for FPU exception reporting. */
                cpu_state.temp_CS = CS;
                cpu_state.temp_cs = cs;
                cpu_state.temp_pc = cpu_state.pc;

#ifdef ENABLE_386_LOG
                if (in_smm)
                    x386_log("[%04X:%08X] %08X\n", CS, cpu_state.pc, fetchdat);
#endif
                opcode = fetchdat & 0xFF;
                fetchdat >>= 8;
                trap = (trap & ~1) | (!!(cpu_state.flags & T_FLAG));

                cpu_state.pc++;
                if (opcode == 0xf0)
                    in_lock = 1;
                x86_2386_opcodes[(opcode | cpu_state.op32) & 0x3ff](fetchdat);
                in_lock = 0;
                if (x86_was_reset)
                    break;
            }
#ifdef ENABLE_386_LOG
            else if (in_smm)
                x386_log("[%04X:%08X] ABRT\n", CS, cpu_state.pc);
#endif

            if (cpu_flush_pending == 1)
                cpu_flush_pending++;
            else if (cpu_flush_pending == 2) {
                cpu_flush_pending = 0;
                flushmmucache_pc();
            }

            if (cpu_end_block_after_ins)
                cpu_end_block_after_ins--;

            if (cpu_state.abrt) {
                flags_rebuild();
                tempi          = cpu_state.abrt & ABRT_MASK;
                cpu_state.abrt = 0;
                x86_doabrt_2386(tempi);
                if (cpu_state.abrt) {
                    int second_abrt = cpu_state.abrt & ABRT_MASK;
                    cpu_state.abrt = 0;
                    cpu_state.pc = cpu_state.oldpc;
                    x386_log("Double fault\n");
                    x86_fault_in_delivery_2386(tempi, second_abrt);
                    if (cpu_state.abrt) {
                        cpu_state.abrt = 0;
                        softresetx86_from(SOFT_RESET_SHUTDOWN);
                        cpu_set_edx();
#ifdef ENABLE_386_LOG
                        x386_log("Triple fault - reset\n");
#endif
                    }
                }

                if (is386 && !x86_was_reset  && ins_fetch_fault)
                    x86gen();
            } else if (new_ne) {
                flags_rebuild();
                new_ne = 0;
                oldcs = CS;
                cpu_state.oldpc = cpu_state.pc;
                x86_int(16);
            } else if (trap) {
                flags_rebuild();
                if (trap & 2) dr[6] |= 0x8000;
                if (trap & 1) dr[6] |= 0x4000;
                if (trap & 16) dr[6] |= 0x2000;
                trap = 0;
                oldcs = CS;
                cpu_state.oldpc = cpu_state.pc;
                x86_int(1);
            }

            if (smi_line)
                enter_smm_check(0);
            else if (nmi && nmi_enable && nmi_mask) {
                oldcs = CS;
                cpu_state.oldpc = cpu_state.pc;
                x86_int(2);
                nmi_enable = 0;
#ifdef OLD_NMI_BEHAVIOR
                if (nmi_auto_clear) {
                    nmi_auto_clear = 0;
                    nmi            = 0;
                }
#else
                nmi = 0;
#endif
            } else if ((cpu_state.flags & I_FLAG) && x86_external_interrupt_pending() && !cpu_end_block_after_ins) {
                cpu_pc98_interrupt_wait();
                vector = x86_external_interrupt_vector();
                if (vector != -1) {
                    flags_rebuild();
                    if (msw & 1)
                        pmodeint_2386(vector, 0);
                    else if ((vector << 2UL) + 3UL > idt.limit) {
                        /* Beyond the IDT limit: double fault on the 386 to
                           the P5, #GP on the P6 */
                        cpu_state.oldpc = cpu_state.pc;
                        x86_int(is_p6 ? 0x0d : 0x08);
                    } else {
                        if (stack32) {
                            writememw(ss, ESP - 2, cpu_state.flags);
                            writememw(ss, ESP - 4, CS);
                            writememw(ss, ESP - 6, cpu_state.pc);
                            ESP -= 6;
                        } else {
                            writememw(ss, (SP - 2) & 0xFFFF, cpu_state.flags);
                            writememw(ss, (SP - 4) & 0xFFFF, CS);
                            writememw(ss, (SP - 6) & 0xFFFF, cpu_state.pc);
                            SP -= 6;
                        }
                        addr = (vector << 2) + idt.base;
                        cpu_state.flags &= ~I_FLAG;
                        cpu_state.flags &= ~T_FLAG;
                        cpu_state.pc = readmemw(0, addr);
                        loadcs_2386(readmemw(0, addr + 2));
                    }
                }
            }

            ins_cycles -= cycles;
            cpu_bus_retire(ins_cycles, ins_tsc);

            cycdiff = oldcyc - cycles;

            if (timetolive) {
                timetolive--;
                if (!timetolive)
                    fatal("Life expired\n");
            }

            if (TIMER_VAL_LESS_THAN_VAL(timer_target, (uint64_t) tsc))
                timer_process();

#ifdef USE_GDBSTUB
            if (gdbstub_instruction())
                return;
#endif
            if (automation_int_pending)
                automation_int_check();
            if (DEBUGGER_INSTRUCTION())
                return;
        }
    }
}
