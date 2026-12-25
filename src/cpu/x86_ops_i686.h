/*
 * 86Box    A hypervisor and IBM PC system emulator that specializes in
 *          running old operating systems and software designed for IBM
 *          PC systems and compatibles from 1981 through fairly recent
 *          system designs based on the PCI bus.
 *
 *          This file is part of the 86Box distribution.
 *
 *          x86 i686 (Pentium Pro/Pentium II) CPU Instructions.
 *
 *
 *
 * Authors: Miran Grca, <mgrca8@gmail.com>
 *          Copyright 2016-2020 Miran Grca.
 */
static int
opSYSENTER(uint32_t fetchdat)
{
    int ret = sysenter(fetchdat);

    if (ret <= 1)
        CPU_BLOCK_END();

    return ret;
}

static int
opSYSEXIT(uint32_t fetchdat)
{
    int ret = sysexit(fetchdat);

    if (ret <= 1)
        CPU_BLOCK_END();

    return ret;
}

/* SSE state shares the legacy 512-byte FXSAVE image with x87 and MMX. */
static int
fx_sse_state(unsigned operation)
{
    uint32_t addr = cpu_state.eaaddr;

    if (operation == 7 && cpu_mod == 3) {
        ILLEGAL_ON(cpu_rm != 0);
        /* Memory writes are already ordered in the emulator. */
        CLOCK_CYCLES(1);
        return 0;
    }

    ILLEGAL_ON(cpu_mod == 3 || operation > 3);
    if (operation >= 2) {
        ILLEGAL_ON((cr0 & 4) || !(cr4 & CR4_OSFXSR));
        if (cr0 & 8) {
            x86_int(7);
            return 1;
        }
        if (operation == 2) {
            SEG_CHECK_READ(cpu_state.ea_seg);
            CHECK_READ(cpu_state.ea_seg, addr, addr + 3);
            uint32_t mxcsr = readmeml(easeg, addr);
            if (cpu_state.abrt)
                return 1;
            if (mxcsr & ~SSE_MXCSR_MASK) {
                x86gpf(NULL, 0);
                return 1;
            }
            sse_state.mxcsr = mxcsr;
        } else {
            SEG_CHECK_WRITE(cpu_state.ea_seg);
            CHECK_WRITE(cpu_state.ea_seg, addr, addr + 3);
            writememl(easeg, addr, sse_state.mxcsr);
        }
        CLOCK_CYCLES(1);
        return cpu_state.abrt;
    }

    if (operation == 0) {
        SEG_CHECK_WRITE(cpu_state.ea_seg);
        CHECK_WRITE(cpu_state.ea_seg, addr, addr + 287);
        writememl(easeg, addr + 24, sse_state.mxcsr);
        writememl(easeg, addr + 28, SSE_MXCSR_MASK);
        for (unsigned i = 0; i < 8 && !cpu_state.abrt; i++) {
            writememq(easeg, addr + 160 + i * 16, sse_state.xmm[i].q[0]);
            if (!cpu_state.abrt)
                writememq(easeg, addr + 168 + i * 16, sse_state.xmm[i].q[1]);
        }
    } else if (cr4 & CR4_OSFXSR) {
        SEG_CHECK_READ(cpu_state.ea_seg);
        CHECK_READ(cpu_state.ea_seg, addr, addr + 287);
        sse_state_t restored;
        restored.mxcsr = readmeml(easeg, addr + 24);
        if (cpu_state.abrt)
            return 1;
        if (restored.mxcsr & ~SSE_MXCSR_MASK) {
            x86gpf(NULL, 0);
            return 1;
        }
        for (unsigned i = 0; i < 8; i++) {
            restored.xmm[i].q[0] = readmemq(easeg, addr + 160 + i * 16);
            if (cpu_state.abrt)
                return 1;
            restored.xmm[i].q[1] = readmemq(easeg, addr + 168 + i * 16);
            if (cpu_state.abrt)
                return 1;
        }
        sse_state = restored;
    }
    return cpu_state.abrt;
}

