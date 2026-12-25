/* SSE1 handlers adapted from PCBox 6.0 (GPL-2.0-or-later). */

static int
opCVTPI2PS_xmm_mm_a16(uint32_t fetchdat)
{
    MMX_REG src;


    SSE_ENTER();
    MMX_ENTER();
    fetch_ea_16(fetchdat);
    MMX_GETSRC();
    SSE_REG result = sse_state.xmm[cpu_reg];
    struct softfloat_status_t status = mxcsr_to_softfloat_status_word();
    result.f[0] = i32_to_f32(src.sl[0], &status);
    result.f[1] = i32_to_f32(src.sl[1], &status);
    if (softfloat_status_word_to_mxcsr(status))
        return 1;
    sse_state.xmm[cpu_reg] = result;

    return 0;
}

static int
opCVTPI2PS_xmm_mm_a32(uint32_t fetchdat)
{
    MMX_REG src;


    SSE_ENTER();
    MMX_ENTER();
    fetch_ea_32(fetchdat);
    MMX_GETSRC();
    SSE_REG result = sse_state.xmm[cpu_reg];
    struct softfloat_status_t status = mxcsr_to_softfloat_status_word();
    result.f[0] = i32_to_f32(src.sl[0], &status);
    result.f[1] = i32_to_f32(src.sl[1], &status);
    if (softfloat_status_word_to_mxcsr(status))
        return 1;
    sse_state.xmm[cpu_reg] = result;

    return 0;
}

static int
opCVTSI2SS_xmm_l_a16(uint32_t fetchdat)
{
    SSE_ENTER();
    fetch_ea_16(fetchdat);
    SSE_REG result = sse_state.xmm[cpu_reg];
    struct softfloat_status_t status = mxcsr_to_softfloat_status_word();
    if (cpu_mod == 3) {
        result.f[0] = i32_to_f32((int32_t)getr32(cpu_rm), &status);
        CLOCK_CYCLES(1);
    } else {
        int32_t src;

        SEG_CHECK_READ(cpu_state.ea_seg);
        src = readmeml(easeg, cpu_state.eaaddr);
        if (cpu_state.abrt)
            return 1;
        result.f[0] = i32_to_f32(src, &status);
        CLOCK_CYCLES(2);
    }
    if (softfloat_status_word_to_mxcsr(status))
        return 1;
    sse_state.xmm[cpu_reg] = result;

    return 0;
}

static int
opCVTSI2SS_xmm_l_a32(uint32_t fetchdat)
{
    SSE_ENTER();
    fetch_ea_32(fetchdat);
    SSE_REG result = sse_state.xmm[cpu_reg];
    struct softfloat_status_t status = mxcsr_to_softfloat_status_word();
    if (cpu_mod == 3) {
        result.f[0] = i32_to_f32((int32_t)getr32(cpu_rm), &status);
        CLOCK_CYCLES(1);
    } else {
        int32_t src;

        SEG_CHECK_READ(cpu_state.ea_seg);
        src = readmeml(easeg, cpu_state.eaaddr);
        if (cpu_state.abrt)
            return 1;
        result.f[0] = i32_to_f32(src, &status);
        CLOCK_CYCLES(2);
    }
    if (softfloat_status_word_to_mxcsr(status))
        return 1;
    sse_state.xmm[cpu_reg] = result;

    return 0;
}

static int
opCVTTPS2PI_mm_xmm_a16(uint32_t fetchdat)
{
    SSE_REG  src;
    MMX_REG result;


    SSE_ENTER();
    MMX_ENTER();
    fetch_ea_16(fetchdat);

    SSE_GETSRC64();
    struct softfloat_status_t status = mxcsr_to_softfloat_status_word();
    result.sl[0] = f32_to_i32_round_to_zero(src.f[0], &status);
    result.sl[1] = f32_to_i32_round_to_zero(src.f[1], &status);
    if (softfloat_status_word_to_mxcsr(status))
        return 1;
    MMX_GETREG(cpu_reg) = result;
    MMX_SETEXP(cpu_reg);
    CLOCK_CYCLES(1);

    return 0;
}

