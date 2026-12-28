#pragma once
#include <algorithm>
#include <string>
#include <vector>
#include "spawnProfile.hpp"

// Estadísticas base de un pokémon, en el orden de la base de datos.
struct BaseStats {
    static constexpr int COUNT = 6;

    int hp = 0;
    int attack = 0;
    int spAttack = 0;
    int defense = 0;
    int spDefense = 0;
    int speed = 0;

    // Por índice (0 = PS, 1 = ataque, 2 = ataque especial, 3 = defensa, 4 = defensa especial, 5 = velocidad).
    int at(int index) const {
        const int values[COUNT] = { hp, attack, spAttack, defense, spDefense, speed };
        return values[index];
    }

    static const char* name(int index) {
        static constexpr const char* NAMES[COUNT] = { "PS", "Ataque", "At. esp.", "Defensa", "Def. esp.", "Velocidad" };
        return NAMES[index];
    }
};

// Cómo evoluciona un pokémon (tabla evolution).
struct Evolution {
    enum class Method { LEVEL, STONE, FAINT, WATERFALL, TRADE }; // TRADE: por intercambio (aún no existe el intercambio: esas formas no se consiguen todavía)
    // Condición extra (solo LEVEL): depende de las estadísticas base de ese ejemplar (Tyrogue).
    enum class Condition { NONE, ATTACK_ABOVE_SP_ATTACK, SP_ATTACK_ABOVE_ATTACK, ATTACK_EQUALS_SP_ATTACK };
    int toId = -1;
    Method method = Method::LEVEL;
    int level = 0;       // LEVEL: nivel que hay que alcanzar; FAINT: nivel mínimo al ser derrotado
    int itemId = -1;     // STONE: piedra (id de item) que se usa
    Condition condition = Condition::NONE;

    static Condition parseCondition(const std::string& text) {
        return text == "ATTACK_ABOVE_SP_ATTACK" ? Condition::ATTACK_ABOVE_SP_ATTACK : text == "SP_ATTACK_ABOVE_ATTACK" ? Condition::SP_ATTACK_ABOVE_ATTACK :
               text == "ATTACK_EQUALS_SP_ATTACK" ? Condition::ATTACK_EQUALS_SP_ATTACK : Condition::NONE;
    }
    bool holds(const BaseStats& stats) const {
        switch (condition) {
            case Condition::ATTACK_ABOVE_SP_ATTACK:  return stats.attack > stats.spAttack;
            case Condition::SP_ATTACK_ABOVE_ATTACK:  return stats.spAttack > stats.attack;
            case Condition::ATTACK_EQUALS_SP_ATTACK: return stats.attack == stats.spAttack;
            default: return true;
        }
    }

    static Method parse(const std::string& text) {
        return text == "STONE" ? Method::STONE : text == "FAINT" ? Method::FAINT : text == "WATERFALL" ? Method::WATERFALL : text == "TRADE" ? Method::TRADE : Method::LEVEL;
    }
};

