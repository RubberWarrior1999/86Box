/* All SSE1 handlers take the same operands at both operand sizes. */
#define SSE_OP(opcode, a16, a32) [opcode] = a16, [0x100 | opcode] = a16, [0x200 | opcode] = a32, [0x300 | opcode] = a32
const OpFn OP_TABLE(sse_0f)[1024] = {
    SSE_OP(0x10, opMOVUPS_q_xmm_a16, opMOVUPS_q_xmm_a32),
    SSE_OP(0x11, opMOVUPS_xmm_q_a16, opMOVUPS_xmm_q_a32),
    SSE_OP(0x12, opMOVLPS_f_xmm_MOVHLPS_xmm_xmm_a16, opMOVLPS_f_xmm_MOVHLPS_xmm_xmm_a32),
    SSE_OP(0x13, opMOVLPS_xmm_f_a16, opMOVLPS_xmm_f_a32),
    SSE_OP(0x14, opUNPCKLPS_f_xmm_a16, opUNPCKLPS_f_xmm_a32),
    SSE_OP(0x15, opUNPCKHPS_f_xmm_a16, opUNPCKHPS_f_xmm_a32),
    SSE_OP(0x16, opMOVHPS_f_xmm_MOVLHPS_xmm_xmm_a16, opMOVHPS_f_xmm_MOVLHPS_xmm_xmm_a32),
    SSE_OP(0x17, opMOVHPS_xmm_f_a16, opMOVHPS_xmm_f_a32),
    SSE_OP(0x18, opSsePrefetch_a16, opSsePrefetch_a32),
    SSE_OP(0x28, opMOVAPS_q_xmm_a16, opMOVAPS_q_xmm_a32),
    SSE_OP(0x29, opMOVAPS_xmm_q_a16, opMOVAPS_xmm_q_a32),
    SSE_OP(0x2a, opCVTPI2PS_xmm_mm_a16, opCVTPI2PS_xmm_mm_a32),
    SSE_OP(0x2b, opMOVNTPS_xmm_q_a16, opMOVNTPS_xmm_q_a32),
    SSE_OP(0x2c, opCVTTPS2PI_mm_xmm_a16, opCVTTPS2PI_mm_xmm_a32),
    SSE_OP(0x2d, opCVTPS2PI_mm_xmm_a16, opCVTPS2PI_mm_xmm_a32),
    SSE_OP(0x2e, opUCOMISS_xmm_xmm_a16, opUCOMISS_xmm_xmm_a32),
    SSE_OP(0x2f, opCOMISS_xmm_xmm_a16, opCOMISS_xmm_xmm_a32),
    SSE_OP(0x50, opMOVMSKPS_l_xmm_a16, opMOVMSKPS_l_xmm_a32),
    SSE_OP(0x51, opSQRTPS_xmm_xmm_a16, opSQRTPS_xmm_xmm_a32),
    SSE_OP(0x52, opRSQRTPS_xmm_xmm_a16, opRSQRTPS_xmm_xmm_a32),
    SSE_OP(0x53, opRCPPS_xmm_xmm_a16, opRCPPS_xmm_xmm_a32),
    SSE_OP(0x54, opANDPS_q_xmm_a16, opANDPS_q_xmm_a32),
    SSE_OP(0x55, opANDNPS_q_xmm_a16, opANDNPS_q_xmm_a32),
    SSE_OP(0x56, opORPS_q_xmm_a16, opORPS_q_xmm_a32),
    SSE_OP(0x57, opXORPS_q_xmm_a16, opXORPS_q_xmm_a32),
    SSE_OP(0x58, opADDPS_xmm_xmm_a16, opADDPS_xmm_xmm_a32),
    SSE_OP(0x59, opMULPS_xmm_xmm_a16, opMULPS_xmm_xmm_a32),
    SSE_OP(0x5c, opSUBPS_xmm_xmm_a16, opSUBPS_xmm_xmm_a32),
    SSE_OP(0x5d, opMINPS_xmm_xmm_a16, opMINPS_xmm_xmm_a32),
    SSE_OP(0x5e, opDIVPS_xmm_xmm_a16, opDIVPS_xmm_xmm_a32),
    SSE_OP(0x5f, opMAXPS_xmm_xmm_a16, opMAXPS_xmm_xmm_a32),
    SSE_OP(0x70, opPSHUFW_mm_mm_a16, opPSHUFW_mm_mm_a32),
    SSE_OP(0xc2, opCMPPS_xmm_xmm_a16, opCMPPS_xmm_xmm_a32),
    SSE_OP(0xc4, opPINSRW_xmm_w_a16, opPINSRW_xmm_w_a32),
    SSE_OP(0xc5, opPEXTRW_xmm_w_a16, opPEXTRW_xmm_w_a32),
    SSE_OP(0xc6, opSHUFPS_xmm_w_a16, opSHUFPS_xmm_w_a32),
    SSE_OP(0xd7, opPMOVMSKB_l_xmm_a16, opPMOVMSKB_l_xmm_a32),
    SSE_OP(0xda, opPMINUB_a16, opPMINUB_a32),
    SSE_OP(0xde, opPMAXUB_a16, opPMAXUB_a32),
    SSE_OP(0xe0, opPAVGB_a16, opPAVGB_a32),
    SSE_OP(0xe3, opPAVGW_a16, opPAVGW_a32),
    SSE_OP(0xe4, opPMULHUW_a16, opPMULHUW_a32),
    SSE_OP(0xe7, opMOVNTQ_q_mm_a16, opMOVNTQ_q_mm_a32),
    SSE_OP(0xea, opPMINSW_a16, opPMINSW_a32),
    SSE_OP(0xee, opPMAXSW_a16, opPMAXSW_a32),
    SSE_OP(0xf6, opPSADBW_a16, opPSADBW_a32),
    SSE_OP(0xf7, opMASKMOVQ_l_mm_a16, opMASKMOVQ_l_mm_a32),
};

