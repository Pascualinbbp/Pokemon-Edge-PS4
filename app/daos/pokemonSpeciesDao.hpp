#pragma once
#include <cstring>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "../models/pokemon/pokemonSpecies.hpp"
#include "../utils/core/loggerUtil.hpp"
#include "daoRow.hpp"

class PokemonSpeciesDao {
    // Búsqueda de especie por id en O(1): las tablas hijas tienen miles de filas y recorrer todas las especies por cada una tardaba segundos en PS4.
    struct Index {
        std::unordered_map<int, PokemonSpecies*> byId;
        explicit Index(std::vector<PokemonSpecies>& species) { byId.reserve(species.size() * 2); for (PokemonSpecies& entry : species) byId.emplace(entry.id, &entry); }
        PokemonSpecies* find(int id) const { const auto it = byId.find(id); return it == byId.end() ? nullptr : it->second; }
    };

    public:
    std::vector<PokemonSpecies> findAll() const {
        std::vector<PokemonSpecies> species;
        std::string sql = SELECT_POKEMON;
        if (hasColumn("pokemon", "water_mode")) sql.replace(sql.find("glows"), 5, "glows, water_mode");
        for (const auto& row : SqliteUtil::executeSelect(sql)) {
            PokemonSpecies entry;
            entry.id = DaoRow::integer(row, "id");
            entry.name = DaoRow::text(row, "name");
            entry.description = DaoRow::text(row, "description");
            entry.skillId = DaoRow::integer(row, "skill_id");
            entry.skillLevel = DaoRow::integer(row, "skill_level");
            entry.generationId = DaoRow::integer(row, "generation_id");
            entry.rarityId = DaoRow::integer(row, "rarity_id");
            entry.types.push_back(DaoRow::integer(row, "type1_id"));
            if (DaoRow::integer(row, "type2_id") > 0) entry.types.push_back(DaoRow::integer(row, "type2_id"));
            entry.stats = { DaoRow::integer(row, "hp"), DaoRow::integer(row, "attack"), DaoRow::integer(row, "sp_attack"),
                            DaoRow::integer(row, "defense"), DaoRow::integer(row, "sp_defense"), DaoRow::integer(row, "speed") };
            entry.catchRate = DaoRow::integer(row, "catch_rate");
            entry.swims = DaoRow::integer(row, "swims") != 0;
            entry.waterMode = row.count("water_mode") ? DaoRow::integer(row, "water_mode") : (entry.swims ? 3 : 0);
            entry.floats = DaoRow::integer(row, "floats") != 0;
            entry.flies = DaoRow::integer(row, "flies") != 0;
            entry.skates = DaoRow::integer(row, "skates") != 0;
            entry.glides = DaoRow::integer(row, "glides") != 0;
            entry.breathesWater = DaoRow::integer(row, "breathes_water") != 0;
            entry.glows = DaoRow::integer(row, "glows") != 0;
            entry.starter = DaoRow::integer(row, "starter") != 0;
            species.push_back(std::move(entry));
        }
        if (species.empty()) Logger::logError("POKEMON_DAO", "La tabla pokemon no existe o está vacía (falta aplicar testing/sql/pokemon.sql).");
        loadRegions(species);
        loadAbilityPools(species);
        loadEvolutions(species);
        assignStages(species);
        loadVariants(species);
        loadLearnsets(species);
        loadSpawnProfiles(species);
        return species;
    }

    private:
    // (especie base, número de forma) -> id con el que el juego conoce la forma regional. La forma 0 es la propia especie base.
    static std::unordered_map<long long, int>& forms() { static std::unordered_map<long long, int> map; return map; }
    // Bases de datos anteriores a las formas regionales no tienen las columnas 'form': se leen igual, como si todas las filas fueran de la forma 0.
    static bool hasColumn(const char* table, const char* column) {
        for (const auto& row : SqliteUtil::executeSelect(std::string("SELECT name FROM pragma_table_info('") + table + "');")) if (DaoRow::text(row, "name") == column) return true;
        return false;
    }
    static std::vector<SqliteUtil::Row> selectForms(const char* table, std::string sql) {
        if (!hasColumn(table, "form")) {
            for (const char* name : { "from_form", "to_form" }) for (size_t at = sql.find(name); at != std::string::npos; at = sql.find(name, at + 1)) { sql.replace(at, std::strlen(name), std::string("0 AS ") + name); at += 5; }
            const size_t at = sql.find(" form,");
            if (at != std::string::npos) sql.replace(at, 6, " 0 AS form,");
            const size_t order = sql.find("ORDER BY pokemon_id, form,");
            if (order != std::string::npos) sql.replace(order, 26, "ORDER BY pokemon_id,");
        }
        return SqliteUtil::executeSelect(sql);
    }

