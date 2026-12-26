#include "gameplay/meta/MetaState.h"
#include "core/Json.h"
#include "core/Log.h"
#include "save/SaveSystem.h"

#include <fstream>
#include <iterator>

namespace tl {
namespace {

std::string EscapeJson(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 2);
    for (char c : s) {
        if (c == '"' || c == '\\') out.push_back('\\');
        out.push_back(c);
    }
    return out;
}

void InitNewProfile(const ItemDatabase& db, MetaState& meta) {
    meta.version = 1;
    meta.rubles = 0;
    meta.raids_total = 0;
    meta.raids_extracted = 0;
    meta.raids_dead = 0;
    meta.last_value = 0;
    meta.last_result = "NONE";
    meta.stash.Init(12, 8, db);
    const ItemDef* medkit = db.Find("medkit");
    const ItemDef* ammo = db.Find("ammo_box");
    if (medkit) { meta.stash.AutoPlace(*medkit); meta.stash.AutoPlace(*medkit); }
    if (ammo) meta.stash.AutoPlace(*ammo);
    Log::Info("New profile created: 2x MEDKIT, 1x AMMO BOX in stash");
}

} // namespace

bool LoadMetaState(const char* path, const ItemDatabase& db, MetaState& meta) {
    std::ifstream fp(path);
    if (!fp) {
        InitNewProfile(db, meta);
        return SaveMetaState(path, meta);
    }
    const std::string text((std::istreambuf_iterator<char>(fp)), std::istreambuf_iterator<char>());
    Json json;
    if (!json.Parse(text) || json.type != Json::Type::Object) {
        Log::Error("Corrupted profile %s - refusing to overwrite", path);
        InitNewProfile(db, meta);
        return false;
    }
    const int version = static_cast<int>(json.Number("version", 0));
    if (version != 1) {
        Log::Error("Unsupported profile version %d in %s", version, path);
        InitNewProfile(db, meta);
        return false;
    }
    meta.version = version;
    meta.rubles = static_cast<int>(json.Number("rubles", 0));
    meta.raids_total = static_cast<int>(json.Number("raids_total", 0));
    meta.raids_extracted = static_cast<int>(json.Number("raids_extracted", 0));
    meta.raids_dead = static_cast<int>(json.Number("raids_dead", 0));
    meta.last_value = static_cast<int>(json.Number("last_value", 0));
    meta.last_result = json.String("last_result", "NONE");
    meta.stash.Init(12, 8, db);
    const Json* stash = json.Find("stash");
    if (stash && stash->type == Json::Type::Array) {
        for (const Json& j : stash->array) {
            if (j.type != Json::Type::Object) continue;
            const std::string id = j.String("id", "");
            const ItemDef* def = db.Find(id);
            if (!def) {
                Log::Warn("Unknown item id in profile: %s", id.c_str());
                continue;
            }
            ItemInstance inst;
            inst.id = id;
            inst.count = static_cast<int>(j.Number("count", 1));
            inst.x = static_cast<int>(j.Number("x", 0));
            inst.y = static_cast<int>(j.Number("y", 0));
            inst.rotated = j.Bool("rotated", false);
            if (!meta.stash.CanPlace(*def, inst.x, inst.y, inst.rotated)) {
                meta.stash.AutoPlace(*def);
            } else {
                meta.stash.MutableItems().push_back(std::move(inst));
            }
        }
    }
    Log::Info("Loaded profile: %d rubles, %zu stash stacks, %d/%d raids extracted",
              meta.rubles, meta.stash.Items().size(),
              meta.raids_extracted, meta.raids_total);
    return true;
}

bool SaveMetaState(const char* path, const MetaState& meta) {
    std::string out;
    out.reserve(4096);
    out += "{\"version\":1,\"rubles\":" + std::to_string(meta.rubles) +
           ",\"raids_total\":" + std::to_string(meta.raids_total) +
           ",\"raids_extracted\":" + std::to_string(meta.raids_extracted) +
           ",\"raids_dead\":" + std::to_string(meta.raids_dead) +
           ",\"last_value\":" + std::to_string(meta.last_value) +
           ",\"last_result\":\"" + EscapeJson(meta.last_result) + "\",\"stash\":[";
    for (std::size_t i = 0; i < meta.stash.Items().size(); ++i) {
        const ItemInstance& it = meta.stash.Items()[i];
        if (i > 0) out.push_back(',');
        out += "{\"id\":\"" + EscapeJson(it.id) +
               "\",\"count\":" + std::to_string(it.count) +
               ",\"x\":" + std::to_string(it.x) +
               ",\"y\":" + std::to_string(it.y) +
               ",\"rotated\":" + (it.rotated ? "true" : "false") + "}";
    }
    out += "]}";
    return AtomicWriteFile(path, out);
}

void BeginRaid(MetaState& meta, RaidState& raid, const ItemDatabase& db,
               const RaidConfig& cfg, const char* profile_path) {
    meta.raids_total++;
    raid.cfg = &cfg;
    raid.phase = RaidPhase::InRaid;
    raid.max_hp = cfg.player_hp;
    raid.hp = cfg.player_hp;
    raid.extract_timer = 0.0f;
    raid.heal_timer = 0.0f;
    raid.damage_flash = 0.0f;
    raid.searched_count = 0;
    raid.backpack.Init(8, 6, db);
    BuildRaidContainers(cfg, raid.containers);

    // Bring stash items into the raid; they are lost on death and returned on extraction.
    std::vector<ItemInstance> brought = meta.stash.Items();
    meta.stash.Clear();
    for (const ItemInstance& it : brought) {
        const ItemDef* def = db.Find(it.id);
        if (!def) continue;
        if (raid.backpack.AutoPlace(*def)) {
            for (int c = 1; c < it.count; ++c) raid.backpack.AutoPlace(*def);
        } else {
            meta.stash.AutoPlace(*def);
        }
    }
    // Anti-softlock: guarantee at least one medkit if the stash is empty.
    if (raid.backpack.FindFirst("medkit") < 0) {
        const ItemDef* medkit = db.Find("medkit");
        if (medkit && raid.backpack.AutoPlace(*medkit)) {
            Log::Info("Free issue: 1x MEDKIT");
        }
    }
    SaveMetaState(profile_path, meta);
    Log::Info("Raid #%d started: brought %zu stacks", meta.raids_total,
              raid.backpack.Items().size());
}

void FinishRaid(MetaState& meta, RaidState& raid, const ItemDatabase& db,
                const char* profile_path) {
    if (raid.phase == RaidPhase::Extracted) {
        const int value = raid.backpack.TotalValue(db);
        int returned = 0;
        for (const ItemInstance& it : raid.backpack.Items()) {
            const ItemDef* def = db.Find(it.id);
            if (!def) continue;
            for (int c = 0; c < it.count; ++c) {
                if (meta.stash.AutoPlace(*def)) ++returned;
            }
        }
        meta.rubles += value;
        meta.last_value = value;
        meta.last_result = "EXTRACTED";
        meta.raids_extracted++;
        Log::Info("EXTRACTED: +%d rubles, %d items returned to stash (stash now %zu stacks)",
                  value, returned, meta.stash.Items().size());
    } else if (raid.phase == RaidPhase::Dead) {
        meta.last_value = 0;
        meta.last_result = "KIA";
        meta.raids_dead++;
        Log::Info("KIA: carried loadout lost; stash has %zu stacks",
                  meta.stash.Items().size());
    }
    raid.backpack.Clear();
    SaveMetaState(profile_path, meta);
}

} // namespace tl
