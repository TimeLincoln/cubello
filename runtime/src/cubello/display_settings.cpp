// The picture's shape and the internal resolution. Cubello draws a 4:3 or a 16:9 view, chosen from
// SCGetAspectRatio at boot; wider screens show the 16:9 picture with bars.
#include "display_settings.h"

#include "aurora_events.h"
#include "runtime_log.h"

#include <dolphin/gx/GXAurora.h>
#include <dolphin/vi.h>

#include <algorithm>
#include <mutex>

namespace DisplaySettings {
namespace {
std::mutex g_mutex;
Settings g_current, g_pending;
bool g_hasPending = false, g_wide = true, g_dirty = true;
uint32_t g_width = 0, g_height = 0;
} // namespace

float LinesForScale(float scale) { return scale > 0.0f ? 480.0f * scale : 0.0f; }

void Initialize(const Settings& settings) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_current = settings;
    g_wide = settings.aspect != kAspect4x3;
    g_dirty = true;
}

void Request(const Settings& settings) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_pending = settings;
    g_hasPending = true;
}

void OnFrameBoundary(uint32_t width, uint32_t height) {
    Settings settings;
    bool wide;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_hasPending) {
            g_current = g_pending;
            g_hasPending = false;
            g_dirty = true;
        }
        if (width != 0 && height != 0 && (width != g_width || height != g_height)) {
            g_width = width;
            g_height = height;
            g_dirty = g_dirty || g_current.renderScale <= 0.0f;
        }
        if (!g_dirty) return;
        g_dirty = false;
        settings = g_current;
        wide = g_wide;
        width = g_width;
        height = g_height;
    }
    if (wide) {
        VIUnlockAspectRatio();
        AuroraSetViewportPolicy(AURORA_VIEWPORT_16_9);
    } else {
        AuroraSetViewportPolicy(AURORA_VIEWPORT_FIT);
        VILockAspectRatio(4, 3);
    }
    float lines = LinesForScale(settings.renderScale);
    if (lines <= 0.0f && width != 0 && height != 0) {
        lines = std::min(static_cast<float>(height), static_cast<float>(width) / (wide ? 16.0f / 9.0f : 4.0f / 3.0f));
    }
    VISetFrameBufferLines(lines);
    RT_LOGF(RT_TAG_VI, "display: %s, %.0f lines, surface %ux%u\n", wide ? "16:9" : "4:3", lines, width, height);
}

Settings Current() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_current;
}
Settings Latest() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_hasPending ? g_pending : g_current;
}
bool GameWidescreen() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_wide;
}
bool SurfaceWide() { return false; }

} // namespace DisplaySettings

void AssertMkwOffscreenScreenBypass() {}
void UpdateMkwDynamicAspectSurface(uint32_t, uint32_t) {}
void SetMkwForceAspect169(bool) {}
bool MkwForceAspect169Requested() { return false; }
void ConfigureMkwDynamicAspect(bool, bool, uint32_t, uint32_t) {}
