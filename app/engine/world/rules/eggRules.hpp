#pragma once
#include <algorithm>
#include <set>
#include <vector>
#include "../../../models/gameData.hpp"
#include "../../../utils/core/randomUtil.hpp"

// Huevos pokémon: hay uno por cada rareza capturable (todas menos la legendaria). Se eclosionan en la incubadora del inicio (state/eggIncubator.hpp). Del huevo sale un pokémon de
// nivel 1 de su misma rareza que sea la primera etapa de su línea (sin pre-evolución). Lógica pura.
namespace EggRules {
    // Los huevos que tiene el jugador, de menor a mayor rareza.
    template <typename Inventory>
    std::vector<const Item*> owned(const GameData& data, const Inventory& inventory) {
        std::vector<const Item*> eggs;
        for (const Item& item : data.items) if (item.category == ItemCategory::EGG && inventory.count(item.id) > 0) eggs.push_back(&item);
        std::sort(eggs.begin(), eggs.end(), [](const Item* a, const Item* b) { return a->typeId < b->typeId; });
        return eggs;
    }

    // Especie que sale de un huevo de esa rareza: al azar entre las de esa rareza que no vienen de otra por evolución. nullptr si no hay ninguna.
    inline const PokemonSpecies* hatch(const GameData& data, int rarityId) {
        std::set<int> evolved;
        for (const PokemonSpecies& species : data.species) for (const Evolution& e : species.evolutions) evolved.insert(e.toId);
        std::vector<const PokemonSpecies*> options;
        for (const PokemonSpecies& species : data.species) if (species.rarityId == rarityId && !evolved.count(species.id) && !data.legendary(species)) options.push_back(&species);
        if (options.empty()) return nullptr;
        return options[static_cast<size_t>(RandomUtil::integer(0, static_cast<int>(options.size()) - 1))];
    }
}
