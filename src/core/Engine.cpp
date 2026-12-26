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
constexpr int kEscapeKey = 0x1B;
constexpr int kKeyE = 0x45;
constexpr int kKeyF = 0x46;
constexpr int kKeyQ = 0x51;
constexpr int kKeyTab = 0x09;
constexpr float kPi = 3.14159265f;

} // namespace

void Engine::SetMessage(const char* text, float seconds) {
    hud_message_ = text;
    message_timer_ = seconds;
}

void Engine::StartNewRaid() {
    BeginRaid(meta_, raid_, item_db_, raid_cfg_, profile_path_.c_str());
    sentinels_.Init(raid_cfg_.ai, raid_cfg_.enemies);
    character_.pos = {raid_cfg_.spawn_x, 0.0f, raid_cfg_.spawn_z};
    character_.prev_pos = character_.pos;
    character_.vel = {};
    character_.yaw = raid_cfg_.yaw;
    character_.pitch = 0.0f;
    character_.eye_height = move_cfg_.eye_height;
    character_.grounded = false;
    weapon_.Init(weapon_cfg_);
    shots_ = 0;
    hits_ = 0;
    interaction_index_ = -1;
    SetMessage("RAID STARTED - SEARCH AND EXTRACT", 3.0f);
    Log::Info("Raid ready: %zu containers, %zu sentinels, backpack %d/%d",
              raid_.containers.size(), sentinels_.Sentinels().size(),
              raid_.backpack.UsedCells(), raid_.backpack.Capacity());
}

