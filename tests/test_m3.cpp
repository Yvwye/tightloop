#include "core/Log.h"
#include "gameplay/items/Items.h"
#include "gameplay/inventory/GridInventory.h"
#include "gameplay/meta/MetaState.h"
#include "gameplay/raid/RaidState.h"
#include "save/SaveSystem.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace {

int g_failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        tl::Log::Error("CHECK failed (%s:%d): %s", __FILE__, __LINE__, #cond); \
        ++g_failures; \
    } \
} while (0)

std::string ReadFile(const char* path) {
    std::ifstream fp(path, std::ios::binary);
    if (!fp) return {};
    return std::string((std::istreambuf_iterator<char>(fp)),
                       std::istreambuf_iterator<char>());
}

} // namespace

int main() {
    using namespace tl;

    ItemDatabase db;
    RaidConfig cfg;
    CHECK(LoadItemDatabase("config/items.json", db));
    CHECK(LoadRaidConfig("config/raid.json", cfg));
    CHECK(db.defs.size() == 7);
    CHECK(cfg.containers.size() == 6);
    CHECK(cfg.enemies.size() == 4);

    // Grid placement, stacking, rotation and overlap.
    const ItemDef* scrap = db.Find("scrap");
    const ItemDef* battery = db.Find("battery");
    const ItemDef* circuit = db.Find("circuit");
    CHECK(scrap && battery && circuit);
    GridInventory inv;
    inv.Init(4, 4, db);
    CHECK(inv.TryPlace(*scrap, 0, 0, false));
    CHECK(inv.TryPlace(*scrap, 0, 0, false)); // stack into same slot
    CHECK(inv.Items().size() == 1 && inv.Items()[0].count == 2);
    CHECK(inv.TryPlace(*battery, 1, 0, false));
    CHECK(!inv.CanPlace(*battery, 1, 0, false)); // overlaps itself
    CHECK(!inv.CanPlace(*circuit, 3, 0, false)); // out of bounds
    CHECK(inv.AutoPlace(*circuit));
    CHECK(inv.UsedCells() == 1 + 2 + 4); // scrap stacks in one cell
    CHECK(inv.RemoveAt(0));
    CHECK(inv.UsedCells() == 6);

    // Loot table rolls only produce known ids.
    unsigned rng = 0x13579BDFu;
    for (int i = 0; i < 200; ++i) {
        for (const std::string& id : db.Roll("safe", rng)) {
            CHECK(db.Find(id) != nullptr);
        }
    }

    // Atomic write round-trip.
    CHECK(AtomicWriteFile("save/test_write.json", "{\"ok\":1}"));
    CHECK(ReadFile("save/test_write.json") == "{\"ok\":1}");

    // Full extraction loop: stash -> raid -> search -> extract -> stash.
    const char* path = "save/test_profile.json";
    std::filesystem::remove(path);
    MetaState meta;
    CHECK(LoadMetaState(path, db, meta));
    const std::size_t initial_stash = meta.stash.Items().size();
    CHECK(initial_stash == 3);
    CHECK(meta.rubles == 0);

    RaidState raid;
    BeginRaid(meta, raid, db, cfg, path);
    CHECK(meta.stash.Items().empty());
    CHECK(raid.backpack.Items().size() == initial_stash);
    CHECK(raid.phase == RaidPhase::InRaid);

    Character player;
    player.pos = {cfg.spawn_x, 0.0f, cfg.spawn_z};
    player.eye_height = 1.62f;
    std::string msg;
    CHECK(BeginSearch(raid, 0, msg));
    for (int i = 0; i < 180 && raid.containers[0].search_timer > 0.0f; ++i) {
        UpdateRaid(raid, 1.0f / 60.0f, player, db, rng, msg);
    }
    CHECK(raid.containers[0].searched);
    CHECK(raid.searched_count == 1);
    CHECK(raid.backpack.Items().size() > initial_stash);
    const int carried_value = raid.backpack.TotalValue(db);
    CHECK(carried_value > 0);

    player.pos = {cfg.extract_x, 0.0f, cfg.extract_z};
    for (int i = 0; i < 600 && raid.phase != RaidPhase::Extracted; ++i) {
        UpdateRaid(raid, 1.0f / 60.0f, player, db, rng, msg);
    }
    CHECK(raid.phase == RaidPhase::Extracted);
    FinishRaid(meta, raid, db, path);
    CHECK(meta.rubles == carried_value);
    CHECK(meta.raids_extracted == 1);
    CHECK(meta.stash.Items().size() > initial_stash);

    // Reload from disk: no progress lost on restart.
    MetaState reloaded;
    CHECK(LoadMetaState(path, db, reloaded));
    CHECK(reloaded.rubles == carried_value);
    CHECK(reloaded.stash.Items().size() == meta.stash.Items().size());
    CHECK(reloaded.raids_extracted == 1);

    // Death branch: carried stash items are lost, rubles untouched.
    const int rubles_before = reloaded.rubles;
    BeginRaid(reloaded, raid, db, cfg, path);
    CHECK(reloaded.stash.Items().empty());
    raid.hp = 0.0f;
    UpdateRaid(raid, 1.0f / 60.0f, player, db, rng, msg);
    CHECK(raid.phase == RaidPhase::Dead);
    FinishRaid(reloaded, raid, db, path);
    CHECK(reloaded.rubles == rubles_before);
    CHECK(reloaded.raids_dead == 1);
    CHECK(reloaded.stash.Items().empty());

    MetaState after_death;
    CHECK(LoadMetaState(path, db, after_death));
    CHECK(after_death.rubles == rubles_before);
    CHECK(after_death.raids_dead == 1);

    std::filesystem::remove(path);
    std::filesystem::remove("save/test_write.json");

    if (g_failures == 0) {
        Log::Info("M3 logic tests PASSED (inventory, loot, atomic save, extract, death)");
        return 0;
    }
    Log::Error("M3 logic tests FAILED: %d check(s)", g_failures);
    return 1;
}
