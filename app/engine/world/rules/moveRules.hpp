#pragma once
#include <algorithm>
#include <array>
#include <vector>
#include "../../../models/gameData.hpp"

// Movimientos de un pokémon: conoce como mucho MAX_KNOWN y aprende los de su lista de especie (tabla pokemon_move) al llegar a su nivel.
namespace MoveRules {
    inline constexpr int MAX_KNOWN = 4;
    using Slots = std::array<int, MAX_KNOWN>;

    inline bool contains(const std::vector<int>& list, int id) { return std::find(list.begin(), list.end(), id) != list.end(); }

    inline int known(const Slots& slots) { return static_cast<int>(std::count_if(slots.begin(), slots.end(), [](int id) { return id >= 0; })); }
    inline int freeSlot(const Slots& slots) { for (int i = 0; i < MAX_KNOWN; ++i) if (slots[i] < 0) return i; return -1; }
}