bool Engine::Run(bool bench_mode) {
    bench_mode_ = bench_mode;
    profile_path_ = bench_mode ? "save/bench_profile.json" : "save/profile.json";

    std::unique_ptr<IWindow> window(CreatePlatformWindow());
    if (!window) {
        Log::Error("Failed to create platform window");
        return false;
    }
    WindowConfig cfg;
    cfg.title = "TightLoop - M3";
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
    if (!LoadItemDatabase("config/items.json", item_db_) ||
        !LoadRaidConfig("config/raid.json", raid_cfg_)) {
        Log::Error("Failed to load M3 data-driven configs");
        window->Destroy();
        return false;
    }
    LoadMetaState(profile_path_.c_str(), item_db_, meta_);

    level_ = BuildGreyboxLevel();
    frame_instances_.reserve(level_.instances.size() + 64);
    sentry_hitboxes_.reserve(16);
    death_positions_.reserve(8);
    StartNewRaid();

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
        show_inventory_ = input.keys[kKeyTab];

        double frame_dt = std::chrono::duration<double>(cpu_start - last_frame).count();
        last_frame = cpu_start;
        if (frame_dt > 0.25) frame_dt = 0.25;
        accumulator += frame_dt;

        InputState step_input = input;
        int steps = 0;
        while (accumulator >= kFixedDt && steps < kMaxStepsPerFrame) {
            void* scratch = frame_arena_.Alloc(64);
            (void)scratch;

            const bool active = (raid_.phase == RaidPhase::InRaid ||
                                 raid_.phase == RaidPhase::Extracting);
            if (active) {
                const float sens_scale = 1.0f - weapon_.AdsAlpha() *
                                         (1.0f - move_cfg_.ads_mouse_multiplier);
                UpdateCharacter(character_, step_input, static_cast<float>(kFixedDt),
                                level_.colliders, move_cfg_, sens_scale,
                                weapon_.AdsAlpha() > 0.5f);

                sentry_hitboxes_ = sentinels_.HitBoxes();
                int hit_index = -1;
                weapon_.Update(static_cast<float>(kFixedDt), step_input, character_,
                               level_.colliders, sentry_hitboxes_, shots_, hits_, hit_index);
                if (hit_index >= 0) {
                    sentinels_.ApplyDamage(hit_index, weapon_cfg_.damage, death_positions_);
                    message_timer_ = 0.8f;
                    hud_message_ = "SENTINEL HIT";
                }
                for (const Vec3& pos : death_positions_) {
                    AddDropContainer(raid_.containers, pos);
                }
                death_positions_.clear();

                bool player_hit = false;
                sentinels_.Update(static_cast<float>(kFixedDt), frame_no_,
                                  character_, level_.colliders,
                                  raid_.hp, player_hit, death_positions_);
                if (player_hit) {
                    raid_.damage_flash = 1.0f;
                    SetMessage("UNDER FIRE", 1.0f);
                }

                interaction_index_ = FindNearbyContainer(raid_, character_, level_.colliders);
                if (step_input.key_pressed[kKeyE] && interaction_index_ >= 0) {
                    BeginSearch(raid_, interaction_index_, hud_message_);
                    message_timer_ = 1.5f;
                } else if (step_input.key_pressed[kKeyQ]) {
                    BeginHeal(raid_, hud_message_);
                    message_timer_ = 1.5f;
                }

                const RaidPhase phase_before = raid_.phase;
                UpdateRaid(raid_, static_cast<float>(kFixedDt), character_,
                           item_db_, rng_, hud_message_);
                if (raid_.extract_timer > 0.0f) message_timer_ = 0.2f;
                if (phase_before != raid_.phase &&
                    (raid_.phase == RaidPhase::Extracted || raid_.phase == RaidPhase::Dead)) {
                    FinishRaid(meta_, raid_, item_db_, profile_path_.c_str());
                    message_timer_ = 999.0f;
                }
            } else {
                interaction_index_ = -1;
                raid_.damage_flash = std::max(0.0f, raid_.damage_flash - 0.04f);
            }
            if (step_input.key_pressed[kKeyF]) {
                StartNewRaid();
            }

            step_input.mouse_dx = 0;
            step_input.mouse_dy = 0;
            std::memset(step_input.key_pressed, 0, sizeof(step_input.key_pressed));
            step_input.mouse_left_pressed = false;
            step_input.mouse_right_pressed = false;
            accumulator -= kFixedDt;
            ++frame_no_;
            ++steps;
        }
        if (steps == kMaxStepsPerFrame && accumulator > kFixedDt) {
            accumulator = 0.0;
        }
        const double alpha = accumulator / kFixedDt;
        elapsed_s_ += static_cast<float>(frame_dt);
        message_timer_ = std::max(0.0f, message_timer_ - static_cast<float>(frame_dt));

        int w = 0;
        int h = 0;
        window_->ClientSize(w, h);
        frame_instances_.assign(level_.instances.begin(), level_.instances.end());
        sentinels_.AppendInstances(frame_instances_);
        AppendContainerInstances(raid_.containers, frame_instances_, elapsed_s_);
        AppendExtractInstance(raid_cfg_, frame_instances_, elapsed_s_);

        RenderStats stats{};
        renderer_.Render(frame_instances_, character_.RenderEye(static_cast<float>(alpha)),
                         character_.LookDirection(), w, h,
                         weapon_.FovDegrees() * kPi / 180.0f, stats);
        DrawHud(w, h);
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
                          "TightLoop M3 | %.1f fps | avg %.2f ms | p99 %.2f ms | 1%% low %.1f fps | cpu %.2f ms | ammo %d/%d%s | hits %d/%d | hp %d | loot %d | vis %d/%zu",
                          fps, s.avg_ms, s.p99_ms, s.one_percent_low_fps, s.cpu_ms,
                          weapon_.Ammo(), weapon_.Magazine(),
                          weapon_.Reloading() ? " [RELOAD]" : "",
                          hits_, shots_, static_cast<int>(raid_.hp),
                          raid_.backpack.TotalValue(item_db_),
                          stats.submitted, frame_instances_.size());
            window_->SetTitle(title);
        }

        ++frame_no;
        if (bench_mode && frame_no >= kBenchFrames) {
            std::filesystem::create_directories("benchmarks");
            if (!profiler_.WriteCSV("benchmarks/baseline_M3.csv")) {
                Log::Error("Failed to write benchmark CSV");
            }
            const FrameStats s = profiler_.Summary();
            Log::Info("Benchmark done: avg %.2f ms, p99 %.2f ms, 1%% low %.1f fps, cpu %.2f ms | draws %d+%d | vis %d/%zu | culled %d | view %dx%d",
                      s.avg_ms, s.p99_ms, s.one_percent_low_fps, s.cpu_ms,
                      stats.draw_calls, view_model_.Valid() ? 1 : 0,
                      stats.submitted, frame_instances_.size(), stats.culled, w, h);
            break;
        }
    }

    view_model_.Shutdown();
    renderer_.Shutdown();
    window_->Destroy();
    window_ = nullptr;
    return true;
}

