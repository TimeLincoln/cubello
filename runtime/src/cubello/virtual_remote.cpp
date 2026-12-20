// The Wii Remote Cubello plays with, made from a mouse and keyboard or a gamepad.
//
//   pointer   mouse; on a gamepad the gyro, or the left stick
//   A         left mouse button, Space; south button, right trigger
//   B         right mouse button, Left Shift; east button, left trigger
//   D-pad     arrow keys or WASD; D-pad
//   + / -     Enter / Backspace; Start / Back
//   1 / 2     the 1 and 2 keys; west / north button
//   HOME      Escape, H; Guide
//   recentre  middle mouse button is A+B; right stick click recentres the gyro
//
// Whatever moved last drives the pointer. The gyro is integrated from angular velocity, so it works
// on any controller SDL reports a gyro for.
#include "virtual_remote.h"

#include "input_bindings.h"
#include "runtime_log.h"

#include <SDL3/SDL.h>
#include <aurora/aurora.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

namespace VirtualRemote {
namespace {
enum : uint32_t {
    kLeft = 0x0001, kRight = 0x0002, kDown = 0x0004, kUp = 0x0008, kPlus = 0x0010,
    kTwo = 0x0100, kOne = 0x0200, kB = 0x0400, kA = 0x0800, kMinus = 0x1000, kHome = 0x8000,
};
constexpr float kGyroFullTurn = 0.45f;   // radians of turn from the centre to the screen's edge
constexpr float kGyroDeadZone = 0.015f;  // rad/s taken as resting noise
constexpr float kStickSpeed = 1.6f;      // half-screens per second at full tilt
constexpr float kStickDeadZone = 0.18f;

std::mutex g_mutex;
float g_x = 0.0f, g_y = 0.0f;  // -1..1 across the picture, +y down
float g_mouseX = -1.0f, g_mouseY = -1.0f;
uint64_t g_lastNs = 0;
SDL_JoystickID g_gyroFor = 0;
bool g_announced = false;

// The 16:9 (or 4:3) picture inside the window, so the pointer lands where the mouse is.
void MouseToPicture(SDL_Window* window, float mx, float my) {
    int w = 0, h = 0;
    SDL_GetWindowSize(window, &w, &h);
    if (w <= 0 || h <= 0) return;
    const float aspect = 16.0f / 9.0f;
    const float pw = std::min(static_cast<float>(w), h * aspect), ph = pw / aspect;
    g_x = (mx - w * 0.5f) / (pw * 0.5f);
    g_y = (my - h * 0.5f) / (ph * 0.5f);
}

uint32_t ReadMouseAndKeys() {
    uint32_t hold = 0;
    if (SDL_Window* window = SDL_GetMouseFocus()) {
        float mx = 0.0f, my = 0.0f;
        const SDL_MouseButtonFlags buttons = SDL_GetMouseState(&mx, &my);
        if (mx != g_mouseX || my != g_mouseY) {
            const bool moved = g_mouseX >= 0.0f;  // where it rests at the start does not count
            g_mouseX = mx;
            g_mouseY = my;
            if (moved) MouseToPicture(window, mx, my);
        }
        if (buttons & SDL_BUTTON_LMASK) hold |= kA;
        if (buttons & SDL_BUTTON_RMASK) hold |= kB;
        if (buttons & SDL_BUTTON_MMASK) hold |= kA | kB;
    }
    if (SDL_GetKeyboardFocus() != nullptr) {
        int count = 0;
        const bool* keys = SDL_GetKeyboardState(&count);
        const auto down = [&](SDL_Scancode code) { return keys != nullptr && code < count && keys[code]; };
        if (down(SDL_SCANCODE_SPACE)) hold |= kA;
        if (down(SDL_SCANCODE_LSHIFT)) hold |= kB;
        if (down(SDL_SCANCODE_LEFT) || down(SDL_SCANCODE_A)) hold |= kLeft;
        if (down(SDL_SCANCODE_RIGHT) || down(SDL_SCANCODE_D)) hold |= kRight;
        if (down(SDL_SCANCODE_UP) || down(SDL_SCANCODE_W)) hold |= kUp;
        if (down(SDL_SCANCODE_DOWN) || down(SDL_SCANCODE_S)) hold |= kDown;
        if (down(SDL_SCANCODE_RETURN)) hold |= kPlus;
        if (down(SDL_SCANCODE_BACKSPACE)) hold |= kMinus;
        if (down(SDL_SCANCODE_1)) hold |= kOne;
        if (down(SDL_SCANCODE_2)) hold |= kTwo;
        if (down(SDL_SCANCODE_H) || down(SDL_SCANCODE_ESCAPE)) hold |= kHome;
    }
    return hold;
}

uint32_t ReadGamepad(SDL_Gamepad* pad, float dt) {
    uint32_t hold = 0;
    const auto button = [&](SDL_GamepadButton b) { return SDL_GetGamepadButton(pad, b); };
    const auto axis = [&](SDL_GamepadAxis a) { return SDL_GetGamepadAxis(pad, a) / 32767.0f; };
    if (button(SDL_GAMEPAD_BUTTON_SOUTH) || axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 0.4f) hold |= kA;
    if (button(SDL_GAMEPAD_BUTTON_EAST) || axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 0.4f) hold |= kB;
    if (button(SDL_GAMEPAD_BUTTON_WEST)) hold |= kOne;
    if (button(SDL_GAMEPAD_BUTTON_NORTH)) hold |= kTwo;
    if (button(SDL_GAMEPAD_BUTTON_DPAD_LEFT)) hold |= kLeft;
    if (button(SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) hold |= kRight;
    if (button(SDL_GAMEPAD_BUTTON_DPAD_UP)) hold |= kUp;
    if (button(SDL_GAMEPAD_BUTTON_DPAD_DOWN)) hold |= kDown;
    if (button(SDL_GAMEPAD_BUTTON_START)) hold |= kPlus;
    if (button(SDL_GAMEPAD_BUTTON_BACK)) hold |= kMinus;
    if (button(SDL_GAMEPAD_BUTTON_GUIDE)) hold |= kHome;

    const SDL_JoystickID id = SDL_GetGamepadID(pad);
    if (SDL_GamepadHasSensor(pad, SDL_SENSOR_GYRO)) {
        if (g_gyroFor != id && SDL_SetGamepadSensorEnabled(pad, SDL_SENSOR_GYRO, true)) {
            g_gyroFor = id;
            RT_LOGF(RT_TAG_RUNTIME, "gyro pointer: %s\n", SDL_GetGamepadName(pad));
        }
        float rate[3] = {};  // rad/s: pitch up +x, turn left +y
        if (SDL_GetGamepadSensorData(pad, SDL_SENSOR_GYRO, rate, 3)) {
            if (std::fabs(rate[1]) > kGyroDeadZone) g_x -= rate[1] * dt / kGyroFullTurn;
            if (std::fabs(rate[0]) > kGyroDeadZone) g_y -= rate[0] * dt / kGyroFullTurn * (16.0f / 9.0f);
        }
        if (button(SDL_GAMEPAD_BUTTON_RIGHT_STICK)) g_x = g_y = 0.0f;
    }
    const float sx = axis(SDL_GAMEPAD_AXIS_LEFTX), sy = axis(SDL_GAMEPAD_AXIS_LEFTY);
    const float length = std::sqrt(sx * sx + sy * sy);
    if (length > kStickDeadZone) {
        const float speed = kStickSpeed * (std::min(length, 1.0f) - kStickDeadZone) / (1.0f - kStickDeadZone) / length;
        g_x += sx * speed * dt;
        g_y += sy * speed * dt * (16.0f / 9.0f);
    }
    return hold;
}

// CUBELLO_INPUT="ms:x,y,buttons[;...]": scripted input for tests. From each time on, the pointer is
// at x,y (-1..1) and the WPAD buttons (hex) are held.
bool Scripted(uint32_t& hold) {
    struct Step { uint64_t ms; float x, y; unsigned buttons; };
    static const std::vector<Step> steps = [] {
        std::vector<Step> out;
        const char* text = std::getenv("CUBELLO_INPUT");
        std::stringstream in(text != nullptr ? text : "");
        for (std::string part; std::getline(in, part, ';');) {
            unsigned long long ms = 0;
            Step step{};
            if (std::sscanf(part.c_str(), "%llu:%f,%f,%x", &ms, &step.x, &step.y, &step.buttons) == 4) {
                step.ms = ms;
                out.push_back(step);
            }
        }
        return out;
    }();
    if (steps.empty()) return false;
    static const uint64_t start = SDL_GetTicks();
    const uint64_t now = SDL_GetTicks() - start;
    hold = 0;
    for (const Step& step : steps) {
        if (now < step.ms) break;
        g_x = step.x;
        g_y = step.y;
        hold = step.buttons;
    }
    return true;
}

// CUBELLO_TEST_PAD=1: a made-up gamepad with a gyro for tests. From 8 s on it turns right and up for
// half a second, then taps the south button.
void TestPad() {
    static SDL_Joystick* stick = nullptr;
    static uint64_t start = 0;
    if (std::getenv("CUBELLO_TEST_PAD") == nullptr) return;
    if (start == 0) {
        start = SDL_GetTicks();
        static const SDL_VirtualJoystickSensorDesc gyro{SDL_SENSOR_GYRO, 250.0f};
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        desc.name = "Cubello test pad";
        desc.nsensors = 1;
        desc.sensors = &gyro;
        stick = SDL_OpenJoystick(SDL_AttachVirtualJoystick(&desc));
    }
    if (stick == nullptr) return;
    const uint64_t now = SDL_GetTicks() - start;
    const bool turning = now > 8000 && now < 8500;
    const float rate[3] = {turning ? 0.2f : 0.0f, turning ? -0.4f : 0.0f, 0.0f};
    SDL_SendJoystickVirtualSensorData(stick, SDL_SENSOR_GYRO, SDL_GetTicksNS(), rate, 3);
    SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_SOUTH, (now > 3000 && now < 3200) || (now > 10000 && now < 10200));
    static uint64_t logged = 0;
    if (now / 1000 != logged) {
        logged = now / 1000;
        RT_LOGF(RT_TAG_RUNTIME, "test pad: %llu s pointer %.2f %.2f\n", static_cast<unsigned long long>(logged), g_x, g_y);
    }
}
} // namespace

bool Present(uint32_t chan) { return chan == 0; }
bool ControllerMotion() { return false; }
void SetTouchState(uint32_t, bool, float) {}
void ReloadRemoteBindings() {}

bool Sample(uint32_t chan, WiiRemoteInput::KpadSample& sample) {
    if (chan != 0) return false;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_announced) {
        g_announced = true;
        RT_LOGF(RT_TAG_RUNTIME, "player 1: mouse, keyboard or gamepad as a Wii Remote\n");
    }
    const uint64_t now = SDL_GetTicksNS();
    const float dt = g_lastNs == 0 ? 0.0f : std::min((now - g_lastNs) * 1e-9f, 0.1f);
    g_lastNs = now;

    TestPad();
    uint32_t hold = ReadMouseAndKeys();
    int count = 0;
    if (SDL_JoystickID* ids = SDL_GetGamepads(&count)) {
        for (int i = 0; i < count; ++i) {
            SDL_Gamepad* pad = SDL_GetGamepadFromID(ids[i]);
            if (pad != nullptr) hold |= ReadGamepad(pad, dt);
        }
        SDL_free(ids);
    }
    Scripted(hold);
    g_x = std::clamp(g_x, -1.0f, 1.0f);
    g_y = std::clamp(g_y, -1.0f, 1.0f);

    sample = {};
    sample.hold = InputBindings::InputBlocked() ? 0 : hold;
    sample.acc[1] = -1.0f;
    sample.hasPointer = true;
    sample.pointer[0] = g_x;
    sample.pointer[1] = g_y;
    return true;
}

} // namespace VirtualRemote
