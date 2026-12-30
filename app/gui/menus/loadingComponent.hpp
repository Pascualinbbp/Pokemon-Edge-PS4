#pragma once
#include <algorithm>
#include <cmath>
#include "../../utils/core/loadProgress.hpp"
#include <cstdio>
#include "imgui.h"
#include "../gameState.hpp"
#include "../style/guiLayout.hpp"

namespace LoadingComponent {
    // Duración mínima de la pantalla de carga (mientras el mundo se genera en otro hilo).
    inline constexpr float MIN_DURATION = 1.5f;

    // Pokéball que se llena: contorno gris vacío y, por dentro, la pokéball a color que va subiendo desde abajo según el porcentaje (0..1).
    inline void drawBall(ImDrawList* dl, const ImVec2& c, float R, float fraction) {
        constexpr float PI = 3.14159265f;
        const float band = R * 0.09f;
        const ImU32 grey = IM_COL32(70, 76, 84, 255), greyLight = IM_COL32(110, 118, 128, 255), dark = IM_COL32(22, 26, 29, 255);
        const auto ball = [&](bool colored) {
            dl->PathArcTo(c, R, PI, 2.0f * PI, 48); dl->PathFillConvex(colored ? IM_COL32(222, 52, 48, 255) : grey);   // mitad superior
            dl->PathArcTo(c, R, 0.0f, PI, 48);      dl->PathFillConvex(colored ? IM_COL32(250, 250, 250, 255) : greyLight); // mitad inferior
            dl->AddRectFilled(ImVec2(c.x - R, c.y - band), ImVec2(c.x + R, c.y + band), dark);
            dl->AddCircle(c, R, dark, 48, R * 0.07f);
            dl->AddCircleFilled(c, R * 0.26f, dark, 32);
            dl->AddCircleFilled(c, R * 0.17f, colored ? IM_COL32(250, 250, 250, 255) : greyLight, 32);
        };
        ball(false);
        const float f = (std::clamp)(fraction, 0.0f, 1.0f);
        if (f > 0.0f) {
            const float top = c.y + R - 2.0f * R * f;
            dl->PushClipRect(ImVec2(c.x - R - 4.0f, top), ImVec2(c.x + R + 4.0f, c.y + R + 4.0f), true);
            ball(true);
            dl->PopClipRect();
        }
    }

    // elapsed: segundos desde que empezó la carga; ready: el mundo ya está listo. Devuelve true el fotograma en que hay que entregarlo.
    inline bool render(GameState& state, float elapsed, bool ready) {
        static float shown = 0.0f, lastElapsed = 0.0f;
        if (elapsed < lastElapsed || elapsed < 0.05f) shown = 0.0f; // carga nueva
        const float dt = (std::max)(0.0f, elapsed - lastElapsed);
        lastElapsed = elapsed;
        const float goal = ready ? 1.0f : LoadProgress::get(); // porcentaje REAL de la generación del mundo
        shown += (std::max)(0.0f, goal - shown) * (std::min)(1.0f, dt * (ready ? 6.0f : 3.0f));
        if (ready && shown > 0.995f) shown = 1.0f;
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        constexpr float BALL_RADIUS = 62.0f;
        drawBall(ImGui::GetWindowDrawList(), ImVec2(screen.x * 0.5f, screen.y * 0.40f), BALL_RADIUS, shown);
        GuiLayout::beginAt(0.40f);
        GuiLayout::gap(BALL_RADIUS + 24.0f);
        char text[32];
        std::snprintf(text, sizeof(text), "CARGANDO MUNDO...  %d %%", static_cast<int>(shown * 100.0f + 0.5f));
        GuiLayout::centeredText(text);

        if (ready && shown >= 1.0f && elapsed >= MIN_DURATION) { state = GameState::PLAYING; return true; }
        return false;
    }
}