static int
opCVTTPS2PI_mm_xmm_a32(uint32_t fetchdat)
{
    SSE_REG  src;
    MMX_REG result;


    SSE_ENTER();
    MMX_ENTER();
    fetch_ea_32(fetchdat);
    SSE_GETSRC64();
    struct softfloat_status_t status = mxcsr_to_softfloat_status_word();
    result.sl[0] = f32_to_i32_round_to_zero(src.f[0], &status);
    result.sl[1] = f32_to_i32_round_to_zero(src.f[1], &status);
    if (softfloat_status_word_to_mxcsr(status))
        return 1;
    MMX_GETREG(cpu_reg) = result;
    MMX_SETEXP(cpu_reg);
    CLOCK_CYCLES(1);

    return 0;
}

static int
opCVTTSS2SI_l_xmm_a16(uint32_t fetchdat)
{
    SSE_ENTER();
    SSE_REG  src;
    fetch_ea_16(fetchdat);
    SSE_GETSRC32();
    struct softfloat_status_t status = mxcsr_to_softfloat_status_word();
    int32_t result = f32_to_i32_round_to_zero(src.f[0], &status);
    if (softfloat_status_word_to_mxcsr(status))
        return 1;
    setr32(cpu_reg, result);
    CLOCK_CYCLES(1);

    return 0;
}

static int
opCVTTSS2SI_l_xmm_a32(uint32_t fetchdat)
{
    SSE_ENTER();
    SSE_REG src;
    fetch_ea_32(fetchdat);
    SSE_GETSRC32();
    struct softfloat_status_t status = mxcsr_to_softfloat_status_word();
    int32_t result = f32_to_i32_round_to_zero(src.f[0], &status);
    if (softfloat_status_word_to_mxcsr(status))
        return 1;
    setr32(cpu_reg, result);
    CLOCK_CYCLES(1);

    return 0;
}

static int
opCVTPS2PI_mm_xmm_a16(uint32_t fetchdat)
{
    SSE_REG  src;
    MMX_REG result;


    SSE_ENTER();
    MMX_ENTER();
    fetch_ea_16(fetchdat);
    SSE_GETSRC64();
    struct softfloat_status_t status = mxcsr_to_softfloat_status_word();
    result.sl[0] = f32_to_i32_normal(src.f[0], &status);
    result.sl[1] = f32_to_i32_normal(src.f[1], &status);
    if (softfloat_status_word_to_mxcsr(status))
        return 1;
    MMX_GETREG(cpu_reg) = result;
    MMX_SETEXP(cpu_reg);
    CLOCK_CYCLES(1);

    return 0;
}

static int
opCVTPS2PI_mm_xmm_a32(uint32_t fetchdat)
{
    SSE_REG  src;
    MMX_REG result;


    SSE_ENTER();
    MMX_ENTER();
    fetch_ea_32(fetchdat);
    SSE_GETSRC64();
    struct softfloat_status_t status = mxcsr_to_softfloat_status_word();
    result.sl[0] = f32_to_i32_normal(src.f[0], &status);
    result.sl[1] = f32_to_i32_normal(src.f[1], &status);
    if (softfloat_status_word_to_mxcsr(status))
        return 1;
    MMX_GETREG(cpu_reg) = result;
    MMX_SETEXP(cpu_reg);
    CLOCK_CYCLES(1);

    return 0;
}

static int
opCVTSS2SI_l_xmm_a16(uint32_t fetchdat)
{
    SSE_ENTER();
    SSE_REG  src;
    int32_t result;
    fetch_ea_16(fetchdat);
    SSE_GETSRC32();
    struct softfloat_status_t status = mxcsr_to_softfloat_status_word();
    result = f32_to_i32_normal(src.f[0], &status);
    setr32(cpu_reg, result);
    if (softfloat_status_word_to_mxcsr(status))
        return 1;
    setr32(cpu_reg, result);

    return 0;
}

static int
opCVTSS2SI_l_xmm_a32(uint32_t fetchdat)
{
    SSE_ENTER();
    SSE_REG  src;
    int32_t result;
    fetch_ea_32(fetchdat);
    SSE_GETSRC32();
    struct softfloat_status_t status = mxcsr_to_softfloat_status_word();
    result = f32_to_i32_normal(src.f[0], &status);
    setr32(cpu_reg, result);
    if (softfloat_status_word_to_mxcsr(status))
        return 1;
    setr32(cpu_reg, result);

    return 0;
}
