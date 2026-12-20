// Finds the player's unpacked copy of Cubello: a folder holding the WAD's contents as
// 00000002.app ... 00000009.app. Looked for as "game" beside the program, then in Config.toml
// ([paths] dvd_root).
#include "game_folder.h"

#include "cubello/content.h"
#include "runtime_config.h"
#include "runtime_log.h"

#include <cstdio>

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
    if (const auto dir = RuntimeConfigFile::ExecutableDirectory()) found = Find(*dir / "game");
    if (found.empty()) found = Find(RuntimeConfigFile::ResolvedDvdRoot());
    if (found.empty()) {
        std::fprintf(stderr, "Cubello's data was not found. Put the WAD's unpacked contents (00000002.app to "
                             "00000009.app) in a folder named \"game\" beside the program, or set [paths] dvd_root "
                             "in Config.toml.\n");
        return false;
    }
    RT_LOGF(RT_TAG_RUNTIME, "game folder: %s\n", RuntimeConfigFile::PathToUtf8(found).c_str());
    CubelloContent::SetRoot(found);
    return true;
}

bool RetailDisc() { return true; }

} // namespace GameFolder