// Pokémon (tabla pokemon): todos sus datos en una fila.
struct PokemonSpecies {
    int id = -1;
    int formOf = -1;          // forma regional: id de la especie base (tabla pokemon_form, REGION); -1 = es la especie base
    std::string formLabel;    // región de la forma (Alola, Galar...)
    std::string name;
    std::string description;
    int skillId = -1;       // habilidad del mundo (talar, picar, regar...)
    int skillLevel = 1;     // y su nivel
    int abilityId = -1;     // habilidad por defecto (la primera de su lista)
    std::vector<int> abilityPool; // habilidades que puede tener un ejemplar (tabla pokemon_ability); cada uno sale con una sola de ellas
    std::vector<int> types; // uno o dos id de la tabla type
    BaseStats stats;
    std::vector<BaseStats> variants; // formas 'RANDOM' de la tabla pokemon_form (Tyrogue): distribuciones de estadísticas; cada ejemplar nace con una al azar; vacío = una sola
    struct PartnerForm { std::string name; int partnerType = 0; std::vector<int> types; };
    std::vector<PartnerForm> partnerForms; // formas 'PARTNER' (Rotom): la que adopta en dobles según el tipo de su compañero, con los tipos que tiene en esa forma
    struct MegaForm { std::vector<int> types; BaseStats stats; int abilityId = -1; };
    bool hasMega = false;     // puede megaevolucionar en combate (fila 'MEGA' de pokemon_form): otros tipos y/o habilidad y el reparto de estadísticas con la misma suma
    MegaForm mega;
    bool itemForm = false;    // solo se obtiene evolucionando con un objeto (piedra): nunca aparece salvaje
    int statCap = 0;          // nivel hasta el que suben sus estadísticas (el de evolución genérico de su etapa); por encima ya no suben. 0 = sin tope
    std::vector<std::pair<int, int>> learnset; // (id de movimiento, nivel) que aprende al subir de nivel; vacío = aprendizaje antiguo al azar
    SpawnProfile spawn;       // en qué hábitats y con qué condiciones aparece salvaje
    float spawnWeight = 1.0f; // frecuencia: suma de sus pesos en los hábitats (cuanto menor, más raro); la rellena el DAO
    int catchRate = 45;       // ratio de captura fijo de la especie (1..255)
    int minLevel = 1;         // nivel al aparecer salvaje
    int maxLevel = 1;
    int generationId = -1;    // generación (tabla generation)
    int rarityId = -1;        // rareza (tabla rarity)
    std::vector<Evolution> evolutions; // vacío = no evoluciona
    // Dónde puede estar respecto al agua (columna water_mode): 0 tierra, 1 anfibio (tierra o agua), 2 solo en la superficie del agua, 3 solo bajo el agua, 4 seco (ni se acerca al agua).
    int waterMode = 0;
    bool swims = false;       // acuático: solo aparece donde hay agua y se mueve por ella
    bool floats = false;      // levita sobre el suelo (regla del motor, no habilidad)
    bool flies = false;       // vuela
    bool skates = false;      // camina sobre la superficie del agua (como un zapatero): no se hunde ni bucea
    bool glides = false;      // planea: no despega, pero al caer o tirarse desde lo alto baja planeando
    bool breathesWater = false; // respira bajo el agua: con él en el equipo el jugador lleva una burbuja de aire
    bool glows = false;       // brilla en la oscuridad: con él fuera de la bola el jugador ve de noche y en cuevas
    bool starter = false;     // se puede elegir como pokémon inicial

    // Estadísticas base de un ejemplar (variant: 0..variants.size()-1, o -1/0 si la especie no tiene variantes) y nivel con el que cuentan.
    const BaseStats& statsFor(int variant) const { return variant >= 0 && static_cast<size_t>(variant) < variants.size() ? variants[static_cast<size_t>(variant)] : stats; }
    int statLevel(int level) const { return statCap > 0 ? (std::min)(level, statCap) : level; }

    // Evolución por nivel que corresponde a 'level'; si hay varias posibles, elige una según 'roll' (0..1). nullptr si no toca.
    const Evolution* levelEvolution(int level, float roll, int variant = 0) const {
        const auto ok = [&](const Evolution& e) { return e.method == Evolution::Method::LEVEL && level >= e.level && e.holds(statsFor(variant)); };
        int count = 0;
        for (const Evolution& evolution : evolutions) if (ok(evolution)) ++count;
        if (count == 0) return nullptr;
        int pick = (std::min)(static_cast<int>(roll * static_cast<float>(count)), count - 1);
        for (const Evolution& evolution : evolutions) {
            if (ok(evolution) && pick-- == 0) return &evolution;
        }
        return nullptr;
    }

    // Nivel que tiene en una habilidad del mundo (0 = no la tiene).
    int levelIn(int skill) const { return skill == skillId ? skillLevel : 0; }
};
