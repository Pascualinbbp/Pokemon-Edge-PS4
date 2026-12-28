#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "../../../models/gameData.hpp"
#include "../../../utils/core/randomUtil.hpp"

// Reglas de la base del jugador, todas leídas de la base de datos (ver models/world/station.hpp): cuántas estaciones caben, cuánto producen y cuánto cuestan.
namespace BaseRules {
    inline int workers(const GameData& data, int baseLevel) { const BaseLevel* l = data.baseLevel(baseLevel); return l ? l->workers : 2; }
    inline int limit(const GameData& data, int baseLevel, int stationTypeId) { const BaseLevel* l = data.baseLevel(baseLevel); return l ? l->limitOf(stationTypeId) : 0; }
    // Mayor cupo de un tipo en cualquier nivel: tamaño de la reserva de estaciones creadas al empezar.
    inline int maxLimit(const GameData& data, int stationTypeId) { int best = 0; for (const BaseLevel& l : data.baseLevels) best = (std::max)(best, l.limitOf(stationTypeId)); return best; }
    inline bool canUpgradeBase(const GameData& data, int baseLevel) { return baseLevel < data.maxBaseLevel() && data.baseLevel(baseLevel + 1); }
    inline const std::vector<MaterialCost>& upgradeBaseCost(const GameData& data, int baseLevel) { static const std::vector<MaterialCost> none; const BaseLevel* l = data.baseLevel(baseLevel + 1); return l ? l->cost : none; }

    inline bool canUpgradeStation(const StationType& type, int level) { return level < type.maxLevel(); }
    inline const std::vector<MaterialCost>& upgradeStationCost(const StationType& type, int level) { static const std::vector<MaterialCost> none; const StationLevel* l = type.at(level + 1); return l ? l->cost : none; }
    inline int slots(const StationType& type, int level) { if (type.plants()) return 1; const StationLevel* l = type.at(level); return l ? l->slots : 1; }
    inline float yield(const StationType& type, int level) { const StationLevel* l = type.at(level); return l ? l->yield : 1.0f; }
    inline float timeFactor(const StationType& type, int level) { const StationLevel* l = type.at(level); return l ? l->time : 1.0f; }

    // Materiales que da una estación de extracción a ese nivel (id de nodo).
    inline std::vector<int> outputs(const StationType& type, int level) {
        std::vector<int> list;
        for (const StationOutput& o : type.outputs) if (o.minLevel <= level) list.push_back(o.nodeId);
        return list;
    }
    inline bool outputAllowed(const StationType& type, int level, int nodeId) { const std::vector<int> list = outputs(type, level); return std::find(list.begin(), list.end(), nodeId) != list.end(); }

    // Cantidad con el multiplicador de cosecha de la estación: la parte decimal sale al azar (1,4 = 1 unidad y un 40 % de otra).
    inline int scaled(int amount, float multiplier) {
        const float exact = static_cast<float>(amount) * multiplier;
        const int whole = static_cast<int>(std::floor(exact));
        return whole + (RandomUtil::range(0.0f, 1.0f) < exact - static_cast<float>(whole) ? 1 : 0);
    }

    // Posición (relativa al centro, sin girar) del hueco 'index' de una estación: cuadrícula fija para los huecos del nivel máximo, así lo plantado no se mueve al subir de nivel.
    inline void slotOffset(const StationType& type, int index, float& x, float& z) {
        const int columns = type.slotColumns, total = type.maxSlots(), rows = (total + columns - 1) / columns;
        const int usedColumns = (std::min)(columns, total);
        const float pitch = type.size / static_cast<float>(columns);
        x = (static_cast<float>(index % columns) - (static_cast<float>(usedColumns) - 1.0f) * 0.5f) * pitch;
        z = (static_cast<float>(index / columns) - (static_cast<float>(rows) - 1.0f) * 0.5f) * pitch;
    }
}
