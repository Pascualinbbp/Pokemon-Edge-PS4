#pragma once
#include <cmath>
#include "../../../models/pokemon/pokemonSpecies.hpp"
#include "../../../utils/core/randomUtil.hpp"
#include "statRules.hpp"

// Reglas de los pokémon individuales (nivel y variocolor).
namespace PokemonRules {
    inline constexpr float STARTER_SHINY_CHANCE = 0.1f; // % de que el inicial elegido sea variocolor (mínimo)
    inline constexpr float SHINY_CHANCE = 0.2f; // % de pokémon salvajes variocolor
    inline constexpr int STARTER_LEVEL = 5;

    inline constexpr float XP_BASE = 45.0f;      // experiencia de un pokémon para subir de nivel: XP_BASE * nivel ^ XP_EXPONENT
    inline constexpr float XP_EXPONENT = 1.7f;
    inline constexpr int BATTLE_XP_PER_LEVEL = 5; // experiencia por derrotar a un salvaje: BATTLE_XP_BASE + esto * su nivel
    inline constexpr int BATTLE_XP_BASE = 10;

    inline int xpToNext(int level) { return static_cast<int>(XP_BASE * std::pow(static_cast<float>(level), XP_EXPONENT)); }
    inline int battleXp(int wildLevel) { return BATTLE_XP_BASE + BATTLE_XP_PER_LEVEL * wildLevel; }

    // PS máximos según la fórmula de la serie (ver StatRules); sin IV ni EV son los de un pokémon "de fábrica" (salvajes y rivales).
    inline int maxHp(const PokemonSpecies& species, int level, int iv = 0, int ev = 0, int variant = 0) { return StatRules::hp(species.statsFor(variant).hp, species.statLevel(level), iv, ev); }

    inline bool rollShiny() { return RandomUtil::roll(SHINY_CHANCE); }

    // Nivel con el que aparece un pokémon salvaje de la especie.
    // Techo de la franja de nivel salvaje de su etapa: una etapa que evoluciona nunca pasa del nivel en que evoluciona (su tope de estadísticas), aunque la base de datos diga otra cosa.
    inline int bandTop(const PokemonSpecies& species) {
        return (std::max)(1, (species.statCap > 0 && species.statCap < 100) ? (std::min)(species.maxLevel, species.statCap) : species.maxLevel);
    }
    // Nivel de un salvaje: al azar dentro de la franja de su etapa.
    inline int rollLevel(const PokemonSpecies& species) { return RandomUtil::integer((std::min)(species.minLevel, bandTop(species)), bandTop(species)); }
    // Los pokémon de rareza Excepcional o mayor (los casi legendarios) van siempre solos: ni manadas ni alfas.
    inline bool solitary(const PokemonSpecies& species) { return species.rarityId >= 6; }
    // Nivel de un miembro de la manada que acompaña a un líder de nivel 'leaderLevel': 1 o 2 niveles por debajo si el líder es un alfa, en torno a él si no.
    inline int packMemberLevel(const PokemonSpecies& species, int leaderLevel, bool alphaLeads) {
        const int top = bandTop(species), low = (std::min)(species.minLevel, top);
        const int level = alphaLeads ? leaderLevel - RandomUtil::integer(1, 2) : leaderLevel + RandomUtil::integer(-2, 1);
        return (std::clamp)(level, low, top);
    }
    // El alfa de una manada: lo más alto que da su etapa.
    inline int alphaLevel(const PokemonSpecies& species) { return bandTop(species); }
}
