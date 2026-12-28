#pragma once
#include <algorithm>
#include <cmath>
#include "imgui.h"
#include "../gameState.hpp"
#include "../style/guiLayout.hpp"

namespace LoadingComponent {
    // Duración mínima de la pantalla de carga (mientras el mundo se genera en otro hilo).
    inline constexpr float MIN_DURATION = 1.5f;

    // Pokéball que carga: un disco blanco con su banda negra y su botón central. Cada ciclo el disco se corta en anillos concéntricos
    // (la banda queda como hueco de cada anillo) que giran en sentidos opuestos, se separan un poco y vuelven a encajar formando la pokéball.
    inline void drawBall(ImDrawList* dl, const ImVec2& c, float radius, float time) {
        constexpr float PI = 3.14159265f, PERIOD = 2.4f;
        const float p = std::fmod(time, PERIOD) / PERIOD;
        float open = (p < 0.12f || p > 0.88f) ? 0.0f : std::sin(PI * (p - 0.12f) / 0.76f);
        open = open * open * (3.0f - 2.0f * open);
        const float R = radius, band = R * 0.07f;
        const ImU32 white = IM_COL32(255, 255, 255, 255), dark = IM_COL32(22, 26, 29, 255);
        // Anillos (radio interior, radio exterior) del disco cerrado; al abrirse se separan hacia fuera.
        static const float INNER[3] = { 0.44f, 0.60f, 0.80f }, OUTER[3] = { 0.60f, 0.80f, 1.00f };
        static const float SPEED[3] = { 5.2f, -3.6f, 2.6f };
        dl->AddCircleFilled(c, R * 0.44f * (1.0f + 0.0f * open), dark, 48);
        dl->AddCircleFilled(c, R * 0.30f, white, 48);                      // botón
        for (int i = 0; i < 3; ++i) {
            const float spread = 1.0f + open * 0.07f * static_cast<float>(i + 1);
            const float ri = R * INNER[i] * spread, ro = R * OUTER[i] * spread - open * R * 0.03f;
            const float mid = (ri + ro) * 0.5f, width = ro - ri;
            const float gap = std::asin((std::min)(band / mid, 0.9f)) ;
            const float turn = open * SPEED[i];
            for (int half = 0; half < 2; ++half) {
                const float start = turn + half * PI + gap, end = turn + (half + 1) * PI - gap;
                dl->PathArcTo(c, mid, start, end, 40);
                dl->PathStroke(white, 0, width);
            }
        }
        if (open < 0.02f) dl->AddCircleFilled(c, R * 0.30f, white, 48);
    }

    // elapsed: segundos desde que empezó la carga; ready: el mundo ya está listo. Devuelve true el fotograma en que hay que entregarlo.
    inline bool render(GameState& state, float elapsed, bool ready) {
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        constexpr float BALL_RADIUS = 62.0f;
        drawBall(ImGui::GetWindowDrawList(), ImVec2(screen.x * 0.5f, screen.y * 0.40f), BALL_RADIUS, elapsed);
        GuiLayout::beginAt(0.40f);
        GuiLayout::gap(BALL_RADIUS + 24.0f);
        GuiLayout::centeredText("CARGANDO MUNDO...");

        if (ready && elapsed >= MIN_DURATION) { state = GameState::PLAYING; return true; }
        return false;
    }
}
