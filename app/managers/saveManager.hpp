#pragma once
#include <array>
#include <ctime>
#include <map>
#include <optional>
#include <string>
#include <vector>
#include "../models/saveData.hpp"
#include "../utils/core/fileUtil.hpp"
#include "../utils/core/loggerUtil.hpp"
#include "../utils/core/pathsUtil.hpp"
#include "../utils/core/timeUtil.hpp"
#include "../utils/data/jsonUtil.hpp"

class SaveManager {
    public:
    static constexpr int MAX_SLOTS = 4;
    using Slots = std::array<SaveSlotInfo, MAX_SLOTS>;

    // Se lee el disco una sola vez; después los menús consultan la caché en memoria.
    static void init() {
        for (int slot = 0; slot < MAX_SLOTS; ++slot) readSlotInfo(slot);
    }

    static const Slots& slots() { return s_slots; }

    static bool hasSaves() {
        for (const SaveSlotInfo& info : s_slots) if (info.used) return true;
        return false;
    }

    // Primera ranura libre, o -1 si están todas ocupadas.
    static int freeSlot() {
        for (int slot = 0; slot < MAX_SLOTS; ++slot) if (!s_slots[slot].used) return slot;
        return -1;
    }

    static bool save(int slot, const SaveData& data) {
        if (!validSlot(slot)) return false;

        const std::time_t now = std::time(nullptr);
        json j;
        j["version"] = SAVE_VERSION;
        j["savedAt"] = static_cast<long long>(now);
        j["player"]["position"] = data.playerPosition;
        j["world"]["time"] = data.worldTime;
        j["world"]["seed"] = data.worldSeed;
        j["world"]["explored"] = data.explored;
        j["inventory"]["items"] = data.items;
        j["inventory"]["selected"] = data.selectedBall;
        j["inventory"]["money"] = data.money;
        j["pokemon"]["team"] = data.team;
        j["pokemon"]["pc"] = data.pc;
        j["pokemon"]["farm"] = data.farm;
        j["pokemon"]["builders"] = data.builders;
        j["pokemon"]["farmClock"] = data.farmClock;
        j["pokemon"]["starterChosen"] = data.starterChosen;
        j["pokemon"]["farmPlots"] = data.farmPlots;
        j["pokemon"]["dexSeen"] = data.dexSeen;
        j["pokemon"]["dexCaught"] = data.dexCaught;
        j["pokemon"]["dexProgress"] = data.dexProgress;
        j["pokemon"]["autoReleaseRank"] = data.autoReleaseRank;
        j["pokemon"]["incubating"] = data.incubating;
        j["pokemon"]["active"] = data.activeIndex;
        j["player"]["name"] = data.playerName;
        j["player"]["female"] = data.playerFemale;
        j["player"]["level"] = data.playerLevel;
        j["player"]["xp"] = data.playerXp;
        j["player"]["badges"] = data.badges;
        j["player"]["badgeMask"] = data.badgeMask;
        json team = json::array();
        for (const SaveTeamMember& member : data.summary.team) team.push_back({ { "id", member.speciesId }, { "level", member.level }, { "shiny", member.shiny } });
        j["summary"] = { { "team", team }, { "level", data.summary.playerLevel }, { "badges", data.summary.badges }, { "money", data.summary.money }, { "caught", data.summary.dexCaught },
                        { "seen", data.summary.dexSeen }, { "dexTotal", data.summary.dexTotal }, { "tables", data.summary.tables }, { "workers", data.summary.workers }, { "xp", data.summary.xp }, { "xpNext", data.summary.xpNext }, { "name", data.summary.playerName } };

        if (!JsonUtil::saveToFile(PathsUtil::saveSlotPath(slot), j)) return false;
        s_slots[slot] = { true, TimeUtil::formatLocal(now), data.summary, true };
        return true;
    }

