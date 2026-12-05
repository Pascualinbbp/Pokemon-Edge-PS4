#pragma once
#include <cstdlib>
#include <map>
#include <string>
#include <vector>
#include "daoRow.hpp"

// Ajustes sueltos del juego (tabla game_setting): tiempos de la máquina de iniciales, alcance de la estación de la base, etc.
class SettingDao {
    public:
    // Especies de reserva de la máquina de iniciales (tabla starter_fallback).
    std::vector<int> findStarterFallbacks() const {
        std::vector<int> ids;
        for (const auto& row : SqliteUtil::executeSelect("SELECT pokemon_id FROM starter_fallback ORDER BY pokemon_id;")) ids.push_back(DaoRow::integer(row, "pokemon_id"));
        return ids;
    }

    std::map<std::string, double> findAll() const {
        std::map<std::string, double> settings;
        for (const auto& row : SqliteUtil::executeSelect("SELECT setting_key, value FROM game_setting;")) settings[DaoRow::text(row, "setting_key")] = std::atof(DaoRow::text(row, "value").c_str());
        return settings;
    }
};
