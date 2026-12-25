/* SSE1 handlers adapted from PCBox 6.0 (GPL-2.0-or-later). */

static int
opUCOMISS_xmm_xmm_a16(uint32_t fetchdat)
{

    SSE_ENTER();

    flags_rebuild();
    fetch_ea_16(fetchdat);
    SSE_REG src;
    struct softfloat_status_t status = mxcsr_to_softfloat_status_word();
    SSE_GETSRC32();
    int relation = f32_compare_quiet(sse_state.xmm[cpu_reg].f[0], src.f[0], &status);
    if (softfloat_status_word_to_mxcsr(status))
        return 1;
    cpu_state.flags &= ~(V_FLAG | A_FLAG | N_FLAG | Z_FLAG | P_FLAG | C_FLAG);
    FPU_write_eflags_fpu_compare(relation);
    flags_extract();
    return 0;
}

static int
opUCOMISS_xmm_xmm_a32(uint32_t fetchdat)
{

    SSE_ENTER();

    flags_rebuild();
    fetch_ea_32(fetchdat);
    SSE_REG src;
    struct softfloat_status_t status = mxcsr_to_softfloat_status_word();
    SSE_GETSRC32();
    int relation = f32_compare_quiet(sse_state.xmm[cpu_reg].f[0], src.f[0], &status);
    if (softfloat_status_word_to_mxcsr(status))
        return 1;
    cpu_state.flags &= ~(V_FLAG | A_FLAG | N_FLAG | Z_FLAG | P_FLAG | C_FLAG);
    FPU_write_eflags_fpu_compare(relation);
    flags_extract();
    return 0;
}

static int
opCOMISS_xmm_xmm_a16(uint32_t fetchdat)
{

    SSE_ENTER();

    flags_rebuild();
    fetch_ea_16(fetchdat);
    SSE_REG src;
    struct softfloat_status_t status = mxcsr_to_softfloat_status_word();
    SSE_GETSRC32();
    int relation = f32_compare_normal(sse_state.xmm[cpu_reg].f[0], src.f[0], &status);
    if (softfloat_status_word_to_mxcsr(status))
        return 1;
    cpu_state.flags &= ~(V_FLAG | A_FLAG | N_FLAG | Z_FLAG | P_FLAG | C_FLAG);
    FPU_write_eflags_fpu_compare(relation);
    flags_extract();
    return 0;
}

static int
opCOMISS_xmm_xmm_a32(uint32_t fetchdat)
{

    SSE_ENTER();

    flags_rebuild();
    fetch_ea_32(fetchdat);
    SSE_REG src;
    struct softfloat_status_t status = mxcsr_to_softfloat_status_word();
    SSE_GETSRC32();
    int relation = f32_compare_normal(sse_state.xmm[cpu_reg].f[0], src.f[0], &status);
    if (softfloat_status_word_to_mxcsr(status))
        return 1;
    cpu_state.flags &= ~(V_FLAG | A_FLAG | N_FLAG | Z_FLAG | P_FLAG | C_FLAG);
    FPU_write_eflags_fpu_compare(relation);
    flags_extract();
    return 0;
}
