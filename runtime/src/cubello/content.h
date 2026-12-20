#pragma once
#include <cstdint>
#include <filesystem>
#include <string>

// The title's NAND contents (the .app files of the WAD), which Cubello opens through ES.
namespace CubelloContent {
std::string FileName(uint32_t index);
void SetRoot(const std::filesystem::path& root);
} // namespace CubelloContent
