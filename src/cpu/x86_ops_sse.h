/* SPDX-License-Identifier: GPL-2.0-or-later */
/* SSE1 helpers adapted from PCBox 6.0. */

#define SSE_GETSRC32()                                    \
    if (cpu_mod == 3) {                                   \
        src = sse_state.xmm[cpu_rm];                      \
        CLOCK_CYCLES(1);                                  \
    } else {                                              \
        SEG_CHECK_READ(cpu_state.ea_seg);                 \
        src.l[0] = readmeml(easeg, cpu_state.eaaddr);     \
        if (cpu_state.abrt)                               \
            return 1;                                     \
        src.l[1] = 0;                                     \
        src.q[1] = 0;                                     \
        CLOCK_CYCLES(2);                                  \
    }

#define SSE_GETSRC64()                                    \
    if (cpu_mod == 3) {                                   \
        src = sse_state.xmm[cpu_rm];                      \
        CLOCK_CYCLES(1);                                  \
    } else {                                              \
        SEG_CHECK_READ(cpu_state.ea_seg);                 \
        src.q[0] = readmemq(easeg, cpu_state.eaaddr);     \
        if (cpu_state.abrt)                               \
            return 1;                                     \
        src.q[1] = 0;                                     \
        CLOCK_CYCLES(2);                                  \
    }

#define SSE_GETSRC()                                      \
    if (cpu_mod == 3) {                                   \
        src = sse_state.xmm[cpu_rm];                      \
        CLOCK_CYCLES(1);                                  \
    } else {                                              \
        SEG_CHECK_READ(cpu_state.ea_seg);                 \
        CHECK_READ(cpu_state.ea_seg, cpu_state.eaaddr, cpu_state.eaaddr + 15) \
        if (cpu_state.eaaddr & 0xf) {                     \
            x86gpf(NULL, 0);                              \
            if (cpu_state.abrt)                           \
                return 1;                                 \
        }                                                 \
        src.q[0] = readmemq(easeg, cpu_state.eaaddr);     \
        if (cpu_state.abrt)                               \
            return 1;                                     \
        src.q[1] = readmemq(easeg, cpu_state.eaaddr + 8); \
        if (cpu_state.abrt)                               \
            return 1;                                     \
        CLOCK_CYCLES(2);                                  \
    }

#define SSE_ENTER()  \
    if ((cr0 & 0x4) || !(cr4 & CR4_OSFXSR)) { \
        cpu_state.pc = cpu_state.oldpc;       \
        x86illegal();                         \
        return 1;                             \
    }                \
    if (cr0 & 0x8) { \
        x86_int(7);  \
        return 1;    \
    }

static struct softfloat_status_t mxcsr_to_softfloat_status_word(void)
{
    struct softfloat_status_t status;
    status.softfloat_exceptionFlags             = 0; // clear exceptions before execution
    status.softfloat_roundingMode               = (sse_state.mxcsr >> 13) & 3;
    status.softfloat_flush_underflow_to_zero    = ((sse_state.mxcsr >> 15) & 1) && ((sse_state.mxcsr >> 11) & 1);
    status.softfloat_suppressException          = 0;
    status.softfloat_exceptionMasks             = (sse_state.mxcsr >> 7) & 0x3f;
    status.softfloat_denormals_are_zeros        = (sse_state.mxcsr >> 6) & 1;
    return status;
}

static int softfloat_status_word_to_mxcsr(struct softfloat_status_t status)
{
    uint32_t unmasked = ((~sse_state.mxcsr >> 7) & 0x3f) & (status.softfloat_exceptionFlags & 0x3f);
    if(unmasked & 7) status.softfloat_exceptionFlags &= 0x7;
    sse_state.mxcsr |= status.softfloat_exceptionFlags & 0x3f;
    if (sse_state.mxcsr & unmasked & 0x3f) {
        if (cr4 & CR4_OSXMMEXCPT)
            x86_int(0x13);
        else
            x86illegal();
        return 1;
    }
    return 0;
}
