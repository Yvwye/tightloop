#include "save/SaveSystem.h"
#include "core/Log.h"

#include <filesystem>
#include <fstream>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace tl {

bool AtomicWriteFile(const char* path, const std::string& content) {
    const std::filesystem::path dst(path);
    std::error_code ec;
    std::filesystem::create_directories(dst.parent_path(), ec);
    const std::filesystem::path tmp = dst.string() + ".tmp";

    {
        std::ofstream fp(tmp, std::ios::binary | std::ios::trunc);
        if (!fp) {
            Log::Error("Save: cannot open temp file %s", tmp.string().c_str());
            return false;
        }
        fp.write(content.data(), static_cast<std::streamsize>(content.size()));
        fp.flush();
        if (!fp) {
            Log::Error("Save: failed writing temp file %s", tmp.string().c_str());
            return false;
        }
    }

    if (!MoveFileExA(tmp.string().c_str(), dst.string().c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        Log::Error("Save: atomic replace failed (%lu): %s",
                   static_cast<unsigned long>(GetLastError()), dst.string().c_str());
        std::filesystem::remove(tmp, ec);
        return false;
    }
    return true;
}

} // namespace tl
