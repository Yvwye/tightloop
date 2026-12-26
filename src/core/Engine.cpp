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
constexpr float kPi = 3.14159265f;

} // namespace

bool Engine::Run(bool bench_mode) {
    std::unique_ptr<IWindow> window(CreatePlatformWindow());
    if (!window) {
        Log::Error("Failed to create platform window");
        return false;
    }
    WindowConfig cfg;
    cfg.title = "TightLoop - M2";
    if (!window->Create(cfg)) {
        window->Destroy();
        return false;
    }
    window_ = window.get();

    if (!LoadGl() || !renderer_.Init() || !view_model_.Init()) {
        Log::Error("OpenGL initialization failed");
        window->Destroy();
        window_ = nullptr;
        return false;
    }

    LoadMovementConfig("config/movement.json", move_cfg_);
    LoadWeaponConfig("config/weapons/rifle.json", weapon_cfg_);
    weapon_.Init(weapon_cfg_);
    if (!view_model_.LoadMesh("assets/models/honeybadger.tlm")) {
        Log::Warn("Viewmodel mesh unavailable; HUD only");
    }

    level_ = BuildGreyboxLevel();
    character_.pos = {-18.0f, 0.0f, 0.0f};
    character_.prev_pos = character_.pos;
    character_.yaw = 1.5707963f; // face +X toward the targets and box array
    character_.eye_height = move_cfg_.eye_height;
    Log::Info("Greybox ready: %zu boxes, %zu colliders, %zu targets | weapon: %s",
              level_.instances.size(), level_.colliders.size(), level_.targets.size(),
              weapon_cfg_.name.c_str());
    const Mat4 diag_vm = weapon_.ViewModelMatrix();
    Log::Info("Viewmodel cfg: hip (%.3f,%.3f,%.3f) scale %.3f | matrix t (%.3f,%.3f,%.3f)",
              weapon_cfg_.view_hip.x, weapon_cfg_.view_hip.y, weapon_cfg_.view_hip.z,
              weapon_cfg_.view_scale, diag_vm.m[12], diag_vm.m[13], diag_vm.m[14]);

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
            void* scratch = frame_arena_.Alloc(64);
            (void)scratch;
            const float sens_scale = 1.0f - weapon_.AdsAlpha() *
                                     (1.0f - move_cfg_.ads_mouse_multiplier);
            UpdateCharacter(character_, step_input, static_cast<float>(kFixedDt),
                            level_.colliders, move_cfg_, sens_scale,
                            weapon_.AdsAlpha() > 0.5f);
            weapon_.Update(static_cast<float>(kFixedDt), step_input, character_,
                           level_.colliders, level_.targets, shots_, hits_);
            step_input.mouse_dx = 0;
            step_input.mouse_dy = 0;
            std::memset(step_input.key_pressed, 0, sizeof(step_input.key_pressed));
            step_input.mouse_left_pressed = false;
            step_input.mouse_right_pressed = false;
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
                         character_.LookDirection(), w, h,
                         weapon_.FovDegrees() * kPi / 180.0f, stats);
        view_model_.Render(weapon_.ViewModelMatrix(), weapon_.AdsAlpha(),
                           weapon_.ShowHitmarker(), w, h);
        window_->SwapBuffers();

        const double cpu_ms = std::chrono::duration<double, std::milli>(
            clock::now() - cpu_start).count();
        profiler_.EndFrame(cpu_ms);

        if (frame_no % 15 == 0) {
            const FrameStats s = profiler_.Summary();
            const double fps = s.avg_ms > 0.0 ? 1000.0 / s.avg_ms : 0.0;
            char title[320];
            std::snprintf(title, sizeof(title),
                          "TightLoop M2 | %.1f fps | avg %.2f ms | p99 %.2f ms | 1%% low %.1f fps | cpu %.2f ms | ammo %d/%d%s%s | hits %d/%d | vis %d/%zu",
                          fps, s.avg_ms, s.p99_ms, s.one_percent_low_fps, s.cpu_ms,
                          weapon_.Ammo(), weapon_.Magazine(),
                          weapon_.Reloading() ? " [RELOAD]" : "",
                          weapon_.AdsAlpha() > 0.5f ? " [ADS]" : "",
                          hits_, shots_, stats.submitted, level_.instances.size());
            window_->SetTitle(title);
        }

        ++frame_no;
        if (bench_mode && frame_no >= kBenchFrames) {
            std::filesystem::create_directories("benchmarks");
            if (!profiler_.WriteCSV("benchmarks/baseline_M2.csv")) {
                Log::Error("Failed to write benchmark CSV");
            }
            const FrameStats s = profiler_.Summary();
            Log::Info("Benchmark done: avg %.2f ms, p99 %.2f ms, 1%% low %.1f fps, cpu %.2f ms | draws %d+%d | vis %d/%zu | culled %d | view %dx%d",
                      s.avg_ms, s.p99_ms, s.one_percent_low_fps, s.cpu_ms,
                      stats.draw_calls, view_model_.Valid() ? 1 : 0,
                      stats.submitted, level_.instances.size(), stats.culled, w, h);
            break;
        }
    }

    view_model_.Shutdown();
    renderer_.Shutdown();
    window_->Destroy();
    window_ = nullptr;
    return true;
}

} // namespace tl
