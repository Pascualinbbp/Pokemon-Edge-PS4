#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "../../utils/core/stringUtil.hpp"
#include "imgui.h"
#include "../gameState.hpp"
#include "../style/guiLayout.hpp"
#include "../style/guiStyle.hpp"
#include "../../managers/updateManager.hpp"

// Pantalla de actualización: pokéball giratoria, fase actual, barra de progreso y detalle.
// Se muestra mientras UpdateManager esté activo y vuelve sola al título al terminar.
namespace UpdateComponent {
    namespace detail {
        inline constexpr float BAR_WIDTH = 460.0f;
        inline constexpr float BAR_HEIGHT = 18.0f;

        inline const char* phaseText(UpdateManager::Phase phase) {
            switch (phase) {
                case UpdateManager::Phase::DOWNLOADING: return "Descargando actualización...";
                case UpdateManager::Phase::READY:       return "Actualización descargada";
                case UpdateManager::Phase::FAILED:      return "No se pudo actualizar";
#if defined(__ORBIS__)
                case UpdateManager::Phase::CHECKING:    return "Buscando actualización...";
                case UpdateManager::Phase::LATEST:      return "Ya tienes la última versión";
#endif
                default:                                return "";
            }
        }

        // Barra con el porcentaje encima; progreso negativo = indeterminado (la barra recorre el ancho).
        inline void bar(float progress) {
            const bool known = progress >= 0.0f;
            const float value = known ? (std::min)(progress, 1.0f) : static_cast<float>(std::fmod(ImGui::GetTime() * 0.6, 1.0));
            if (known) {
                char percent[16];
                GuiLayout::centeredText(StringUtil::formatTo(percent, "%d%%", static_cast<int>(std::lround(value * 100.0f))), GuiStyle::MUTED);
            }
            GuiLayout::centerX(BAR_WIDTH);
            ImGui::ProgressBar(value, ImVec2(BAR_WIDTH, BAR_HEIGHT), "");
        }

        // Contorno de pokéball con el ecuador girando (el mismo estilo que el aviso de autoguardado).
        inline void spinner(ImDrawList* dl, const ImVec2& c, bool spinning) {
            constexpr float RADIUS = 34.0f, BUTTON = 12.0f;
            const float angle = spinning ? static_cast<float>(ImGui::GetTime()) * 4.0f : 0.0f;
            const ImVec2 d(std::cos(angle), std::sin(angle));
            dl->AddCircle(c, RADIUS, IM_COL32(0, 0, 0, 160), 40, 7.0f);
            dl->AddCircle(c, RADIUS, GuiStyle::FOREGROUND, 40, 4.0f);
            dl->AddLine(ImVec2(c.x - d.x * RADIUS, c.y - d.y * RADIUS), ImVec2(c.x - d.x * BUTTON, c.y - d.y * BUTTON), GuiStyle::FOREGROUND, 4.0f);
            dl->AddLine(ImVec2(c.x + d.x * BUTTON, c.y + d.y * BUTTON), ImVec2(c.x + d.x * RADIUS, c.y + d.y * RADIUS), GuiStyle::FOREGROUND, 4.0f);
            dl->AddCircle(c, BUTTON, GuiStyle::FOREGROUND, 20, 4.0f);
        }
    }

    inline void render(GameState& state) {
        const UpdateManager::Snapshot update = UpdateManager::snapshot();
        if (update.phase == UpdateManager::Phase::IDLE) {
            state = GameState::TITLE_SCREEN;
            return;
        }

        const bool error = update.phase == UpdateManager::Phase::FAILED;
#if defined(__ORBIS__)
        const bool failed = error || update.phase == UpdateManager::Phase::LATEST; // pantallas que solo informan y se cierran con CONTINUAR
#else
        const bool failed = error;
#endif
        const bool ready = update.phase == UpdateManager::Phase::READY;
        GuiLayout::beginAt(0.28f);
        GuiLayout::centeredText("ACTUALIZANDO");
        GuiLayout::gap(GuiLayout::GAP_LARGE);

        const ImVec2 p = ImGui::GetCursorScreenPos();
        detail::spinner(ImGui::GetWindowDrawList(), ImVec2(p.x + ImGui::GetWindowSize().x * 0.5f, p.y + 40.0f), !failed && !ready);
        ImGui::Dummy(ImVec2(0.0f, 90.0f));

        GuiLayout::centeredText(detail::phaseText(update.phase), error ? GuiStyle::DANGER : GuiStyle::FOREGROUND);
        GuiLayout::gap(GuiLayout::GAP_SMALL);

        if (!failed && !ready) {
            detail::bar(update.progress);
            GuiLayout::gap(GuiLayout::GAP_SMALL);
            GuiLayout::centeredText("Progreso total", GuiStyle::MUTED);
            detail::bar(update.overall);
        }
        if (!update.message.empty()) GuiLayout::centeredText(update.message.c_str(), failed ? GuiStyle::MUTED : GuiStyle::FOREGROUND);

        if (ready) {
            GuiLayout::gap(GuiLayout::GAP_SMALL);
            GuiLayout::centeredText("Instálala en Ajustes de depuración > Instalador de paquetes (GoldHEN) y reinicia el juego.", GuiStyle::MUTED);
            GuiLayout::gap(GuiLayout::GAP_LARGE);
            if (GuiLayout::menuButton("CONTINUAR")) UpdateManager::report(UpdateManager::Phase::IDLE);
        }
        if (failed) {
            GuiLayout::gap(GuiLayout::GAP_LARGE);
            if (GuiLayout::menuButton("CONTINUAR")) UpdateManager::report(UpdateManager::Phase::IDLE);
        }
    }
}
