#pragma once
#include <algorithm>
#include <vector>
#include "../models/world/station.hpp"
#include "../utils/core/loggerUtil.hpp"
#include "daoRow.hpp"

// Carga la base del jugador: niveles de la base, tipos de estación con sus niveles/costes/producciones y lo que se puede sembrar.
class BaseDao {
    public:
    std::vector<BaseLevel> findLevels() const {
        std::vector<BaseLevel> levels;
        for (const auto& row : SqliteUtil::executeSelect("SELECT level, workers FROM base_level ORDER BY level;")) {
            BaseLevel level;
            level.level = DaoRow::integer(row, "level");
            level.workers = DaoRow::integer(row, "workers");
            levels.push_back(level);
        }
        for (const auto& row : SqliteUtil::executeSelect("SELECT level, station_type_id, max_count FROM base_limit ORDER BY level;")) {
            if (BaseLevel* level = find(levels, DaoRow::integer(row, "level"))) level->limits.push_back({ DaoRow::integer(row, "station_type_id"), DaoRow::integer(row, "max_count") });
        }
        for (const auto& row : SqliteUtil::executeSelect("SELECT level, material_id, quantity FROM base_level_cost ORDER BY level, material_id;")) {
            if (BaseLevel* level = find(levels, DaoRow::integer(row, "level"))) level->cost.push_back({ DaoRow::integer(row, "material_id"), DaoRow::integer(row, "quantity") });
        }
        if (levels.empty()) Logger::logError("BASE_DAO", "La tabla base_level no existe o está vacía (falta aplicar neon_v72.sql y neon_v73.sql).");
        return levels;
    }

    // Encargos posibles del tablón de la base. Sin la tabla base_order (base de datos antigua) se usan los dos materiales básicos.
    std::vector<BaseOrderType> findOrders() const {
        std::vector<BaseOrderType> orders;
        for (const auto& row : SqliteUtil::executeSelect("SELECT material_id, min_base_level, min_qty, max_qty FROM base_order ORDER BY id;")) {
            BaseOrderType o;
            o.materialId = DaoRow::integer(row, "material_id");
            o.minBaseLevel = DaoRow::integer(row, "min_base_level");
            o.minQty = (std::max)(1, DaoRow::integer(row, "min_qty"));
            o.maxQty = (std::max)(o.minQty, DaoRow::integer(row, "max_qty"));
            orders.push_back(o);
        }
        if (orders.empty()) { orders.push_back({ 1, 0, 6, 14 }); orders.push_back({ 2, 0, 6, 14 }); }
        return orders;
    }

    std::vector<StationType> findStations() const {
        std::vector<StationType> stations;
        for (const auto& row : SqliteUtil::executeSelect("SELECT id, name, description, role, COALESCE(skill_id, -1) AS skill_id, size, slot_size, slot_columns, reach, grid_w, grid_d, build_price, COALESCE(category_id, 0) AS category_id, COALESCE(sprite, '') AS sprite FROM station_type ORDER BY id;")) {
            StationType type;
            type.id = DaoRow::integer(row, "id");
            type.name = DaoRow::text(row, "name");
            type.description = DaoRow::text(row, "description");
            const std::string& role = DaoRow::text(row, "role");
            type.role = role == "TREE" ? StationType::Role::TREE : role == "MINE" ? StationType::Role::MINE : role == "INCUBATOR" ? StationType::Role::INCUBATOR : StationType::Role::CROP;
            type.skillId = DaoRow::integer(row, "skill_id");
            type.size = DaoRow::real(row, "size");
            type.slotSize = DaoRow::real(row, "slot_size");
            type.slotColumns = (std::max)(1, DaoRow::integer(row, "slot_columns"));
            if (type.role == StationType::Role::CROP || type.role == StationType::Role::TREE) { type.slotSize = type.size; type.slotColumns = 1; } // una única parcela que ocupa todo su espacio
            type.reach = DaoRow::real(row, "reach");
            type.gridW = (std::max)(1, DaoRow::integer(row, "grid_w"));
            type.gridD = (std::max)(1, DaoRow::integer(row, "grid_d"));
            type.buildPrice = (std::max)(0, DaoRow::integer(row, "build_price"));
            type.categoryId = DaoRow::integer(row, "category_id");
            type.sprite = DaoRow::text(row, "sprite");
            stations.push_back(type);
        }
        for (const auto& row : SqliteUtil::executeSelect("SELECT station_type_id, level, slots, yield_percent, time_percent FROM station_level ORDER BY station_type_id, level;")) {
            if (StationType* type = find(stations, DaoRow::integer(row, "station_type_id"))) {
                StationLevel level;
                level.level = DaoRow::integer(row, "level");
                level.slots = DaoRow::integer(row, "slots");
                level.yield = DaoRow::real(row, "yield_percent") / 100.0f;
                level.time = DaoRow::real(row, "time_percent") / 100.0f;
                type->levels.push_back(level);
            }
        }
        for (const auto& row : SqliteUtil::executeSelect("SELECT station_type_id, level, material_id, quantity FROM station_level_cost ORDER BY station_type_id, level, material_id;")) {
            StationType* type = find(stations, DaoRow::integer(row, "station_type_id"));
            if (!type) continue;
            for (StationLevel& level : type->levels) if (level.level == DaoRow::integer(row, "level")) level.cost.push_back({ DaoRow::integer(row, "material_id"), DaoRow::integer(row, "quantity") });
        }
        for (const auto& row : SqliteUtil::executeSelect("SELECT station_type_id, node_id, min_level FROM station_output ORDER BY station_type_id, min_level, node_id;")) {
            if (StationType* type = find(stations, DaoRow::integer(row, "station_type_id"))) type->outputs.push_back({ DaoRow::integer(row, "node_id"), DaoRow::integer(row, "min_level") });
        }
        if (stations.empty()) Logger::logError("BASE_DAO", "La tabla station_type no existe o está vacía (falta aplicar neon_v72.sql y neon_v73.sql).");
        return stations;
    }

    std::vector<StationCategory> findCategories() const {
        std::vector<StationCategory> list;
        for (const auto& row : SqliteUtil::executeSelect("SELECT id, name, sprite FROM station_category ORDER BY id;")) list.push_back({ DaoRow::integer(row, "id"), DaoRow::text(row, "name"), DaoRow::text(row, "sprite") });
        return list;
    }

    std::vector<Plantable> findPlantables() const {
        std::vector<Plantable> list;
        for (const auto& row : SqliteUtil::executeSelect("SELECT node_id, station_type_id, COALESCE(seed_material_id, -1) AS seed_material_id, fruit, COALESCE(grow_seconds, 0) AS grow_seconds, stages, COALESCE(min_level, 1) AS min_level FROM plantable ORDER BY station_type_id, node_id;")) {
            list.push_back({ DaoRow::integer(row, "node_id"), DaoRow::integer(row, "station_type_id"), DaoRow::integer(row, "seed_material_id"), DaoRow::integer(row, "fruit") != 0, DaoRow::integer(row, "grow_seconds"), DaoRow::integer(row, "stages"), (std::max)(1, DaoRow::integer(row, "min_level")) });
        }
        return list;
    }

    private:
    static StationType* find(std::vector<StationType>& list, int id) {
        for (StationType& item : list) if (item.id == id) return &item;
        return nullptr;
    }
    static BaseLevel* find(std::vector<BaseLevel>& list, int level) {
        for (BaseLevel& item : list) if (item.level == level) return &item;
        return nullptr;
    }
};