static int
sf_fx_save_stor_common(uint32_t fetchdat, int bits)
{
    uint8_t  fxinst = 0;
    uint32_t tag_byte;
    unsigned index;
    floatx80 reg;

    if (CPUID < 0x650)
        return ILLEGAL(fetchdat);

    if (bits == 32) {
        fetch_ea_32(fetchdat);
    } else {
        fetch_ea_16(fetchdat);
    }

    if (cpu_state.abrt)
        return 1;
    fxinst = cpu_reg;
    const int has_sse = cpu_has_feature(CPU_FEATURE_SSE);
    if (has_sse && fxinst > 1)
        return fx_sse_state(fxinst);
    if (has_sse)
        ILLEGAL_ON(cpu_mod == 3);
    FP_ENTER();

    if ((cpu_state.eaaddr + (has_sse ? easeg : 0)) & 0xf) {
        x386_dynarec_log("Effective address %08X not on 16-byte boundary\n", cpu_state.eaaddr);
        x86gpf(NULL, 0);
        return cpu_state.abrt;
    }

    if ((fxinst > 1) || (cpu_mod == 3)) {
        x86illegal();
        return cpu_state.abrt;
    }

    if (has_sse && fx_sse_state(fxinst))
        return 1;

    if (fxinst == 1) {
        /* FXRSTOR */
        fpu_state.cwd = readmemw(easeg, cpu_state.eaaddr);
        fpu_state.swd = readmemw(easeg, cpu_state.eaaddr + 2);
        fpu_state.tos = (fpu_state.swd >> 11) & 7;

        /* always set bit 6 as '1 */
        fpu_state.cwd = (fpu_state.cwd & ~FPU_CW_Reserved_Bits) | 0x0040;

        /* Restore x87 FPU Opcode */
        /* The lower 11 bits contain the FPU opcode, upper 5 bits are reserved */
        fpu_state.foo = readmemw(easeg, cpu_state.eaaddr + 6) & 0x7FF;

        if (bits == 32)
            fpu_state.fip = readmeml(easeg, cpu_state.eaaddr + 8);
        else
            fpu_state.fip = readmemw(easeg, cpu_state.eaaddr + 8);
        fpu_state.fcs = readmemw(easeg, cpu_state.eaaddr + 12);

        tag_byte = readmemb(easeg, cpu_state.eaaddr + 4);

        if (bits == 32)
            fpu_state.fdp = readmeml(easeg, cpu_state.eaaddr + 16);
        else
            fpu_state.fdp = readmemw(easeg, cpu_state.eaaddr + 16);
        fpu_state.fds = readmemw(easeg, cpu_state.eaaddr + 20);

        /* load i387 register file */
        for (index = 0; index < 8; index++) {
            reg.signif  = readmemq(easeg, cpu_state.eaaddr + (index * 16) + 32);
            reg.signExp = readmemw(easeg, cpu_state.eaaddr + (index * 16) + 40);

            // update tag only if it is not empty
            FPU_save_regi_tag(reg, IS_TAG_EMPTY(index) ? X87_TAG_EMPTY : FPU_tagof(reg), index);
        }

        fpu_state.tag = unpack_FPU_TW(tag_byte);

        /* check for unmasked exceptions */
        if (fpu_state.swd & ~fpu_state.cwd & FPU_CW_Exceptions_Mask) {
            /* set the B and ES bits in the status-word */
            fpu_state.swd |= (FPU_SW_Summary | FPU_SW_Backward);
        } else {
            /* clear the B and ES bits in the status-word */
            fpu_state.swd &= ~(FPU_SW_Summary | FPU_SW_Backward);
        }

        CLOCK_CYCLES(1);
    } else {
        /* FXSAVE */
        writememw(easeg, cpu_state.eaaddr, i387_get_control_word());
        writememw(easeg, cpu_state.eaaddr + 2, i387_get_status_word());
        writememw(easeg, cpu_state.eaaddr + 4, pack_FPU_TW(fpu_state.tag));

        /* x87 FPU Opcode (16 bits) */
        /* The lower 11 bits contain the FPU opcode, upper 5 bits are reserved */
        writememw(easeg, cpu_state.eaaddr + 6, fpu_state.foo);

        /*
         * x87 FPU IP Offset (32/64 bits)
         * The contents of this field differ depending on the current
         * addressing mode (16/32/64 bit) when the FXSAVE instruction was executed:
         *   + 64-bit mode - 64-bit IP offset
         *   + 32-bit mode - 32-bit IP offset
         *   + 16-bit mode - low 16 bits are IP offset; high 16 bits are reserved.
         * x87 CS FPU IP Selector
         *   + 16 bit, in 16/32 bit mode only
         */
        if (bits == 32)
            writememl(easeg, cpu_state.eaaddr + 8, fpu_state.fip);
        else
            writememl(easeg, cpu_state.eaaddr + 8, fpu_state.fip & 0xffff);
        writememl(easeg, cpu_state.eaaddr + 12, fpu_state.fcs);

        /*
         * x87 FPU Instruction Operand (Data) Pointer Offset (32/64 bits)
         * The contents of this field differ depending on the current
         * addressing mode (16/32 bit) when the FXSAVE instruction was executed:
         *   + 64-bit mode - 64-bit offset
         *   + 32-bit mode - 32-bit offset
         *   + 16-bit mode - low 16 bits are offset; high 16 bits are reserved.
         * x87 DS FPU Instruction Operand (Data) Pointer Selector
         *   + 16 bit, in 16/32 bit mode only
         */
        if (bits == 32)
            writememl(easeg, cpu_state.eaaddr + 16, fpu_state.fdp);
        else
            writememl(easeg, cpu_state.eaaddr + 16, fpu_state.fdp & 0xffff);
        writememl(easeg, cpu_state.eaaddr + 20, fpu_state.fds);

        /* store i387 register file */
        for (index = 0; index < 8; index++) {
            const floatx80 fp = FPU_read_regi(index);

            writememq(easeg, cpu_state.eaaddr + (index * 16) + 32, fp.signif);
            writememw(easeg, cpu_state.eaaddr + (index * 16) + 40, fp.signExp);
        }

        CLOCK_CYCLES(1);
    }

    return cpu_state.abrt;
}

