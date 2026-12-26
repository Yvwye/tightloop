#define WIN32_LEAN_AND_MEAN
#include "core/Engine.h"
#include "core/Log.h"
#include "platform/Gl.h"

#include <chrono>
#include <cstdio>
#include <cstring>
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
    cfg.title = "TightLoop - M1";
    if (!window->Create(cfg)) {
        window->Destroy();
        return false;
    }
    window_ = window.get();

    if (!LoadGl() || !renderer_.Init()) {
        Log::Error("OpenGL initialization failed");
        window->Destroy();
        window_ = nullptr;
        return false;
    }

    level_ = BuildGreyboxLevel();
    character_.pos = {-18.0f, 0.0f, 0.0f};
    character_.prev_pos = character_.pos;
    character_.yaw = 1.5707963f; // face +X toward the box array
    Log::Info("Greybox ready: %zu boxes, %zu colliders",
              level_.instances.size(), level_.colliders.size());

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

        InputState step_input = input;
        int steps = 0;
        while (accumulator >= kFixedDt && steps < kMaxStepsPerFrame) {
            // FixedUpdate: simulation state changes only here.
            void* scratch = frame_arena_.Alloc(64);
            (void)scratch;
            UpdateCharacter(character_, step_input, static_cast<float>(kFixedDt),
                            level_.colliders);
            step_input.mouse_dx = 0;
            step_input.mouse_dy = 0;
            std::memset(step_input.key_pressed, 0, sizeof(step_input.key_pressed));
            accumulator -= kFixedDt;
            ++steps;
        }
        if (steps == kMaxStepsPerFrame && accumulator > kFixedDt) {
            accumulator = 0.0; // drop excess time instead of spiral of death
        }
        const double alpha = accumulator / kFixedDt;

        int w = 0;
        int h = 0;
        window_->ClientSize(w, h);
        RenderStats stats{};
        renderer_.Render(level_.instances, character_.RenderEye(static_cast<float>(alpha)),
                         character_.LookDirection(), w, h, stats);
        window_->SwapBuffers();

        const double cpu_ms = std::chrono::duration<double, std::milli>(
            clock::now() - cpu_start).count();
        profiler_.EndFrame(cpu_ms);

        if (frame_no % 15 == 0) {
            const FrameStats s = profiler_.Summary();
            const double fps = s.avg_ms > 0.0 ? 1000.0 / s.avg_ms : 0.0;
            char title[256];
            std::snprintf(title, sizeof(title),
                          "TightLoop M1 | %.1f fps | avg %.2f ms | p99 %.2f ms | 1%% low %.1f fps | cpu %.2f ms | draws %d | vis %d/%zu",
                          fps, s.avg_ms, s.p99_ms, s.one_percent_low_fps, s.cpu_ms,
                          stats.draw_calls, stats.submitted, level_.instances.size());
            window_->SetTitle(title);
        }

        ++frame_no;
        if (bench_mode && frame_no >= kBenchFrames) {
            std::filesystem::create_directories("benchmarks");
            if (!profiler_.WriteCSV("benchmarks/baseline_M1.csv")) {
                Log::Error("Failed to write benchmark CSV");
            }
            const FrameStats s = profiler_.Summary();
            Log::Info("Benchmark done: avg %.2f ms, p99 %.2f ms, 1%% low %.1f fps, cpu %.2f ms | draws %d | vis %d/%zu | culled %d | view %dx%d",
                      s.avg_ms, s.p99_ms, s.one_percent_low_fps, s.cpu_ms,
                      stats.draw_calls, stats.submitted, level_.instances.size(), stats.culled, w, h);
            break;
        }
    }

    renderer_.Shutdown();
    window_->Destroy();
    window_ = nullptr;
    return true;
}

} // namespace tl