void Engine::DrawHud(int view_w, int view_h) {
    view_model_.BeginHud(view_w, view_h);
    const Vec3 white{0.90f, 0.94f, 0.98f};
    const Vec3 dim{0.62f, 0.68f, 0.74f};
    const Vec3 green{0.32f, 0.85f, 0.45f};
    const Vec3 red{0.92f, 0.28f, 0.24f};
    const Vec3 gold{0.96f, 0.78f, 0.30f};
    const Vec3 bg{0.14f, 0.14f, 0.16f};
    char buf[256];

    std::snprintf(buf, sizeof(buf), "TIGHTLOOP M3  |  HP %d/%d",
                  static_cast<int>(raid_.hp), static_cast<int>(raid_.max_hp));
    view_model_.DrawText(18.0f, 14.0f, 16.0f, buf, white);
    view_model_.DrawBar(18.0f, 36.0f, 210.0f, 8.0f,
                        raid_.hp / (raid_.max_hp > 0.0f ? raid_.max_hp : 100.0f),
                        green, bg, view_w, view_h);

    std::snprintf(buf, sizeof(buf), "RUBLES %d  |  STASH %zu  |  RUNS %d/%d",
                  meta_.rubles, meta_.stash.Items().size(),
                  meta_.raids_extracted, meta_.raids_total);
    view_model_.DrawText(18.0f, 52.0f, 14.0f, buf, dim);

    std::snprintf(buf, sizeof(buf), "PACK %d/%d  |  LOOT VALUE %d  |  SENTINELS %d",
                  raid_.backpack.UsedCells(), raid_.backpack.Capacity(),
                  raid_.backpack.TotalValue(item_db_), sentinels_.AliveCount());
    view_model_.DrawText(18.0f, 72.0f, 14.0f, buf, gold);

    if (show_inventory_) {
        view_model_.DrawRect(10.0f, 96.0f, 310.0f, 260.0f, 0.0f, bg, view_w, view_h);
        view_model_.DrawText(20.0f, 104.0f, 14.0f, "RAID BACKPACK", white);
        int line = 0;
        for (const ItemInstance& it : raid_.backpack.Items()) {
            const ItemDef* def = item_db_.Find(it.id);
            if (!def) continue;
            std::snprintf(buf, sizeof(buf), "%s X%d  (%d)", def->name.c_str(), it.count, def->value);
            view_model_.DrawText(20.0f, 126.0f + line * 17.0f, 12.0f, buf, dim);
            if (++line >= 12) break;
        }
        view_model_.DrawText(20.0f, 336.0f, 12.0f, "Q USE MEDKIT  |  E SEARCH", gold);
    }

    if (raid_.damage_flash > 0.0f) {
        const Vec3 flash{0.70f * raid_.damage_flash, 0.05f, 0.05f};
        view_model_.DrawRect(0.0f, 0.0f, static_cast<float>(view_w), 7.0f,
                             0.0f, flash, view_w, view_h);
        view_model_.DrawRect(0.0f, static_cast<float>(view_h) - 7.0f,
                             static_cast<float>(view_w), 7.0f,
                             0.0f, flash, view_w, view_h);
    }

    if (raid_.phase == RaidPhase::Extracting) {
        std::snprintf(buf, sizeof(buf), "EXTRACTING  %.1f / %.1f S",
                      raid_.extract_timer, raid_cfg_.extract_seconds);
        view_model_.DrawText(static_cast<float>(view_w) * 0.5f - 130.0f,
                             static_cast<float>(view_h) * 0.30f, 20.0f, buf, green);
    } else if (raid_.phase == RaidPhase::Extracted || raid_.phase == RaidPhase::Dead) {
        const bool ok = (raid_.phase == RaidPhase::Extracted);
        view_model_.DrawRect(0.0f, static_cast<float>(view_h) * 0.33f,
                             static_cast<float>(view_w), 180.0f, 0.0f, bg, view_w, view_h);
        if (ok) {
            std::snprintf(buf, sizeof(buf), "EXTRACTED  +%d RUBLES", meta_.last_value);
            view_model_.DrawText(static_cast<float>(view_w) * 0.5f - 170.0f,
                                 static_cast<float>(view_h) * 0.38f, 26.0f, buf, green);
        } else {
            view_model_.DrawText(static_cast<float>(view_w) * 0.5f - 150.0f,
                                 static_cast<float>(view_h) * 0.38f, 26.0f,
                                 "KIA - LOADOUT LOST", red);
        }
        view_model_.DrawText(static_cast<float>(view_w) * 0.5f - 160.0f,
                             static_cast<float>(view_h) * 0.38f + 54.0f, 16.0f,
                             "PRESS F TO START NEXT RAID", white);
    } else if (interaction_index_ >= 0) {
        const LootContainer& c = raid_.containers[static_cast<std::size_t>(interaction_index_)];
        std::snprintf(buf, sizeof(buf), "[E] SEARCH %s", c.type.c_str());
        view_model_.DrawText(static_cast<float>(view_w) * 0.5f - 100.0f,
                             static_cast<float>(view_h) - 56.0f, 16.0f, buf, gold);
    } else if (message_timer_ > 0.0f && !hud_message_.empty()) {
        view_model_.DrawText(30.0f, static_cast<float>(view_h) - 46.0f, 15.0f,
                             hud_message_.c_str(), white);
    }
}

} // namespace tl
