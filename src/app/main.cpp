#include "core/Engine.h"
#include "core/Log.h"

#include <cstring>
#include <filesystem>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

// Double-clicking build/Release/tightloop.exe sets CWD to build/Release,
// while config/ and assets/ live at the project root. Walk upward from the
// executable to find the project root so both double-click and CLI work.
static void EnsureProjectRoot() {
#ifdef _WIN32
    char buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameA(nullptr, buf, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return;

    std::error_code ec;
    std::filesystem::path dir = std::filesystem::path(buf).parent_path();
    for (int depth = 0; depth < 8 && !dir.empty(); ++depth) {
        const bool has_config = std::filesystem::exists(dir / "config" / "items.json", ec);
        const bool has_assets = std::filesystem::exists(dir / "assets" / "models" / "honeybadger.tlm", ec);
        if (has_config && has_assets) {
            std::filesystem::current_path(dir, ec);
            if (!ec) {
                tl::Log::Info("Working directory: %s", dir.string().c_str());
            }
            return;
        }
        const std::filesystem::path parent = dir.parent_path();
        if (parent == dir) break;
        dir = parent;
    }
    tl::Log::Warn("Project root not found; ensure config/ and assets/ are in the working directory");
#endif
}

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::setvbuf(stderr, nullptr, _IONBF, 0);
    bool bench_mode = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--bench") == 0) bench_mode = true;
    }

    EnsureProjectRoot();

    tl::Engine engine;
    if (!engine.Run(bench_mode)) {
        tl::Log::Error("Engine failed to run");
        return 1;
    }
    return 0;
}
