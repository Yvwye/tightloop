#pragma once

#include "gameplay/items/Items.h"

#include <string>
#include <vector>

namespace tl {

struct ItemInstance {
    std::string id;
    int count = 1;
    int x = 0;
    int y = 0;
    bool rotated = false;
};

// Pure data + command interface: no UI dependency.
class GridInventory {
public:
    void Init(int cols, int rows, const ItemDatabase& db) {
        cols_ = cols;
        rows_ = rows;
        db_ = &db;
        items_.clear();
    }

    int Cols() const { return cols_; }
    int Rows() const { return rows_; }
    int Capacity() const { return cols_ * rows_; }
    const std::vector<ItemInstance>& Items() const { return items_; }
    std::vector<ItemInstance>& MutableItems() { return items_; }
    void Clear() { items_.clear(); }

    bool CanPlace(const ItemDef& def, int x, int y, bool rotated, int skip_index = -1) const;
    bool TryPlace(const ItemDef& def, int x, int y, bool rotated);
    bool AutoPlace(const ItemDef& def);
    bool RemoveAt(int index);
    int FindFirst(const std::string& id) const;

    int UsedCells() const;
    int TotalValue(const ItemDatabase& db) const;
    float TotalWeight(const ItemDatabase& db) const;

private:
    static int WidthOf(const ItemDef& def, bool rotated) { return rotated ? def.h : def.w; }
    static int HeightOf(const ItemDef& def, bool rotated) { return rotated ? def.w : def.h; }

    int cols_ = 0;
    int rows_ = 0;
    const ItemDatabase* db_ = nullptr;
    std::vector<ItemInstance> items_;
};

} // namespace tl