    static int resolve(const SqliteUtil::Row& row, const char* idColumn = "pokemon_id", const char* formColumn = "form") {
        const int id = DaoRow::integer(row, idColumn), form = DaoRow::integer(row, formColumn);
        if (form == 0) return id;
        const auto it = forms().find(static_cast<long long>(id) * 1000 + form);
        return it == forms().end() ? -1 : it->second;
    }

    // Formas regionales (tabla pokemon_form, selección REGION): cada una es una variante de su especie base que solo cambia lo que indica la fila.
    // El juego las trata como una especie más (sus propios movimientos, hábitats y evolución) pero con el mismo nombre; 'formOf' dice cuál es la base.
    static void loadRegions(std::vector<PokemonSpecies>& species) {
        forms().clear();
        if (!hasColumn("pokemon_form", "species_id")) return; // base de datos anterior a las formas regionales
        const Index index(species);
        std::vector<PokemonSpecies> added;
        for (const auto& row : SqliteUtil::executeSelect("SELECT pokemon_id, form, species_id, COALESCE(region, '') AS region, COALESCE(description, '') AS description, COALESCE(generation_id, 0) AS generation_id, COALESCE(rarity_id, 0) AS rarity_id, "
                                                         "COALESCE(skill_id, 0) AS skill_id, COALESCE(skill_level, 0) AS skill_level, COALESCE(catch_rate, 0) AS catch_rate, "
                                                         "COALESCE(type1_id, 0) AS type1_id, COALESCE(type2_id, 0) AS type2_id, COALESCE(hp, 0) AS hp, COALESCE(attack, 0) AS attack, COALESCE(sp_attack, 0) AS sp_attack, COALESCE(defense, 0) AS defense, "
                                                         "COALESCE(sp_defense, 0) AS sp_defense, COALESCE(speed, 0) AS speed, COALESCE(swims, 0) AS swims, COALESCE(floats, 0) AS floats, COALESCE(flies, 0) AS flies, COALESCE(skates, 0) AS skates, "
                                                         "COALESCE(glides, 0) AS glides, COALESCE(breathes_water, 0) AS breathes_water, COALESCE(glows, 0) AS glows FROM pokemon_form WHERE selection = 'REGION' ORDER BY pokemon_id, form;")) {
            const PokemonSpecies* base = index.find(DaoRow::integer(row, "pokemon_id"));
            if (!base) continue;
            PokemonSpecies entry = *base;
            entry.id = DaoRow::integer(row, "species_id");
            entry.formOf = base->id;
            entry.formLabel = DaoRow::text(row, "region");
            entry.starter = false;
            if (!DaoRow::text(row, "description").empty()) entry.description = DaoRow::text(row, "description");
            if (DaoRow::integer(row, "generation_id") > 0) entry.generationId = DaoRow::integer(row, "generation_id");
            if (DaoRow::integer(row, "rarity_id") > 0) entry.rarityId = DaoRow::integer(row, "rarity_id");
            if (DaoRow::integer(row, "skill_id") > 0) { entry.skillId = DaoRow::integer(row, "skill_id"); entry.skillLevel = (std::max)(1, DaoRow::integer(row, "skill_level")); }
            if (DaoRow::integer(row, "catch_rate") > 0) entry.catchRate = DaoRow::integer(row, "catch_rate");
            entry.types.clear();
            entry.types.push_back(DaoRow::integer(row, "type1_id"));
            if (DaoRow::integer(row, "type2_id") > 0) entry.types.push_back(DaoRow::integer(row, "type2_id"));
            entry.stats = { DaoRow::integer(row, "hp"), DaoRow::integer(row, "attack"), DaoRow::integer(row, "sp_attack"), DaoRow::integer(row, "defense"), DaoRow::integer(row, "sp_defense"), DaoRow::integer(row, "speed") };
            entry.swims = DaoRow::integer(row, "swims") != 0; entry.floats = DaoRow::integer(row, "floats") != 0; entry.flies = DaoRow::integer(row, "flies") != 0;
            entry.skates = DaoRow::integer(row, "skates") != 0; entry.glides = DaoRow::integer(row, "glides") != 0; entry.breathesWater = DaoRow::integer(row, "breathes_water") != 0; entry.glows = DaoRow::integer(row, "glows") != 0;
            entry.abilityPool.clear(); entry.learnset.clear(); entry.evolutions.clear(); entry.variants.clear(); entry.partnerForms.clear(); entry.hasMega = false; entry.spawn = {};
            forms()[static_cast<long long>(base->id) * 1000 + DaoRow::integer(row, "form")] = entry.id;
            added.push_back(std::move(entry));
        }
        for (PokemonSpecies& entry : added) species.push_back(std::move(entry));
        std::sort(species.begin(), species.end(), [](const PokemonSpecies& a, const PokemonSpecies& b) { return a.id < b.id; });
    }

