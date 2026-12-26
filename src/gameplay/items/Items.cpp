#include "gameplay/items/Items.h"
#include "core/Json.h"
#include "core/Log.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <numeric>

namespace tl {
namespace {

unsigned NextRng(unsigned& rng) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

} // namespace

const ItemDef* ItemDatabase::Find(const std::string& id) const {
    for (const ItemDef& d : defs) {
        if (d.id == id) return &d;
    }
    return nullptr;
}

std::vector<std::string> ItemDatabase::Roll(const std::string& table_name, unsigned& rng) const {
    std::vector<std::string> out;
    auto it = tables.find(table_name);
    if (it == tables.end()) return out;
    const LootTable& table = it->second;
    const int total_weight = std::accumulate(
        table.entries.begin(), table.entries.end(), 0,
        [](int acc, const LootEntry& e) { return acc + std::max(0, e.weight); });
    if (total_weight <= 0) return out;

    for (int r = 0; r < table.rolls; ++r) {
        int ticket = static_cast<int>(NextRng(rng) % static_cast<unsigned>(total_weight));
        for (const LootEntry& e : table.entries) {
            ticket -= std::max(0, e.weight);
            if (ticket < 0) {
                out.push_back(e.id);
                break;
            }
        }
    }
    return out;
}

bool LoadItemDatabase(const char* path, ItemDatabase& db) {
    std::ifstream fp(path);
    if (!fp) {
        Log::Error("Cannot open item database %s", path);
        return false;
    }
    const std::string text((std::istreambuf_iterator<char>(fp)), std::istreambuf_iterator<char>());
    Json json;
    if (!json.Parse(text) || json.type != Json::Type::Object) {
        Log::Error("Invalid item database JSON: %s", path);
        return false;
    }
    const int version = static_cast<int>(json.Number("version", 0));
    if (version != 1) {
        Log::Error("Unsupported item database version %d", version);
        return false;
    }
    const Json* items = json.Find("items");
    if (!items || items->type != Json::Type::Array) return false;
    db.defs.clear();
    for (const Json& j : items->array) {
        if (j.type != Json::Type::Object) continue;
        ItemDef d;
        d.id = j.String("id", "");
        if (d.id.empty()) continue;
        d.name = j.String("name", d.id);
        d.rarity = j.String("rarity", "common");
        d.value = static_cast<int>(j.Number("value", 0));
        d.w = std::clamp(static_cast<int>(j.Number("w", 1)), 1, 8);
        d.h = std::clamp(static_cast<int>(j.Number("h", 1)), 1, 8);
        d.stack = std::clamp(static_cast<int>(j.Number("stack", 1)), 1, 99);
        d.weight = static_cast<float>(j.Number("weight", 0.0));
        const Json* col = j.Find("color");
        if (col && col->type == Json::Type::Array && col->array.size() >= 3) {
            d.color = {static_cast<float>(col->array[0].number),
                       static_cast<float>(col->array[1].number),
                       static_cast<float>(col->array[2].number)};
        }
        db.defs.push_back(std::move(d));
    }

    const Json* tables = json.Find("loot_tables");
    if (tables && tables->type == Json::Type::Object) {
        db.tables.clear();
        for (const auto& kv : tables->object) {
            if (kv.second.type != Json::Type::Object) continue;
            LootTable t;
            t.rolls = std::clamp(static_cast<int>(kv.second.Number("rolls", 1)), 0, 16);
            const Json* entries = kv.second.Find("entries");
            if (!entries || entries->type != Json::Type::Array) continue;
            for (const Json& e : entries->array) {
                if (e.type != Json::Type::Object) continue;
                LootEntry le;
                le.id = e.String("id", "");
                le.weight = std::max(0, static_cast<int>(e.Number("weight", 1)));
                if (!le.id.empty() && le.weight > 0) t.entries.push_back(std::move(le));
            }
            db.tables[kv.first] = std::move(t);
        }
    }
    Log::Info("Loaded %zu item definitions, %zu loot tables",
              db.defs.size(), db.tables.size());
    return true;
}

} // namespace tl
