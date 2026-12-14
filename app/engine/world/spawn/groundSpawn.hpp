#pragma once
#include <optional>
#include <DirectXMath.h>
#include "../../physics/physicsWorld.hpp"
#include "../../../models/gameData.hpp"
#include "../../../utils/core/randomUtil.hpp"
#include "../entities/groundItem.hpp"
#include "../rules/rewardRules.hpp"

// Los objetos sueltos ya no salen en puntos fijos: GroundField los hace aparecer en sitios al azar según el hábitat.
namespace GroundSpawn {
    inline constexpr float DELAY = 45.0f; // segundos desde que se recoge uno hasta que aparece otro en su punto

    inline constexpr int COUNT = 0; // ya no hay puntos fijos: los objetos aparecen al azar cerca del jugador (GroundField)

    // Qué dará un objeto suelto: índice en data.rewards sorteado en su grupo (se decide al aparecer para poder mostrarlo).
    inline int pickReward(const GameData& data) {
        const RewardEntry* reward = RewardRules::pick(data, RewardGroup::GROUND);
        return reward ? static_cast<int>(reward - data.rewards.data()) : -1;
    }

    inline std::optional<GroundItem> make(const GameData&, int) { return std::nullopt; }
}