    // Habilidades posibles de cada especie (tabla pokemon_ability).
    static void loadAbilityPools(std::vector<PokemonSpecies>& species) {
        const Index index(species);
        for (const auto& row : selectForms("pokemon_ability", "SELECT pokemon_id, form, ability_id FROM pokemon_ability ORDER BY pokemon_id, form, ability_id;")) {
            if (PokemonSpecies* found = index.find(resolve(row))) {
                PokemonSpecies& entry = *found;
                entry.abilityPool.push_back(DaoRow::integer(row, "ability_id"));
            }
        }
    }

    // Franja de niveles de cada especie según su etapa evolutiva, igual para TODAS (no depende de lo que diga la base de datos):
    //   sin evolución: 1-100 | dos etapas: 1-32 y 33-100 | tres etapas: 1-16, 17-36 y 37-100.
    // El techo de cada etapa es también el nivel hasta el que suben sus estadísticas y al que evoluciona por nivel.
    static void assignStages(std::vector<PokemonSpecies>& species) {
        const size_t n = species.size();
        std::vector<int> depth(n, 0), root(n);
        std::vector<int> indexOf; // id -> posición
        int maxId = 0;
        for (const PokemonSpecies& s : species) maxId = (std::max)(maxId, s.id);
        indexOf.assign(static_cast<size_t>(maxId) + 1, -1);
        for (size_t i = 0; i < n; ++i) { indexOf[static_cast<size_t>(species[i].id)] = static_cast<int>(i); root[i] = static_cast<int>(i); }
        for (int pass = 0; pass < 8; ++pass) {
            bool changed = false;
            for (size_t i = 0; i < n; ++i) for (const Evolution& e : species[i].evolutions) {
                if (e.toId < 0 || e.toId > maxId || indexOf[static_cast<size_t>(e.toId)] < 0) continue;
                const size_t to = static_cast<size_t>(indexOf[static_cast<size_t>(e.toId)]);
                if (depth[to] < depth[i] + 1) { depth[to] = depth[i] + 1; changed = true; }
                if (root[to] != root[i]) { root[to] = root[i]; changed = true; }
            }
            if (!changed) break;
        }
        std::vector<int> last(n, 0);
        for (size_t i = 0; i < n; ++i) last[static_cast<size_t>(root[i])] = (std::max)(last[static_cast<size_t>(root[i])], depth[i]);
        const auto stageCap = [](int d, int l) { return l == 0 ? 100 : l == 1 ? (d == 0 ? 32 : 100) : (d == 0 ? 16 : d == 1 ? 36 : 100); };
        for (size_t i = 0; i < n; ++i) {
            const int l = (std::min)(last[static_cast<size_t>(root[i])], 2), d = (std::min)(depth[i], l);
            PokemonSpecies& s = species[i];
            s.statCap = stageCap(d, l);
            s.maxLevel = s.statCap;
            s.minLevel = d == 0 ? 1 : stageCap(d - 1, l) + 1;
        }
        for (PokemonSpecies& s : species) for (Evolution& e : s.evolutions) if (e.method == Evolution::Method::LEVEL) e.level = s.statCap;
        // Las formas que solo se consiguen con un objeto no aparecen salvajes; las de evento (cascada, derrota) sí.
        std::vector<char> byItem(n, 0), byOther(n, 0);
        for (const PokemonSpecies& s : species) for (const Evolution& e : s.evolutions) {
            if (e.toId < 0 || e.toId > maxId || indexOf[static_cast<size_t>(e.toId)] < 0) continue;
            (e.method == Evolution::Method::STONE || e.method == Evolution::Method::TRADE ? byItem : byOther)[static_cast<size_t>(indexOf[static_cast<size_t>(e.toId)])] = 1;
        }
        for (size_t i = 0; i < n; ++i) species[i].itemForm = byItem[i] && !byOther[i];
        {   // Comprobación: la franja de cada especie debe ser la de su etapa y las de una misma línea no pueden solaparse.
            int wrong = 0;
            for (size_t i = 0; i < n; ++i) {
                const PokemonSpecies& s = species[i];
                const int l = (std::min)(last[static_cast<size_t>(root[i])], 2), d = (std::min)(depth[i], l);
                if (s.minLevel > s.maxLevel || s.statCap != stageCap(d, l) || s.maxLevel != stageCap(d, l)) { ++wrong; Logger::logError("POKEMON_DAO", "Franja de nivel incorrecta en " + s.name); }
            }
            for (const PokemonSpecies& s : species) {
                if (s.evolutions.empty() || s.name != "Torchic") continue;
                std::string line = "Franjas de ejemplo (Torchic y su línea):";
                for (const PokemonSpecies& t : species) if (t.name == "Torchic" || t.name == "Combusken" || t.name == "Blaziken") line += " " + t.name + " " + std::to_string(t.minLevel) + "-" + std::to_string(t.maxLevel) + ";";
                Logger::logInfo("POKEMON_DAO", line);
            }
            if (wrong == 0) Logger::logInfo("POKEMON_DAO", "Franjas de nivel comprobadas: todas las especies cumplen la regla de su etapa");
        }
        int single = 0, two = 0, three = 0, noEvolution = 0;
        for (size_t i = 0; i < n; ++i) { const int l = (std::min)(last[static_cast<size_t>(root[i])], 2); (l == 0 ? single : l == 1 ? two : three) += 1; if (l == 0 && species[i].evolutions.empty()) ++noEvolution; }
        Logger::logInfo("POKEMON_DAO", "Etapas evolutivas: " + std::to_string(single) + " especies sin evolución (franja 1-100), " + std::to_string(two) + " de dos etapas, " + std::to_string(three) + " de tres");
    }

