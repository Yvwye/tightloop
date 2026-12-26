#include "gameplay/inventory/GridInventory.h"

namespace tl {

bool GridInventory::CanPlace(const ItemDef& def, int x, int y, bool rotated,
                             int skip_index) const {
    if (!db_) return false;
    const int w = WidthOf(def, rotated);
    const int h = HeightOf(def, rotated);
    if (x < 0 || y < 0 || x + w > cols_ || y + h > rows_) return false;

    for (std::size_t i = 0; i < items_.size(); ++i) {
        if (static_cast<int>(i) == skip_index) continue;
        const ItemInstance& other = items_[i];
        const ItemDef* od = db_->Find(other.id);
        if (!od) continue;
        const int ow = WidthOf(*od, other.rotated);
        const int oh = HeightOf(*od, other.rotated);
        if (x < other.x + ow && x + w > other.x &&
            y < other.y + oh && y + h > other.y) {
            return false;
        }
    }
    return true;
}

bool GridInventory::TryPlace(const ItemDef& def, int x, int y, bool rotated) {
    if (!db_) return false;
    for (ItemInstance& it : items_) {
        if (it.id == def.id && it.count < def.stack) {
            ++it.count;
            return true;
        }
    }
    if (!CanPlace(def, x, y, rotated)) return false;
    items_.push_back({def.id, 1, x, y, rotated});
    return true;
}

bool GridInventory::AutoPlace(const ItemDef& def) {
    if (!db_) return false;
    for (ItemInstance& it : items_) {
        if (it.id == def.id && it.count < def.stack) {
            ++it.count;
            return true;
        }
    }
    for (int rot = 0; rot < 2; ++rot) {
        const bool rotated = (rot == 1);
        for (int y = 0; y < rows_; ++y) {
            for (int x = 0; x < cols_; ++x) {
                if (CanPlace(def, x, y, rotated)) {
                    items_.push_back({def.id, 1, x, y, rotated});
                    return true;
                }
            }
        }
    }
    return false;
}

bool GridInventory::RemoveAt(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= items_.size()) return false;
    items_.erase(items_.begin() + index);
    return true;
}

int GridInventory::FindFirst(const std::string& id) const {
    for (std::size_t i = 0; i < items_.size(); ++i) {
        if (items_[i].id == id) return static_cast<int>(i);
    }
    return -1;
}

int GridInventory::UsedCells() const {
    int cells = 0;
    if (!db_) return 0;
    for (const ItemInstance& it : items_) {
        const ItemDef* d = db_->Find(it.id);
        if (d) cells += d->w * d->h;
    }
    return cells;
}

int GridInventory::TotalValue(const ItemDatabase& db) const {
    int total = 0;
    for (const ItemInstance& it : items_) {
        const ItemDef* d = db.Find(it.id);
        if (d) total += d->value * it.count;
    }
    return total;
}

float GridInventory::TotalWeight(const ItemDatabase& db) const {
    float total = 0.0f;
    for (const ItemInstance& it : items_) {
        const ItemDef* d = db.Find(it.id);
        if (d) total += d->weight * static_cast<float>(it.count);
    }
    return total;
}

} // namespace tl
