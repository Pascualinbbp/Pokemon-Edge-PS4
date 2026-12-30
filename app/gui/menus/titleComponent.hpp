#pragma once
#include <algorithm>
#include <cmath>
#include "imgui.h"
#include "../gameState.hpp"
#include "../style/guiLayout.hpp"
#include "../window/guiInput.hpp"

namespace TitleComponent {
    inline void render(GameState& state, ImTextureID logoTexture, int logoW, int logoH, ImTextureID background = 0) {
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        ImDrawList* bg = ImGui::GetBackgroundDrawList();
        if (background) { // fondo: último fotograma del vídeo, cubriendo la pantalla sin deformarse (16:9)
            const float aspect = 16.0f / 9.0f, w = (std::max)(screen.x, screen.y * aspect), h = w / aspect;
            const ImVec2 a((screen.x - w) * 0.5f, (screen.y - h) * 0.5f);
            bg->AddImage(background, a, ImVec2(a.x + w, a.y + h));
            bg->AddRectFilled(ImVec2(0, 0), screen, IM_COL32(0, 0, 0, 70));
        }
        // Logo centrado
        GuiLayout::beginAt(0.2f);
        if (logoTexture) {
            const float renderW = 320.0f;
            const float renderH = (logoW > 0 && logoH > 0) ? renderW * (static_cast<float>(logoH) / logoW) : 120.0f;
            GuiLayout::centerX(renderW);
            ImGui::Image(logoTexture, ImVec2(renderW, renderH));
        }

        // Texto centrado con parpadeo suave
        GuiLayout::beginAt(0.75f);
        const char* pressText = "- PRESIONA CUALQUIER BOTÓN PARA CONTINUAR -";
        GuiLayout::centerX(ImGui::CalcTextSize(pressText).x);

        const float alpha = 0.35f + 0.65f * (0.5f + 0.5f * std::sin(static_cast<float>(ImGui::GetTime()) * 3.0f));
        {   // banda oscura translúcida con bordes difuminados detrás del texto, para que se lea sobre cualquier fondo
            const ImVec2 at = ImGui::GetCursorScreenPos(), size = ImGui::CalcTextSize(pressText);
            const float padX = 34.0f, padY = 12.0f;
            for (int i = 0; i < 6; ++i) {
                const float grow = static_cast<float>(5 - i) * 4.0f;
                bg->AddRectFilled(ImVec2(at.x - padX - grow, at.y - padY - grow), ImVec2(at.x + size.x + padX + grow, at.y + size.y + padY + grow), IM_COL32(0, 0, 0, 34), 14.0f + grow);
            }
            bg->AddText(ImVec2(at.x + 1.5f, at.y + 1.5f), IM_COL32(0, 0, 0, static_cast<int>(200 * alpha)), pressText);
        }
        ImGui::TextColored(ImVec4(1.0f, 1.0f, 1.0f, alpha), "%s", pressText);

        if (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_Space) ||
            ImGui::IsMouseClicked(0) || GuiInput::anyButtonPressed()) {
            state = GameState::MAIN_MENU;
        }
    }
}
