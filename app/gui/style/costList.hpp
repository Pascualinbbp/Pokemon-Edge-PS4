#pragma once
#include <cstdio>
#include <vector>
#include "imgui.h"
#include "guiCards.hpp"
#include "guiStyle.hpp"
#include "../../engine/core/gameEngine.hpp"

// Lista de costes en materiales ("4x Madera de roble (12)"): en verde lo que se tiene, en rojo lo que falta. La usan la base, las mesas de trabajo y el modo construcción.
namespace CostList {
    // Dibuja los costes centrados en 'centerX' desde 'y' y devuelve la 'y' siguiente.
    inline float draw(ImDrawList* dl, const GameEngine& engine, float centerX, float y, const std::vector<MaterialCost>& cost, float scale = 0.85f, float step = 22.0f) {
        for (const MaterialCost& c : cost) {
            char text[96];
            const int have = engine.materialCount(c.materialId);
            std::snprintf(text, sizeof(text), "%dx %s  (%d)", c.quantity, engine.materialName(c.materialId).c_str(), have);
            GuiCards::centeredText(dl, ImVec2(centerX, y), have >= c.quantity ? IM_COL32(150, 235, 150, 255) : IM_COL32(240, 110, 110, 255), text, scale);
            y += step;
        }
        return y;
    }
}
