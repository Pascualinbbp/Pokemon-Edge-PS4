#pragma once
#include <algorithm>
#include <cmath>
#include "imgui.h"
#include "../gameState.hpp"
#include "../style/guiLayout.hpp"

namespace LoadingComponent {
    // Duración mínima de la pantalla de carga (la barra avanza por tiempo mientras el mundo se genera en otro hilo).
    inline constexpr float MIN_DURATION = 1.5f;

    // Pokéball que carga: un disco blanco con su banda y su botón que, cada ciclo, se abre en anillos concéntricos que giran y vuelve a cerrarse.
    inline void drawBall(ImDrawList* dl, const ImVec2& c, float radius, float time) {
        constexpr float PI = 3.14159265f, PERIOD = 1.6f;
        const float p = std::fmod(time, PERIOD) / PERIOD;
        float open = (p < 0.14f || p > 0.86f) ? 0.0f : std::sin(PI * (p - 0.14f) / 0.72f);
        open = open * open * (3.0f - 2.0f * open); // suave al abrirse y al cerrarse
        const ImU32 white = IM_COL32(255, 255, 255, 255), dark = IM_COL32(22, 26, 29, 255);
        const float R = radius;
        if (open < 0.02f) {
            dl->AddCircleFilled(c, R, white, 64);
            dl->AddRectFilled(ImVec2(c.x - R, c.y - R * 0.07f), ImVec2(c.x + R, c.y + R * 0.07f), dark);       // banda central
            dl->AddCircleFilled(c, R * 0.42f, dark, 48);                                                           // aro del botón
            dl->AddCircleFilled(c, R * 0.30f, white, 48);                                                          // botón
            return;
        }
        for (int i = 0; i < 3; ++i) { // anillos: giran a distinta velocidad y se van abriendo en arcos
            const float ring = R * (0.58f + 0.21f * static_cast<float>(i)) * (1.0f + 0.10f * open);
            const float start = open * (i % 2 == 0 ? 1.0f : -1.0f) * (2.4f + 1.5f * static_cast<float>(i)) + 0.9f * static_cast<float>(i);
            const float sweep = 2.0f * PI * (1.0f - 0.38f * open * (0.5f + 0.25f * static_cast<float>(i)));
            dl->PathArcTo(c, ring, start, start + sweep, 48);
            dl->PathStroke(white, 0, R * (0.20f - 0.03f * static_cast<float>(i)));
        }
        dl->AddCircleFilled(c, R * 0.30f, white, 48);
    }

    // elapsed: segundos desde que empezó la carga; ready: el mundo ya está listo. Devuelve true el fotograma en que hay que entregarlo.
    inline bool render(GameState& state, float elapsed, bool ready) {
        const float progress = ready ? (std::min)(elapsed / MIN_DURATION, 1.0f) : (std::min)(elapsed / MIN_DURATION, 1.0f) * 0.95f;

        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        constexpr float BALL_RADIUS = 62.0f;
        drawBall(ImGui::GetWindowDrawList(), ImVec2(screen.x * 0.5f, screen.y * 0.40f), BALL_RADIUS, elapsed);
        GuiLayout::beginAt(0.40f);
        GuiLayout::gap(BALL_RADIUS + 24.0f);
        GuiLayout::centeredText("CARGANDO MUNDO...");
        GuiLayout::gap(GuiLayout::GAP_MEDIUM);

        GuiLayout::centerX(GuiLayout::BUTTON_SIZE.x);
        ImGui::ProgressBar(progress, ImVec2(GuiLayout::BUTTON_SIZE.x, 18.0f));

        if (ready && elapsed >= MIN_DURATION) { state = GameState::PLAYING; return true; }
        return false;
    }
}