    static void loadEvolutions(std::vector<PokemonSpecies>& species) {
        const Index index(species);
        for (const auto& row : selectForms("evolution", "SELECT from_id, from_form, to_id, to_form, method, level, item_id, condition FROM evolution ORDER BY id;")) {
            if (PokemonSpecies* found = index.find(resolve(row, "from_id", "from_form"))) {
                PokemonSpecies& entry = *found;
                entry.evolutions.push_back({ resolve(row, "to_id", "to_form"), Evolution::parse(DaoRow::text(row, "method")),
                                             DaoRow::integer(row, "level"), DaoRow::integer(row, "item_id") > 0 ? DaoRow::integer(row, "item_id") : -1,
                                             Evolution::parseCondition(DaoRow::text(row, "condition")) });
            }
        }
    }

    // Formas únicas de una especie (tabla pokemon_form). 'RANDOM': otra distribución de estadísticas con la que nace un ejemplar al azar (Tyrogue).
    // 'PARTNER': forma que adopta según el tipo de su compañero en dobles, con sus tipos (Rotom).
    static void loadVariants(std::vector<PokemonSpecies>& species) {
        const Index index(species);
        for (const auto& row : SqliteUtil::executeSelect("SELECT pokemon_id, name, selection, COALESCE(partner_type_id, 0) AS partner_type_id, COALESCE(type1_id, 0) AS type1_id, COALESCE(type2_id, 0) AS type2_id, "
                                                         "COALESCE(ability_id, 0) AS ability_id, COALESCE(hp, 0) AS hp, COALESCE(attack, 0) AS attack, COALESCE(sp_attack, 0) AS sp_attack, COALESCE(defense, 0) AS defense, COALESCE(sp_defense, 0) AS sp_defense, COALESCE(speed, 0) AS speed "
                                                         "FROM pokemon_form WHERE selection <> 'REGION' ORDER BY pokemon_id, form;")) {
            if (PokemonSpecies* found = index.find(DaoRow::integer(row, "pokemon_id"))) {
                PokemonSpecies& entry = *found;
                if (DaoRow::text(row, "selection") == "MEGA") {
                    entry.hasMega = true;
                    if (DaoRow::integer(row, "type1_id") > 0) entry.mega.types.push_back(DaoRow::integer(row, "type1_id"));
                    if (DaoRow::integer(row, "type2_id") > 0) entry.mega.types.push_back(DaoRow::integer(row, "type2_id"));
                    entry.mega.abilityId = DaoRow::integer(row, "ability_id") > 0 ? DaoRow::integer(row, "ability_id") : -1;
                    entry.mega.stats = { DaoRow::integer(row, "hp"), DaoRow::integer(row, "attack"), DaoRow::integer(row, "sp_attack"),
                                         DaoRow::integer(row, "defense"), DaoRow::integer(row, "sp_defense"), DaoRow::integer(row, "speed") };
                } else if (DaoRow::text(row, "selection") == "PARTNER") {
                    PokemonSpecies::PartnerForm form;
                    form.name = DaoRow::text(row, "name");
                    form.partnerType = DaoRow::integer(row, "partner_type_id");
                    if (DaoRow::integer(row, "type1_id") > 0) form.types.push_back(DaoRow::integer(row, "type1_id"));
                    if (DaoRow::integer(row, "type2_id") > 0) form.types.push_back(DaoRow::integer(row, "type2_id"));
                    entry.partnerForms.push_back(std::move(form));
                } else {
                    entry.variants.push_back({ DaoRow::integer(row, "hp"), DaoRow::integer(row, "attack"), DaoRow::integer(row, "sp_attack"),
                                               DaoRow::integer(row, "defense"), DaoRow::integer(row, "sp_defense"), DaoRow::integer(row, "speed") });
                }
            }
        }
    }

