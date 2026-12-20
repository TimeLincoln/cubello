#if defined(__linux__)
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#elif defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include "aurora_events.h"
#include "memory.h"
#include "hle/audio/ax_dsp.h"
#include "hle_stubs.h"
#include "ppc_runtime.h"
#include "runtime_log.h"
#include "system_bridge.h"

#include <cstdlib>
#include <cstdio>
#include <cstdint>
#include <string>
#include <chrono>
#include <thread>

namespace {

static std::string ReadGuestStringSafe(uint32_t addr)
{
    if (addr == 0) {
        return "";
    }
    std::string out;
    out.reserve(64);
    try {
        for (size_t i = 0; i < 512; ++i) {
            uint8_t b = Memory::Read8(addr + static_cast<uint32_t>(i));
            if (b == 0) break;
            out.push_back(static_cast<char>(b));
        }
    } catch (const Memory::AccessViolation&) {
        out = "<invalid_guest_ptr>";
    }
    return out;
}

} // namespace

// 0x801A9BA0 -> PPCHalt
extern "C" void PPCHalt_8012E5A4()
{
    // A halt is never a clean shutdown: the guest reaches it after OSPanic or an
    // unrecoverable OS error. Report it like every other fatal path so the run
    // folder gets the same artifact set, and exit non-zero.
    RT_LOGF(RT_TAG_OS, "PPCHalt called, exiting process\n");
    std::fflush(stderr);
    RuntimeCrash::WriteCrashArtifacts("halt", "The guest executed PPCHalt.");
    SetRuntimeExitCode(EXIT_FAILURE);
    ShowRuntimeFatalPopup("the guest operating system halted the console",
                          "Mario Kart Wii executed PPCHalt, which the console only reaches after an "
                          "unrecoverable error.");
    MarkFatalErrorReported();
    std::exit(EXIT_FAILURE);
}

PPC_NATIVE_OVERRIDE_VOID(800CCAB8, PPCHalt_8012E5A4, (), ());

// 0x801AD4E0 -> OS::Panic
extern "C" void OS__Panic_801A2660_Cpu(CpuContext* ctx)
{
    const uint32_t file_ptr = ctx ? ctx->gpr[3] : 0;
    const int line = ctx ? static_cast<int>(ctx->gpr[4]) : 0;
    const uint32_t fmt_ptr = ctx ? ctx->gpr[5] : 0;

    const std::string file = ReadGuestStringSafe(file_ptr);
    const std::string fmt = ReadGuestStringSafe(fmt_ptr);

    std::fprintf(stderr, "\n\n");
    std::fprintf(stderr, "========================================\n");
    RT_LOGF(RT_TAG_OS, "OS::Panic called!\n");
    std::fprintf(stderr, "========================================\n");
    RT_LOGF(RT_TAG_OS, "Location: %s:%d\n", file.empty() ? "<null>" : file.c_str(), line);
    if (!fmt.empty()) {
        RT_LOGF(RT_TAG_OS, "Message: %s\n", fmt.c_str());
    }
    std::fprintf(stderr, "========================================\n");
    std::fflush(stderr);
    
    RT_LOGF(RT_TAG_OS, "Dumping CPU state...\n");
    std::fflush(stderr);
    
    
    RT_LOGF(RT_TAG_OS, "CPU registers:\n");
    if (ctx) {
        std::fprintf(stderr, "  PC: 0x%08X  LR: 0x%08X  CTR: 0x%08X\n", ctx->pc, ctx->lr, ctx->ctr);
        std::fprintf(stderr, "  r1: 0x%08X  r2: 0x%08X  r13: 0x%08X\n", ctx->gpr[1], ctx->gpr[2], ctx->gpr[13]);
        std::fprintf(stderr, "  r3: 0x%08X  r4: 0x%08X  r5: 0x%08X\n", ctx->gpr[3], ctx->gpr[4], ctx->gpr[5]);
    } else {
        std::fprintf(stderr, "  (CPU context is NULL)\n");
    }
    
    std::fprintf(stderr, "========================================\n");
    RT_LOGF(RT_TAG_OS, "Flushing output and exiting...\n");
    std::fflush(stderr);
    std::fflush(stdout);

    std::string details = "Mario Kart Wii reported an OS panic";
    if (!file.empty()) {
        details += " at ";
        details += file;
        details += ":";
        details += std::to_string(line);
    }
    if (!fmt.empty()) {
        details += "\n\n";
        details += fmt;
    }
    RuntimeCrash::WriteCrashArtifacts("panic", details);
    SetRuntimeExitCode(EXIT_FAILURE);
    ShowRuntimeFatalPopup("the guest operating system reported a panic", details);
    MarkFatalErrorReported();

    // Give extra time for output to flush with PowerShell redirection
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    std::exit(EXIT_FAILURE);
}

