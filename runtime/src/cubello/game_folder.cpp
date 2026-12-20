// Finds the player's unpacked copy of Cubello: a folder holding the WAD's contents as
// 00000002.app ... 00000009.app. Looked for as "game" beside the program (beside the .AppImage file
// when it runs from one), in the settings folder, then in Config.toml ([paths] dvd_root).
#include "game_folder.h"

#include "cubello/content.h"
#include "runtime_config.h"
#include "runtime_log.h"

#include <SDL3/SDL_messagebox.h>

#include <cstdio>
#include <cstdlib>

namespace fs = std::filesystem;

namespace GameFolder {
namespace {
bool Complete(const fs::path& path) {
    std::error_code ec;
    for (int i = 2; i <= 9; ++i) {
        if (!fs::is_regular_file(path / CubelloContent::FileName(static_cast<uint32_t>(i)), ec)) return false;
    }
    return true;
}
} // namespace

fs::path Find(const fs::path& path) { return !path.empty() && Complete(path) ? path : fs::path{}; }

std::string Problem(const fs::path& root) {
    return Complete(root) ? std::string() : "The folder must hold Cubello's contents, 00000002.app to 00000009.app.";
}

Disc Identify(std::string_view, int) { return Disc::Supported; }
std::optional<SupportModule::Offer> SupportModule::For(std::string_view, int) { return std::nullopt; }

bool EnsureConfigured() {
    fs::path found;
    const fs::path settings = RuntimeConfigFile::ApplicationDataDirectory();
    fs::path beside;
    if (const char* image = std::getenv("APPIMAGE"); image != nullptr && *image != '\0') {
        beside = fs::path(image).parent_path();
    } else if (const auto dir = RuntimeConfigFile::ExecutableDirectory()) {
        beside = *dir;
    }
    if (!beside.empty()) found = Find(beside / "game");
    if (found.empty()) found = Find(settings / "game");
    if (found.empty()) found = Find(RuntimeConfigFile::ResolvedDvdRoot());
    if (found.empty()) {
        const std::string text =
            "Cubello's data was not found.\n\nUnpack your own copy of the WiiWare title and put its files "
            "(00000002.app to 00000009.app) in one of these folders:\n\n" +
            RuntimeConfigFile::PathToUtf8(beside / "game") + "\n" + RuntimeConfigFile::PathToUtf8(settings / "game");
        std::fprintf(stderr, "%s\n", text.c_str());
        if (std::getenv("CUBELLO_NO_DIALOG") == nullptr) {
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Cubello", text.c_str(), nullptr);
        }
        return false;
    }
    RT_LOGF(RT_TAG_RUNTIME, "game folder: %s\n", RuntimeConfigFile::PathToUtf8(found).c_str());
    CubelloContent::SetRoot(found);
    return true;
}

bool RetailDisc() { return true; }

} // namespace GameFolder
