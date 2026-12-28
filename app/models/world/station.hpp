#pragma once
#include <string>
#include <vector>

// Datos de la base del jugador (tablas base_level, base_limit, base_level_cost, station_type, station_level, station_build_cost, station_output y plantable).
// Todo lo que cambia con el nivel (cuántas construcciones caben, qué cuestan, cuánto producen) vive en la base de datos: el código solo lo aplica.

struct MaterialCost {
    int materialId = -1;
    int quantity = 0;
};

// Lo que mejora una estación al subir a un nivel: huecos de planta, y cuánto más produce y cuánto menos tarda (multiplicadores).
struct StationLevel {
    int level = 1;
    int slots = 1;           // plantas / árboles que caben en la estación a ese nivel
    float yield = 1.0f;      // multiplicador de lo que se recolecta
    float time = 1.0f;       // multiplicador del tiempo de cada trabajo (menor que 1 = más rápido)
    std::vector<MaterialCost> cost; // lo que cuesta subir a este nivel desde el anterior
};

// Qué puede producir una estación (mina: roca, carbón, hierro) y desde qué nivel de la estación.
struct StationOutput {
    int nodeId = -1;
    int minLevel = 1;
};

// Categoría del menú de construcción: solo nombre e icono.
struct StationCategory {
    int id = 0;
    std::string name, sprite;
};

// Un tipo de estación: parcela de cultivo, parcela de árboles o mina.
struct StationType {
    enum class Role { CROP, TREE, MINE, INCUBATOR };
    int id = -1;
    std::string name;
    std::string description;
    Role role = Role::CROP;
    int skillId = -1;        // habilidad de los pokémon que trabajan en ella
    float size = 3.0f;       // lado de la estación (m)
    float slotSize = 1.5f;   // lado de cada hueco de planta
    int slotColumns = 1;     // los huecos se reparten en una cuadrícula con estas columnas
    float reach = 1.9f;      // distancia a la que el jugador siembra en un hueco
    int categoryId = 0;      // categoría del menú de construcción (tabla station_category)
    std::string sprite;      // icono del artículo (assets/sprites/build/...)
    int gridW = 1, gridD = 1; // casillas que ocupa en la cuadrícula del modo construcción (ancho x fondo)
    int buildPrice = 0;      // construirla cuesta solo pokémonedas (las mejoras sí piden materiales)
    std::vector<StationLevel> levels;
    std::vector<StationOutput> outputs;

    int maxLevel() const { return static_cast<int>(levels.size()); }
    const StationLevel* at(int level) const { return level >= 1 && level <= maxLevel() ? &levels[static_cast<size_t>(level - 1)] : nullptr; }
    int maxSlots() const { if (role == Role::INCUBATOR) return 0; if (plants()) return 1; /* parcela única: subir de nivel no añade huecos */ int slots = 1; for (const StationLevel& l : levels) slots = slots < l.slots ? l.slots : slots; return slots; }
    bool plants() const { return role == Role::CROP || role == Role::TREE; } // se siembra (cultivos y árboles) en lugar de extraer
};

// Un nivel de la base: cuántos pokémon trabajan en ella, cuántas estaciones de cada tipo caben y lo que cuesta llegar a él.
struct BaseLevel {
    int level = 0;
    int workers = 2;
    std::vector<std::pair<int, int>> limits; // (tipo de estación, cuántas caben en total a este nivel)
    std::vector<MaterialCost> cost;          // lo que cuesta subir a este nivel desde el anterior
    int limitOf(int stationTypeId) const { for (const auto& l : limits) if (l.first == stationTypeId) return l.second; return 0; }
};

// Qué se puede sembrar en cada tipo de estación (tabla plantable).
struct Plantable {
    int nodeId = -1;
    int stationTypeId = -1;
    int seedMaterialId = -1; // material de sus semillas (-1: se siembra el propio producto)
    bool fruit = false;      // árbol frutal: no se tala, da fruta
    int growSeconds = 0;     // 0 = el que tenga el nodo
    int stages = 0;          // etapas de crecimiento con modelo 3D (0 = se dibuja con bloques)
    int minLevel = 1;        // nivel de la estación a partir del cual se puede plantar
};

// Qué puede pedir el tablón de encargos de la base (tabla base_order): un material, desde qué nivel de la base y entre cuántas unidades.
struct BaseOrderType {
    int materialId = -1;
    int minBaseLevel = 0;
    int minQty = 1;
    int maxQty = 1;
};
