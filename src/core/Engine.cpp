#define WIN32_LEAN_AND_MEAN
#include "core/Engine.h"
#include "core/Log.h"

#include <windows.h>
#include <GL/gl.h>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <memory>

namespace tl {
namespace {

constexpr double kFixedDt = 1.0 / 60.0;
constexpr int kMaxStepsPerFrame = 2;
constexpr int kBenchFrames = 600;
constexpr int kEscapeKey = 0x1B; // VK_ESCAPE

} // namespace

bool Engine::Run(bool bench_mode) {
    std::unique_ptr<IWindow> window(CreatePlatformWindow());
    if (!window) {
        Log::Error("Failed to create platform window");
        return false;
    }
    WindowConfig cfg;
    cfg.title = "TightLoop - M0";
    if (!window->Create(cfg)) {
        window->Destroy();
        return false;
    }
    window_ = window.get();

    glViewport(0, 0, cfg.width, cfg.height);
    glClearColor(0.06f, 0.07f, 0.09f, 1.0f);

    using clock = std::chrono::steady_clock;
    auto last_frame = clock::now();
    double accumulator = 0.0;
    int frame_no = 0;

    while (true) {
        const auto cpu_start = clock::now();
        profiler_.BeginFrame();
        frame_arena_.Reset();

        InputState input{};
        if (!window_->Poll(input)) break;
        if (input.key_pressed[kEscapeKey]) break;

        double frame_dt = std::chrono::duration<double>(cpu_start - last_frame).count();
        last_frame = cpu_start;
        if (frame_dt > 0.25) frame_dt = 0.25;
        accumulator += frame_dt;

        int steps = 0;
        while (accumulator >= kFixedDt && steps < kMaxStepsPerFrame) {
            // FixedUpdate: M0 has no simulation state yet; arena reset is verified per step.
            void* scratch = frame_arena_.Alloc(64);
            (void)scratch;
            accumulator -= kFixedDt;
            ++steps;
        }
        if (steps == kMaxStepsPerFrame && accumulator > kFixedDt) {
            accumulator = 0.0; // drop excess time instead of spiral of death
        }
        const double alpha = accumulator / kFixedDt;
        (void)alpha;

        int w = 0;
        int h = 0;
        window_->ClientSize(w, h);
        glViewport(0, 0, w > 0 ? w : 1, h > 0 ? h : 1);
        glClear(GL_COLOR_BUFFER_BIT);
        window_->SwapBuffers();

        const double cpu_ms = std::chrono::duration<double, std::milli>(
            clock::now() - cpu_start).count();
        profiler_.EndFrame(cpu_ms);

        if (frame_no % 15 == 0) {
            const FrameStats s = profiler_.Summary();
            const double fps = s.avg_ms > 0.0 ? 1000.0 / s.avg_ms : 0.0;
            char title[192];
            std::snprintf(title, sizeof(title),
                          "TightLoop M0 | %.1f fps | avg %.2f ms | p99 %.2f ms | 1%% low %.1f fps | cpu %.2f ms",
                          fps, s.avg_ms, s.p99_ms, s.one_percent_low_fps, s.cpu_ms);
            window_->SetTitle(title);
        }

        ++frame_no;
        if (bench_mode && frame_no >= kBenchFrames) {
            std::filesystem::create_directories("benchmarks");
            if (!profiler_.WriteCSV("benchmarks/baseline_M0.csv")) {
                Log::Error("Failed to write benchmark CSV");
            }
            const FrameStats s = profiler_.Summary();
            Log::Info("Benchmark done: avg %.2f ms, p99 %.2f ms, 1%% low %.1f fps, cpu %.2f ms",
                      s.avg_ms, s.p99_ms, s.one_percent_low_fps, s.cpu_ms);
            break;
        }
    }

    window_->Destroy();
    window_ = nullptr;
    return true;
}

} // namespace tl
