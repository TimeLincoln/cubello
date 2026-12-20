// Auto-generated GX fatal stubs for NSMBW SMNE01 rev 1 (tools/gen_gx_fatal_stubs.py)
#include "hle_stubs.h"
#include "runtime_log.h"

namespace {
[[noreturn]] void HaltGX(uint32_t addr, const char* name) {
    const char* symbol = name ? name : "<unknown GX symbol>";
    RT_LOGF(RT_TAG_GX,
            "unimplemented GX entry point: %s at guest address 0x%08X.\n"
            "[gx] This graphics call has no Aurora implementation bound to it yet, so the\n"
            "[gx] runtime cannot continue without silently dropping GPU state. Bind it in\n"
            "[gx] runtime/src/hle/gx/ and remove the stub from gx_fatal_stubs.cpp.\n",
            symbol, addr);
    std::fflush(stderr);
    char message[512]{};
    std::snprintf(message, sizeof(message),
                  "%s at guest address 0x%08X has no Aurora implementation bound to it, so the "
                  "runtime stopped rather than keep rendering with missing GPU state.",
                  symbol, addr);
    ShowRuntimeFatalPopup("the game called an unimplemented graphics function", message);
    std::abort();
}
} // namespace

// Every fatal stub is the same two statements with the address and the symbol
// name substituted, so the body comes from this macro. The registration is
// deliberately still spelled out per entry so the translator's runtime-native
// index sees the literal PPC_NATIVE_OVERRIDE_VOID invocation. Hiding it inside
// this macro would leave the index unable to associate an address with the stub.
#define GX_FATAL_STUB(addr, sym) \
    extern "C" void gx_stub_##addr(CpuContext* ctx) { (void)ctx; HaltGX(0x##addr, sym); }

GX_FATAL_STUB(800f0f10, "__GXDefaultTexRegionCallback_801c19f0") PPC_NATIVE_OVERRIDE_VOID(800f0f10, gx_stub_800f0f10, (CpuContext* ctx), (ctx));
GX_FATAL_STUB(800f1004, "__GXDefaultTlutRegionCallback_801c1ae0") PPC_NATIVE_OVERRIDE_VOID(800f1004, gx_stub_800f1004, (CpuContext* ctx), (ctx));
GX_FATAL_STUB(800f1028, "__GXShutdown_801c1b10") PPC_NATIVE_OVERRIDE_VOID(800f1028, gx_stub_800f1028, (CpuContext* ctx), (ctx));
GX_FATAL_STUB(800f20dc, "GXCPInterruptHandler_801c2b80") PPC_NATIVE_OVERRIDE_VOID(800f20dc, gx_stub_800f20dc, (CpuContext* ctx), (ctx));
GX_FATAL_STUB(800f2af8, "__GXCleanGPFifo_801c35c0") PPC_NATIVE_OVERRIDE_VOID(800f2af8, gx_stub_800f2af8, (CpuContext* ctx), (ctx));
GX_FATAL_STUB(800f2efc, "__GXSetVCD_801c3c40") PPC_NATIVE_OVERRIDE_VOID(800f2efc, gx_stub_800f2efc, (CpuContext* ctx), (ctx));
GX_FATAL_STUB(800f2fac, "__GXCalculateVLim_801c3cf0") PPC_NATIVE_OVERRIDE_VOID(800f2fac, gx_stub_800f2fac, (CpuContext* ctx), (ctx));
GX_FATAL_STUB(800f3624, "__GXSetVAT_801c4420") PPC_NATIVE_OVERRIDE_VOID(800f3624, gx_stub_800f3624, (CpuContext* ctx), (ctx));
GX_FATAL_STUB(800f3cc8, "__GXAbort_801c4b70") PPC_NATIVE_OVERRIDE_VOID(800f3cc8, gx_stub_800f3cc8, (CpuContext* ctx), (ctx));
GX_FATAL_STUB(800f48c4, "__GXSendFlushPrim_801c56c0") PPC_NATIVE_OVERRIDE_VOID(800f48c4, gx_stub_800f48c4, (CpuContext* ctx), (ctx));
GX_FATAL_STUB(800f4a9c, "__GXSetGenMode_801c58f0") PPC_NATIVE_OVERRIDE_VOID(800f4a9c, gx_stub_800f4a9c, (CpuContext* ctx), (ctx));
GX_FATAL_STUB(800f827c, "__GXSetProjection_801c97f0") PPC_NATIVE_OVERRIDE_VOID(800f827c, gx_stub_800f827c, (CpuContext* ctx), (ctx));
GX_FATAL_STUB(800f858c, "__GXSetViewport_801c9b40") PPC_NATIVE_OVERRIDE_VOID(800f858c, gx_stub_800f858c, (CpuContext* ctx), (ctx));
GX_FATAL_STUB(800f87e8, "__GXSetMatrixIndex_801c9d90") PPC_NATIVE_OVERRIDE_VOID(800f87e8, gx_stub_800f87e8, (CpuContext* ctx), (ctx));
GX_FATAL_STUB(800f8870, "GXSetGPMetric_801c9e20") PPC_NATIVE_OVERRIDE_VOID(800f8870, gx_stub_800f8870, (CpuContext* ctx), (ctx));
GX_FATAL_STUB(800f909c, "GXClearGPMetric_801ca640") PPC_NATIVE_OVERRIDE_VOID(800f909c, gx_stub_800f909c, (CpuContext* ctx), (ctx));
