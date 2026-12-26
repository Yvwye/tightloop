#include "core/Engine.h"
#include "core/Log.h"

#include <cstring>

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::setvbuf(stderr, nullptr, _IONBF, 0);
    bool bench_mode = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--bench") == 0) bench_mode = true;
    }

    tl::Engine engine;
    if (!engine.Run(bench_mode)) {
        tl::Log::Error("Engine failed to run");
        return 1;
    }
    return 0;
}