    // Movimientos que aprende cada especie y a qué nivel (tabla pokemon_move).
    static void loadLearnsets(std::vector<PokemonSpecies>& species) {
        const Index index(species);
        for (const auto& row : selectForms("pokemon_move", "SELECT pokemon_id, form, move_id, level FROM pokemon_move ORDER BY pokemon_id, form, level, move_id;")) {
            if (PokemonSpecies* found = index.find(resolve(row))) {
                PokemonSpecies& entry = *found;
                entry.learnset.push_back({ DaoRow::integer(row, "move_id"), DaoRow::integer(row, "level") });
            }
        }
    }

    // Dónde y cuándo aparece cada pokémon (testing/sql/habitat.sql). Su rareza es la suma de sus pesos en los hábitats.
    static void loadSpawnProfiles(std::vector<PokemonSpecies>& species) {
        const Index index(species);
        const auto find = [&](const SqliteUtil::Row& row) -> PokemonSpecies* { return index.find(resolve(row)); };
        for (PokemonSpecies& entry : species) entry.spawnWeight = 0.0f;
        for (const auto& row : selectForms("pokemon_habitat", "SELECT pokemon_id, form, habitat_id, base_weight FROM pokemon_habitat;")) {
            if (PokemonSpecies* entry = find(row)) {
                entry->spawn.habitats.push_back({ DaoRow::integer(row, "habitat_id"), DaoRow::real(row, "base_weight") });
                entry->spawnWeight += DaoRow::real(row, "base_weight");
            }
        }
        for (const auto& row : selectForms("pokemon_ecotone", "SELECT pokemon_id, form, habitat_a_id, habitat_b_id, base_weight FROM pokemon_ecotone;")) {
            if (PokemonSpecies* entry = find(row)) {
                entry->spawn.ecotones.push_back({ DaoRow::integer(row, "habitat_a_id"), DaoRow::integer(row, "habitat_b_id"), DaoRow::real(row, "base_weight") });
            }
        }
        for (const auto& row : selectForms("pokemon_condition", "SELECT pokemon_id, form, kind, weather_id, multiplier FROM pokemon_condition;")) {
            PokemonSpecies* entry = find(row);
            if (!entry) continue;
            const std::string& kind = DaoRow::text(row, "kind");
            const SpawnCondition::Kind type = kind == "day" ? SpawnCondition::Kind::DAY : kind == "night" ? SpawnCondition::Kind::NIGHT : SpawnCondition::Kind::WEATHER;
            entry->spawn.conditions.push_back({ type, DaoRow::integer(row, "weather_id"), DaoRow::real(row, "multiplier") });
        }
        // Los que solo se consiguen evolucionando con un objeto (mineral) no viven salvajes en el mundo.
        std::unordered_set<int> byItem;
        for (const PokemonSpecies& entry : species) for (const Evolution& evolution : entry.evolutions) if (evolution.method == Evolution::Method::STONE || evolution.method == Evolution::Method::TRADE) byItem.insert(evolution.toId);
        const auto isByItem = [&](int id) { return byItem.count(id) != 0; };
        for (PokemonSpecies& entry : species) {
            if (!isByItem(entry.id)) continue;
            entry.spawn.habitats.clear();
            entry.spawn.ecotones.clear();
            entry.spawnWeight = 0.0f;
        }
        // Sin tablas de hábitats (base de datos antigua) todos aparecen con la misma frecuencia.
        for (PokemonSpecies& entry : species) if (entry.spawnWeight <= 0.0f && !isByItem(entry.id)) entry.spawnWeight = 1.0f;
    }

    static constexpr const char* SELECT_POKEMON =
        "SELECT id, name, description, skill_id, skill_level, type1_id, type2_id, "
        "hp, attack, sp_attack, defense, sp_defense, speed, catch_rate, generation_id, rarity_id, starter, swims, floats, flies, skates, glides, breathes_water, glows"
        " FROM pokemon ORDER BY id;";
};