static int
fx_save_stor_common(uint32_t fetchdat, int bits)
{
    uint8_t  fxinst     = 0;
    uint16_t twd        = x87_gettag();
    uint32_t old_eaaddr = 0;
    uint8_t  ftwb       = 0;
    uint16_t rec_ftw    = 0;
    uint16_t fpus       = 0;
    int      i;
    int      mmx_tags = 0;
    if (CPUID < 0x650)
        return ILLEGAL(fetchdat);

    if (bits == 32) {
        fetch_ea_32(fetchdat);
    } else {
        fetch_ea_16(fetchdat);
    }

    if (cpu_state.abrt)
        return 1;
    fxinst = cpu_reg;
    const int has_sse = cpu_has_feature(CPU_FEATURE_SSE);
    if (has_sse && fxinst > 1)
        return fx_sse_state(fxinst);
    if (has_sse)
        ILLEGAL_ON(cpu_mod == 3);
    FP_ENTER();

    if ((cpu_state.eaaddr + (has_sse ? easeg : 0)) & 0xf) {
        x386_dynarec_log("Effective address %08X not on 16-byte boundary\n", cpu_state.eaaddr);
        x86gpf(NULL, 0);
        return cpu_state.abrt;
    }

    if ((fxinst > 1) || (cpu_mod == 3)) {
        x86illegal();
        return cpu_state.abrt;
    }

    old_eaaddr = cpu_state.eaaddr;

    if (has_sse && fx_sse_state(fxinst))
        return 1;

    if (fxinst == 1) {
        /* FXRSTOR */
        cpu_state.npxc = readmemw(easeg, cpu_state.eaaddr);
        fpus           = readmemw(easeg, cpu_state.eaaddr + 2);
        cpu_state.npxc = (cpu_state.npxc & ~FPU_CW_Reserved_Bits) | 0x0040;
        codegen_set_rounding_mode((cpu_state.npxc >> 10) & 3);
        cpu_state.TOP = (fpus >> 11) & 7;
        cpu_state.npxs = fpus & ~FPU_SW_Top;

        if (bits == 32)
            x87_pc_off = readmeml(easeg, cpu_state.eaaddr + 8);
        else
            x87_pc_off = readmemw(easeg, cpu_state.eaaddr + 8);
        x87_pc_seg = readmemw(easeg, cpu_state.eaaddr + 12);

        ftwb = readmemb(easeg, cpu_state.eaaddr + 4);
        x87_op = readmemw(easeg, cpu_state.eaaddr + 6) & 0x07ff;

        if (bits == 32)
            x87_op_off = readmeml(easeg, cpu_state.eaaddr + 16);
        else
            x87_op_off = readmemw(easeg, cpu_state.eaaddr +16);
        x87_op_seg = readmemw(easeg, cpu_state.eaaddr + 20);

        for (i = 0; i <= 7; i++) {
            const unsigned reg_index = (cpu_state.TOP + i) & 7;
            floatx80 reg;

            cpu_state.eaaddr = old_eaaddr + 32 + (i << 4);
            reg.signif = readmemq(easeg, cpu_state.eaaddr);
            reg.signExp = readmemw(easeg, cpu_state.eaaddr + 8);
            if (cpu_state.abrt)
                return cpu_state.abrt;

            /* The register slots start at ST(0), while FTW uses physical register order. */
            const unsigned tag = (ftwb & (1 << reg_index)) ? FPU_tagof(reg) : X87_TAG_EMPTY;
            rec_ftw |= tag << (reg_index * 2);
            if (reg.signExp == 0xffff)
                mmx_tags++;
        }

        cpu_state.ismmx = 0;
        /* Determine, whether or not the saved state is x87 or MMX based on a heuristic,
           because we do not keep the internal state in 64-bit precision.

           TODO: Is there no way to unify the whole lot? */
        if ((mmx_tags == 8) && !cpu_state.TOP)
            cpu_state.ismmx = 1;

        x87_settag(rec_ftw);

        if (cpu_state.ismmx) {
            for (i = 0; i <= 7; i++) {
                cpu_state.eaaddr = old_eaaddr + 32 + (i << 4);
                x87_ldmmx(&(cpu_state.MM[i]), &(cpu_state.MM_w4[i]));
            }
        } else {
            for (i = 0; i <= 7; i++) {
                cpu_state.eaaddr = old_eaaddr + 32 + (i << 4);
                x87_ld_frstor(i);
            }
        }

        CLOCK_CYCLES(1);
    } else {
        /* FXSAVE */
        ftwb = pack_FPU_TW(twd);
        fpus = (cpu_state.npxs & ~FPU_SW_Top) | ((cpu_state.TOP & 7) << 11);
        writememw(easeg, cpu_state.eaaddr, cpu_state.npxc);
        writememw(easeg, cpu_state.eaaddr + 2, fpus);
        writememb(easeg, cpu_state.eaaddr + 4, ftwb);

        writememw(easeg, cpu_state.eaaddr + 6, x87_op);
        if (bits == 32)
            writememl(easeg, cpu_state.eaaddr + 8, x87_pc_off);
        else
            writememl(easeg, cpu_state.eaaddr + 8, x87_pc_off & 0xffff);
        writememw(easeg, cpu_state.eaaddr + 12, x87_pc_seg);

        if (bits == 32)
            writememl(easeg, cpu_state.eaaddr + 16, x87_op_off);
        else
            writememl(easeg, cpu_state.eaaddr + 16, x87_op_off & 0xffff);
        writememw(easeg, cpu_state.eaaddr + 20, x87_op_seg);

        if (cpu_state.ismmx) {
            for (i = 0; i <= 7; i++) {
                cpu_state.eaaddr = old_eaaddr + 32 + (i << 4);
                x87_stmmx(cpu_state.MM[i]);
            }
        } else {
            for (i = 0; i <= 7; i++) {
                cpu_state.eaaddr = old_eaaddr + 32 + (i << 4);
                x87_st_fsave(i);
            }
        }

        cpu_state.eaaddr = old_eaaddr;

        CLOCK_CYCLES(1);
    }

    return cpu_state.abrt;
}

static int
opFXSAVESTOR_a16(uint32_t fetchdat)
{
    if (fpu_softfloat)
        return sf_fx_save_stor_common(fetchdat, 16);

    return fx_save_stor_common(fetchdat, 16);
}

static int
opFXSAVESTOR_a32(uint32_t fetchdat)
{
    if (fpu_softfloat)
        return sf_fx_save_stor_common(fetchdat, 32);

    return fx_save_stor_common(fetchdat, 32);
}

static int
opHINT_NOP_a16(uint32_t fetchdat)
{
    fetch_ea_16(fetchdat);
    CLOCK_CYCLES(1);
    return 0;
}

static int
opHINT_NOP_a32(uint32_t fetchdat)
{
    fetch_ea_32(fetchdat);
    CLOCK_CYCLES(1);
    return 0;
}
