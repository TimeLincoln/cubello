#pragma once
// C++ exceptions inside the translated game (runtime/src/cubello/guest_exception.cpp).
#include <cstdint>

struct CpuContext;

struct GuestCatchLanding {
    uint32_t address;
    void (*entry)(CpuContext*);
};

// Runs a function that owns catch blocks. When the guest's exception runtime lands in one of
// them for this activation, execution goes on there; the landing then returns as the function would.
void RunWithGuestCatches(CpuContext* ctx, void (*body)(CpuContext*), const GuestCatchLanding* landings,
                         uint32_t count);
