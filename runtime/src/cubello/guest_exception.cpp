// The game's own exception runtime (CodeWarrior's ExPPC_*) runs translated: it walks the saved
// guest stack frames, runs the destructors and picks the catch block. Only its last step, the jump
// into the catching function, needs the host: the host frames in between have to go as well.
#include "guest_exception.h"

#include "hle_stubs.h"
#include "memory.h"

namespace {
struct GuestLanding {
    uint32_t context;   // ThrowContext*
    uint32_t toc;
    uint32_t pc;
    uint32_t callerSp;  // r1 on entry to the catching function: its frame's back chain
};

// What ExPPC_LongJump does before it jumps.
void RestoreRegisters(CpuContext* ctx, const GuestLanding& landing) {
    const uint32_t saved = landing.context;  // ThrowContext: FPRs at 0, GPRs at 0x200
    ctx->cr = Memory::Read32(saved + 0x280);
    for (uint32_t i = 14; i < 32; ++i) {
        ctx->fpr[i].raw = (uint64_t(Memory::Read32(saved + i * 16)) << 32) | Memory::Read32(saved + i * 16 + 4);
    }
    for (uint32_t i = 13; i < 32; ++i) ctx->gpr[i] = Memory::Read32(saved + 0x200 + i * 4);
    ctx->gpr[2] = landing.toc;
    ctx->gpr[1] = Memory::Read32(saved + 0x28C);  // the throw's own frame: the exception object is above it
    ctx->gpr[3] = landing.callerSp;
    ctx->lr = landing.pc;
    Memory::Write32(ctx->gpr[1], landing.callerSp);
}
} // namespace

extern "C" void ExPPC_LongJump_Cubello(uint32_t context, uint32_t toc, uint32_t pc) {
    const uint32_t frame = Memory::Read32(context + 0x284);
    throw GuestLanding{context, toc, pc, Memory::Read32(frame)};
}
PPC_NATIVE_OVERRIDE_VOID(8016278C, ExPPC_LongJump_Cubello, (uint32_t context, uint32_t toc, uint32_t pc),
                         (context, toc, pc));

void RunWithGuestCatches(CpuContext* ctx, void (*body)(CpuContext*), const GuestCatchLanding* landings,
                         uint32_t count) {
    const uint32_t callerSp = ctx->gpr[1];
    for (;;) {
        try {
            body(ctx);
            return;
        } catch (const GuestLanding& landing) {
            if (landing.callerSp != callerSp) throw;
            body = nullptr;
            for (uint32_t i = 0; i < count; ++i) {
                if (landings[i].address == landing.pc) body = landings[i].entry;
            }
            if (body == nullptr) throw;
            RestoreRegisters(ctx, landing);
        }
    }
}
