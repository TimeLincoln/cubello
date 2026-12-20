// The base project's Mario-specific features (menus drawn from its assets, LAN play, gameplay
// options) are not part of this port; the shared runtime still calls into them here.
#include "display_settings.h"
#include "hle/gameplay_options.h"
#include "host_suspend.h"
#include "netplay/game_layout.h"
#include "netplay/game_menus.h"
#include "netplay_lobby.h"
#include "netplay_session.h"
#include "netplay_start.h"
#include "netplay_ui.h"

#include "hle/audio/axfx_reverb_native.h"

#include <SDL3/SDL_events.h>

namespace NetplayUi {
void Draw() {}
void FilterGameInput(uint32_t, WiiRemoteInput::KpadSample&) {}
void OnSessionStall() {}
bool HandleSdlEvent(const SDL_Event&) { return false; }
} // namespace NetplayUi

namespace NetplaySession {
bool LoadConfigFromEnvironment(Config&) { return false; }
bool Start(const Config&) { return false; }
bool Active() { return false; }
Status GetStatus() { return {}; }
void SetStallHandler(StallHandler) {}
} // namespace NetplaySession

namespace NetplayStart {
bool TakePendingSession(NetplaySession::Config&, int&) { return false; }
} // namespace NetplayStart

namespace NetplayLobby {
std::vector<std::string> KnownDevices() { return {}; }
bool AddKnownDevice(const std::string&) { return false; }
void RemoveKnownDevice(const std::string&) {}
std::vector<std::string> OwnAddresses() { return {}; }
} // namespace NetplayLobby

namespace HostSuspend {
bool Paused() { return false; }
uint64_t OnRetrace() { return 0; }
void OnGameThread() {}
uint64_t PausedNanoseconds() { return 0; }
} // namespace HostSuspend

namespace GameplayOptions {
void OnRetrace() {}
void OnGameThread() {}
} // namespace GameplayOptions

namespace GameLayout {
class Font {};
View GameView() { return {}; }
std::shared_ptr<Font> LoadFont(const std::string&) { return nullptr; }
bool FontReady(const Font*) { return false; }
std::vector<std::u16string> WrapText(const Font&, const std::u16string&, float, float) { return {}; }
float LineHeight(const Font&, float) { return 0.0f; }
void DrawGameText(ImDrawList*, const View&, const Font&, const std::u16string&, float, float, float, uint32_t, uint32_t,
              float, int, int) {}
std::u16string Utf16(const std::string&) { return {}; }
bool ReadGameFile(const std::string&, std::vector<uint8_t>&) { return false; }
bool ArchiveFile(const std::vector<uint8_t>&, const std::string&, std::vector<uint8_t>&) { return false; }
bool FontPixels::Cell(char16_t, uint32_t&, uint32_t&, uint32_t&, Width*) const { return false; }
bool DecodeTpl(const std::vector<uint8_t>&, Pixels&) { return false; }
bool DecodeFont(const std::vector<uint8_t>&, FontPixels&) { return false; }
} // namespace GameLayout

// The base project's native version of nw4r's FxReverbHi; Cubello's reverb runs translated.
namespace AxfxReverbNative {
void Install() {}
} // namespace AxfxReverbNative
