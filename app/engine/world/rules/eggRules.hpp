#pragma once
#include <algorithm>
#include <set>
#include <vector>
#include "../../../models/gameData.hpp"
#include "../../../utils/core/randomUtil.hpp"

// Huevos pokémon: hay uno por cada rareza capturable (todas menos la legendaria). Los huevos que lleva el jugador eclosionan al andar: el más barato de los que tiene es el que se
// incuba, y necesita tantos metros por rareza como diga el ajuste egg.meters_per_rarity (un huevo común, 1 vez ese valor; uno excepcional, 6). Del huevo sale un pokémon de nivel 1 de su
// misma rareza que sea la primera etapa de su línea (sin pre-evolución). Lógica pura.
namespace EggRules {
    constexpr float DEFAULT_METERS_PER_RARITY = 250.0f;
    constexpr float MAX_STEP = 2.5f; // un salto mayor entre fotogramas (teletransporte, portal) no cuenta como andar

    inline float hatchMeters(const GameData& data, int rarityId) { return data.setting("egg.meters_per_rarity", DEFAULT_METERS_PER_RARITY) * static_cast<float>((std::max)(rarityId, 1)); }

    // El huevo que se incuba ahora: el de menor id que se tenga. nullptr si no hay ninguno.
    template <typename Inventory>
    const Item* incubating(const GameData& data, const Inventory& inventory) {
        const Item* best = nullptr;
        for (const Item& item : data.items) if (item.category == ItemCategory::EGG && inventory.count(item.id) > 0 && (!best || item.id < best->id)) best = &item;
        return best;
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