const OpFn OP_TABLE(sse_f3_0f)[1024] = {
    SSE_OP(0x10, opMOVSS_f_xmm_a16, opMOVSS_f_xmm_a32),
    SSE_OP(0x11, opMOVSS_xmm_f_a16, opMOVSS_xmm_f_a32),
    SSE_OP(0x2a, opCVTSI2SS_xmm_l_a16, opCVTSI2SS_xmm_l_a32),
    SSE_OP(0x2c, opCVTTSS2SI_l_xmm_a16, opCVTTSS2SI_l_xmm_a32),
    SSE_OP(0x2d, opCVTSS2SI_l_xmm_a16, opCVTSS2SI_l_xmm_a32),
    SSE_OP(0x51, opSQRTSS_xmm_xmm_a16, opSQRTSS_xmm_xmm_a32),
    SSE_OP(0x52, opRSQRTSS_xmm_xmm_a16, opRSQRTSS_xmm_xmm_a32),
    SSE_OP(0x53, opRCPSS_xmm_xmm_a16, opRCPSS_xmm_xmm_a32),
    SSE_OP(0x58, opADDSS_xmm_xmm_a16, opADDSS_xmm_xmm_a32),
    SSE_OP(0x59, opMULSS_xmm_xmm_a16, opMULSS_xmm_xmm_a32),
    SSE_OP(0x5c, opSUBSS_xmm_xmm_a16, opSUBSS_xmm_xmm_a32),
    SSE_OP(0x5d, opMINSS_xmm_xmm_a16, opMINSS_xmm_xmm_a32),
    SSE_OP(0x5e, opDIVSS_xmm_xmm_a16, opDIVSS_xmm_xmm_a32),
    SSE_OP(0x5f, opMAXSS_xmm_xmm_a16, opMAXSS_xmm_xmm_a32),
    SSE_OP(0xc2, opCMPSS_xmm_xmm_a16, opCMPSS_xmm_xmm_a32),
};
#undef SSE_OP

static uint8_t sse_repeat_prefix;

static int
opSseUndefined(uint32_t fetchdat)
{
    return ILLEGAL(fetchdat);
}

const OpFn OP_TABLE(sse_undefined) = opSseUndefined;