PPC_NATIVE_OVERRIDE_VOID(800CFEE0, OS__Panic_801A2660_Cpu, (CpuContext* ctx), (ctx));

// 0x801B3CC0 -> OSResetSystem
void ReleaseProcessTranscript();  // main.cpp

extern "C" uint32_t OSResetSystem()
{
    RT_LOGF(RT_TAG_OS, "OSResetSystem: simulating console reset\n");
    std::fflush(stderr);
    // The AX mix worker holds resolved host pointers into the guest regions;
    // it must be stopped before those mappings are torn down.
    AxDspHle::ShutdownMixWorker();
    Memory::Reset();
    SetRuntimeExitCode(0);
    std::exit(EXIT_SUCCESS);
    return 0; // unreachable, but keeps the signature consistent with callers
}

PPC_NATIVE_OVERRIDE(800D5984, OSResetSystem, uint32_t, (), ());

// The HOME menu's "Wii Menu" and the power button leave the game the way closing the window does:
// this is a guest fiber, where a normal exit would tear the runtime down under itself.
extern "C" void OS__ReturnToMenu_Cubello() { ExitForAuroraWindowClose(); }
PPC_NATIVE_OVERRIDE_VOID(800D571C, OS__ReturnToMenu_Cubello, (), ());
extern "C" void OS__ShutdownSystem_Cubello() { ExitForAuroraWindowClose(); }
PPC_NATIVE_OVERRIDE_VOID(800D542C, OS__ShutdownSystem_Cubello, (), ());

// The HOME menu's "Reset" starts the program again in place.
extern "C" void OS__Restart_Cubello(uint32_t) {
#if defined(__linux__) && !defined(__ANDROID__)
    static char program[4096];
    if (::readlink("/proc/self/exe", program, sizeof(program) - 1) > 0) {
        settings_overlay::ReleaseControllers();
        WindowPlacementPersistence::Flush(true);
        ReleaseProcessTranscript();  // gives stdout and stderr back
        for (int fd = 3; fd < 1024; ++fd) ::fcntl(fd, F_SETFD, FD_CLOEXEC);
        sigset_t none;
        sigemptyset(&none);
        ::pthread_sigmask(SIG_SETMASK, &none, nullptr);
        char* argv[] = {program, nullptr};
        ::execv(program, argv);
    }
#elif defined(_WIN32)
    settings_overlay::ReleaseControllers();
    WindowPlacementPersistence::Flush(true);
    static wchar_t program[32768];
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (::GetModuleFileNameW(nullptr, program, 32768) != 0 &&
        ::CreateProcessW(program, nullptr, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process)) {
        ::CloseHandle(process.hThread);
        ::CloseHandle(process.hProcess);
    }
#endif
    ExitForAuroraWindowClose();
}
PPC_NATIVE_OVERRIDE_VOID(800D5548, OS__Restart_Cubello, (uint32_t code), (code));

// 0x801B89E0 -> exit(int status)
extern "C" uint32_t Exit_801AE58C(int status)
{
    RT_LOGF(RT_TAG_OS, "exit(status=%d) called via 0x800DAEA8\n", status);
    std::fflush(stderr);
    if (status != 0) {
        const std::string details =
            "Cubello called exit(" + std::to_string(status) + ").";
        RuntimeCrash::WriteCrashArtifacts("exit", details);
        ShowRuntimeFatalPopup("the game exited with an error status", details);
        MarkFatalErrorReported();
    }
    SetRuntimeExitCode(status);
    std::exit(status);
    return static_cast<uint32_t>(status);
}

PPC_NATIVE_OVERRIDE(800DAEA8, Exit_801AE58C, uint32_t, (int status), (status));
