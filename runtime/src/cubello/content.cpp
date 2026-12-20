#include "cubello/content.h"

#include "hle_stubs.h"
#include "memory.h"
#include "runtime_log.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

namespace {
constexpr int32_t kEsInvalid = -0x3F9;  // what ESP_* returns for bad arguments
constexpr int32_t kEsNotFound = -106;

struct Open {
    std::shared_ptr<const std::vector<uint8_t>> data;
    uint32_t position = 0;
};
std::mutex g_mutex;
std::filesystem::path g_root;
std::map<int32_t, Open> g_open;
int32_t g_nextFd = 1;
} // namespace

namespace CubelloContent {
std::string FileName(uint32_t index) {
    char name[16];
    std::snprintf(name, sizeof(name), "%08x.app", index);
    return name;
}
void SetRoot(const std::filesystem::path& root) { g_root = root; }
} // namespace CubelloContent

extern "C" int32_t ESP_OpenContentFile_HLE(uint32_t index) {
    const auto path = g_root / CubelloContent::FileName(index);
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        RT_LOGF(RT_TAG_HLE, "content %u: cannot open %s\n", index, path.string().c_str());
        return kEsNotFound;
    }
    auto data = std::make_shared<std::vector<uint8_t>>(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    RT_LOGF(RT_TAG_HLE, "content %u: %zu bytes\n", index, data->size());
    std::lock_guard<std::mutex> lock(g_mutex);
    const int32_t fd = g_nextFd++;
    g_open[fd] = Open{std::move(data), 0};
    return fd;
}
PPC_NATIVE_OVERRIDE(801043CC, ESP_OpenContentFile_HLE, int32_t, (uint32_t index), (index));

extern "C" int32_t ESP_ReadContentFile_HLE(int32_t fd, uint32_t dst, uint32_t size) {
    std::lock_guard<std::mutex> lock(g_mutex);
    const auto it = g_open.find(fd);
    if (it == g_open.end() || dst == 0 || (dst & 31) != 0 || size == 0) return kEsInvalid;
    Open& file = it->second;
    const uint32_t left = static_cast<uint32_t>(file.data->size()) - file.position;
    const uint32_t count = std::min(size, left);
    if (count != 0) {
        std::memcpy(Memory::GetPointer(dst, count), file.data->data() + file.position, count);
        file.position += count;
    }
    return static_cast<int32_t>(count);
}
PPC_NATIVE_OVERRIDE(80104438, ESP_ReadContentFile_HLE, int32_t, (int32_t fd, uint32_t dst, uint32_t size), (fd, dst, size));

extern "C" int32_t ESP_SeekContentFile_HLE(int32_t fd, int32_t offset, uint32_t origin) {
    std::lock_guard<std::mutex> lock(g_mutex);
    const auto it = g_open.find(fd);
    if (it == g_open.end()) return kEsInvalid;
    Open& file = it->second;
    const int64_t size = static_cast<int64_t>(file.data->size());
    const int64_t base = origin == 0 ? 0 : origin == 1 ? file.position : size;
    const int64_t at = base + offset;
    if (at < 0 || at > size) return kEsInvalid;
    file.position = static_cast<uint32_t>(at);
    return static_cast<int32_t>(at);
}
PPC_NATIVE_OVERRIDE(801044D8, ESP_SeekContentFile_HLE, int32_t, (int32_t fd, int32_t offset, uint32_t origin), (fd, offset, origin));

extern "C" int32_t ESP_CloseContentFile_HLE(int32_t fd) {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_open.erase(fd) != 0 ? 0 : kEsInvalid;
}
PPC_NATIVE_OVERRIDE(80104564, ESP_CloseContentFile_HLE, int32_t, (int32_t fd), (fd));