    static std::optional<SaveData> load(int slot) {
        if (!validSlot(slot) || !s_slots[slot].used) return std::nullopt;

        const json j = JsonUtil::loadFromFile(PathsUtil::saveSlotPath(slot));
        const auto position = JsonUtil::find<std::array<float, 3>>(j, { "player", "position" });
        if (!position) {
            Logger::logError("SAVE_MANAGER", "Partida guardada no válida en la ranura " + std::to_string(slot + 1));
            return std::nullopt;
        }

        SaveData data;
        data.playerPosition = *position;
        data.worldTime = JsonUtil::find<float>(j, { "world", "time" }).value_or(-1.0f); // partidas antiguas: sin dato
        data.worldSeed = JsonUtil::find<unsigned>(j, { "world", "seed" }).value_or(0u);
        data.explored = JsonUtil::find<std::string>(j, { "world", "explored" }).value_or(std::string{});
        data.items = JsonUtil::find<std::map<std::string, int>>(j, { "inventory", "items" }).value_or(std::map<std::string, int>{});
        data.selectedBall = JsonUtil::find<std::string>(j, { "inventory", "selected" }).value_or(std::string{});
        data.money = JsonUtil::find<int>(j, { "inventory", "money" }).value_or(0);
        data.team = JsonUtil::find<std::vector<std::string>>(j, { "pokemon", "team" }).value_or(std::vector<std::string>{});
        data.pc = JsonUtil::find<std::vector<std::string>>(j, { "pokemon", "pc" }).value_or(std::vector<std::string>{});
        data.farm = JsonUtil::find<std::vector<std::string>>(j, { "pokemon", "farm" }).value_or(std::vector<std::string>{});
        data.builders = JsonUtil::find<std::vector<std::string>>(j, { "pokemon", "builders" }).value_or(std::vector<std::string>{});
        data.farmClock = JsonUtil::find<long long>(j, { "pokemon", "farmClock" }).value_or(0);
        data.starterChosen = JsonUtil::find<bool>(j, { "pokemon", "starterChosen" }).value_or(!data.team.empty() || !data.pc.empty() || !data.farm.empty()); // guardados de antes: ya lo habían elegido si tenían pokémon
        data.farmPlots = JsonUtil::find<std::vector<std::string>>(j, { "pokemon", "farmPlots" }).value_or(std::vector<std::string>{});
        data.dexSeen = JsonUtil::find<std::vector<std::string>>(j, { "pokemon", "dexSeen" }).value_or(std::vector<std::string>{});
        data.dexCaught = JsonUtil::find<std::vector<std::string>>(j, { "pokemon", "dexCaught" }).value_or(std::vector<std::string>{});
        data.dexProgress = JsonUtil::find<std::vector<std::string>>(j, { "pokemon", "dexProgress" }).value_or(std::vector<std::string>{});
        data.autoReleaseRank = JsonUtil::find<int>(j, { "pokemon", "autoReleaseRank" }).value_or(0);
        data.incubating = JsonUtil::find<std::vector<std::string>>(j, { "pokemon", "incubating" }).value_or(std::vector<std::string>{});
        data.activeIndex = JsonUtil::find<int>(j, { "pokemon", "active" }).value_or(0);
        data.playerName = JsonUtil::find<std::string>(j, { "player", "name" }).value_or(std::string{});
        data.playerFemale = JsonUtil::find<bool>(j, { "player", "female" }).value_or(false);
        data.playerLevel = JsonUtil::find<int>(j, { "player", "level" }).value_or(1);
        data.playerXp = JsonUtil::find<int>(j, { "player", "xp" }).value_or(0);
        data.badges = JsonUtil::find<int>(j, { "player", "badges" }).value_or(0);
        data.badgeMask = JsonUtil::find<unsigned>(j, { "player", "badgeMask" }).value_or((1u << data.badges) - 1u); // partidas antiguas: las primeras medallas
        return data;
    }

    static bool remove(int slot) {
        if (!validSlot(slot)) return false;

        if (!FileUtil::remove(PathsUtil::saveSlotPath(slot))) {
            Logger::logError("SAVE_MANAGER", "No se pudo eliminar la partida de la ranura " + std::to_string(slot + 1));
            return false;
        }
        s_slots[slot] = {};
        return true;
    }

    private:
    static constexpr int SAVE_VERSION = 1;
    inline static Slots s_slots;

    static bool validSlot(int slot) { return slot >= 0 && slot < MAX_SLOTS; }

    static void readSlotInfo(int slot) {
        const fs::path path = PathsUtil::saveSlotPath(slot);
        if (!FileUtil::exists(path)) {
            s_slots[slot] = {};
            return;
        }

        // Si el archivo está dañado la ranura sigue contando como ocupada, solo que sin fecha.
        const json j = JsonUtil::loadFromFile(path);
        const long long savedAt = JsonUtil::find<long long>(j, { "savedAt" }).value_or(0);
        SaveSlotInfo info{ true, TimeUtil::formatLocal(static_cast<std::time_t>(savedAt)), {}, false };
        if (j.contains("summary") && j["summary"].is_object()) {
            const json& summary = j["summary"];
            info.hasSummary = true;
            info.summary.playerLevel = summary.value("level", 1);
            info.summary.badges = summary.value("badges", 0);
            info.summary.money = summary.value("money", 0);
            info.summary.dexCaught = summary.value("caught", 0);
            info.summary.dexSeen = summary.value("seen", info.summary.dexCaught);
            info.summary.dexTotal = summary.value("dexTotal", 0);
            info.summary.tables = summary.value("tables", 0);
            info.summary.workers = summary.value("workers", 0);
            info.summary.xp = summary.value("xp", 0);
            info.summary.xpNext = summary.value("xpNext", 0);
            info.summary.playerName = summary.value("name", std::string{});
            if (summary.contains("team") && summary["team"].is_array()) {
                for (const json& member : summary["team"]) info.summary.team.push_back({ member.value("id", 0), member.value("level", 1), member.value("shiny", false) });
            }
        }
        s_slots[slot] = info;
    }
};
