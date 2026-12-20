// SDK functions Cubello links that the base project's game did not.
#include "guest_interrupt_context.h"
#include "hle_stubs.h"
#include "memory.h"

#include <dolphin/gx.h>

extern "C" void GX__DrawDone_8016eab0();  // hle/gx/gx_stubs.cpp

namespace {
constexpr uint32_t kTokenCallback = 0x802F8240u;     // set by GXSetDrawSyncCallback
constexpr uint32_t kDrawDoneCallback = 0x802F823Cu;  // set by GXSetDrawDoneCallback
uint16_t g_token = 0;

void Call(uint32_t callbackAddress, uint32_t argument) {
    uint32_t callback = 0;
    if (!Memory::TryRead32(callbackAddress, callback) || callback == 0) return;
    GuestInterruptCallbackContext context;
    context.get()->gpr[3] = argument;
    InvokeIndirectCpu(callback, context.get());
}
} // namespace

// GXSetDrawSync / GXReadDrawSync: the host takes each command as it is issued, so a token is
// reached at once.
extern "C" void GX__SetDrawSync_Cubello(uint32_t token) {
    g_token = static_cast<uint16_t>(token);
    Call(kTokenCallback, g_token);
}
PPC_NATIVE_OVERRIDE_VOID(800F3FE0, GX__SetDrawSync_Cubello, (uint32_t token), (token));

extern "C" uint32_t GX__ReadDrawSync_Cubello() { return g_token; }
PPC_NATIVE_OVERRIDE(800F4094, GX__ReadDrawSync_Cubello, uint32_t, (), ());

extern "C" void GX__SetDrawDone_Cubello() {
    GX__DrawDone_8016eab0();
    Call(kDrawDoneCallback, 0);
}
PPC_NATIVE_OVERRIDE_VOID(800F40A0, GX__SetDrawDone_Cubello, (), ());

// VIGetScanMode: interlaced, the mode the game picks without a progressive-scan setting.
extern "C" uint32_t VI__GetScanMode_Cubello() { return 0; }
PPC_NATIVE_OVERRIDE(800E6F48, VI__GetScanMode_Cubello, uint32_t, (), ());

// PADRead: no GameCube controllers. Gamepads reach the game as a Wii Remote (virtual_remote.cpp).
extern "C" uint32_t PAD__Read_Cubello(uint32_t statuses) {
    for (uint32_t i = 0; i < 4; ++i) {
        for (uint32_t offset = 0; offset < 12; ++offset) Memory::Write8(statuses + i * 12 + offset, 0);
        Memory::Write8(statuses + i * 12 + 10, 0xFF);  // PAD_ERR_NO_CONTROLLER
    }
    return 0;
}
PPC_NATIVE_OVERRIDE(800E9D74, PAD__Read_Cubello, uint32_t, (uint32_t statuses), (statuses));

extern "C" uint32_t PAD__Reset_Cubello(uint32_t) { return 1; }
PPC_NATIVE_OVERRIDE(800E9C6C, PAD__Reset_Cubello, uint32_t, (uint32_t mask), (mask));

// NANDGetAvailableArea / NANDGetFreeArea: what an almost empty console reports.
extern "C" int32_t NAND__GetAvailableArea_Cubello(uint32_t blocks, uint32_t inodes) {
    if (blocks != 0) Memory::Write32(blocks, 0x400);
    if (inodes != 0) Memory::Write32(inodes, 0x20);
    return 0;
}
PPC_NATIVE_OVERRIDE(80100838, NAND__GetAvailableArea_Cubello, int32_t, (uint32_t blocks, uint32_t inodes), (blocks, inodes));

extern "C" int32_t NAND__GetFreeArea_Cubello(uint32_t bytes, uint32_t inodes) {
    if (bytes != 0) Memory::Write32(bytes, 0x4000 * 2048);
    if (inodes != 0) Memory::Write32(inodes, 4000);
    return 0;
}
PPC_NATIVE_OVERRIDE(800FE3C8, NAND__GetFreeArea_Cubello, int32_t, (uint32_t bytes, uint32_t inodes), (bytes, inodes));

// NANDChangeDir: the game only ever changes to its own data folder, where relative paths already go.
extern "C" int32_t NAND__ChangeDir_Cubello(uint32_t) { return 0; }
PPC_NATIVE_OVERRIDE(800FFFF0, NAND__ChangeDir_Cubello, int32_t, (uint32_t path), (path));
