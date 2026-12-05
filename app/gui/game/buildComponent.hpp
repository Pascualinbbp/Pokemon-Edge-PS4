#pragma once
#include <cstdio>
#include <string>
#include "imgui.h"
#include "../gameState.hpp"
#include "../style/costList.hpp"
#include "../style/guiCards.hpp"
#include "../style/guiStyle.hpp"
#include "../window/guiInput.hpp"
#include "../../engine/core/gameEngine.hpp"

// Modo construcción (como los Sims): cámara cenital libre sobre la base. Paleta a la izquierda con lo que se puede construir y su coste;
// la pieza elegida sigue al ratón (verde = cabe, rojo = no) y se coloca con clic. WASD mueve la cámara, Q/E la gira, la rueda acerca y aleja, R gira la pieza.
namespace BuildComponent {
    inline void render(GameState& state, GameState back, GameEngine& engine) {
        ImGuiIO& io = ImGui::GetIO();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 screen = io.DisplaySize;
        const std::vector<Scene::ToolInfo> tools = engine.buildTools();
        const Base::BuildState& build = engine.buildState();

        constexpr float PANEL_W = 270.0f, CARD_H = 124.0f, GAP = 8.0f, MARGIN = 14.0f;
        const int count = static_cast<int>(tools.size()) + 1; // + retirar
        const float panelH = 58.0f + count * (CARD_H + GAP) + 6.0f;
        const ImVec2 p0(MARGIN, MARGIN), p1(MARGIN + PANEL_W, MARGIN + (std::min)(panelH, screen.y - 2.0f * MARGIN));
        GuiCards::panel(dl, p0, p1);
        GuiCards::centeredText(dl, ImVec2(p0.x + PANEL_W * 0.5f, p0.y + 22.0f), IM_COL32(255, 255, 255, 255), "CONSTRUIR", 1.2f);

        int selected = -1;
        for (int i = 0; i < count; ++i) {
            const bool removeCard = i == count - 1;
            const float x = p0.x + 10.0f, y = p0.y + 46.0f + i * (CARD_H + GAP), w = PANEL_W - 20.0f, h = removeCard ? 52.0f : CARD_H;
            ImGui::SetCursorScreenPos(ImVec2(x, y));
            ImGui::PushID(i);
            const bool clicked = ImGui::InvisibleButton("##tool", ImVec2(w, h));
            const bool hovered = ImGui::IsItemHovered();
            ImGui::PopID();
            const bool current = static_cast<int>(build.tool) == i;
            dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), hovered ? IM_COL32(70, 70, 96, 255) : GuiStyle::SURFACE, 10.0f);
            if (current) dl->AddRect(ImVec2(x - 1.0f, y - 1.0f), ImVec2(x + w + 1.0f, y + h + 1.0f), GuiCards::SELECT, 11.0f, 0, 2.5f);
            if (removeCard) {
                GuiCards::centeredText(dl, ImVec2(x + w * 0.5f, y + 18.0f), IM_COL32(240, 130, 130, 255), "Retirar (devuelve la mitad)", 0.9f);
                GuiCards::centeredText(dl, ImVec2(x + w * 0.5f, y + 38.0f), GuiStyle::MUTED, "clic en lo construido", 0.75f);
            } else {
                const Scene::ToolInfo& info = tools[static_cast<size_t>(i)];
                GuiCards::centeredText(dl, ImVec2(x + w * 0.5f, y + 16.0f), info.available ? IM_COL32(255, 255, 255, 255) : GuiStyle::MUTED, info.name.c_str(), 0.95f);
                GuiCards::centeredText(dl, ImVec2(x + w * 0.5f, y + 36.0f), GuiStyle::MUTED, info.note.c_str(), 0.72f);
                char price[48];
                std::snprintf(price, sizeof(price), "%d pokémonedas  (tienes %d)", info.price, engine.money());
                GuiCards::centeredText(dl, ImVec2(x + w * 0.5f, y + 62.0f), engine.money() >= info.price ? IM_COL32(150, 235, 150, 255) : IM_COL32(240, 110, 110, 255), price, 0.85f);
                GuiCards::centeredText(dl, ImVec2(x + w * 0.5f, y + 86.0f), GuiStyle::MUTED, (std::to_string(info.gridW) + " x " + std::to_string(info.gridD) + " casillas").c_str(), 0.72f);
            }
            if (clicked) selected = i;
        }

        // Ayuda y aviso de la pieza.
        GuiCards::text(dl, ImVec2(screen.x * 0.5f - 330.0f, screen.y - 30.0f), IM_COL32(255, 255, 255, 230), "WASD: mover   Q/E: girar cámara   Rueda: zoom   R: girar pieza   Clic: colocar   ESC: salir", 0.9f);
        if (!build.hint.empty()) GuiCards::centeredText(dl, ImVec2(screen.x * 0.5f, 40.0f), IM_COL32(255, 150, 120, 255), build.hint.c_str(), 1.1f);

        Base::BuildInput in;
        const auto down = [](ImGuiKey a, ImGuiKey b = ImGuiKey_None) { return ImGui::IsKeyDown(a) || (b != ImGuiKey_None && ImGui::IsKeyDown(b)); };
        in.panZ = (down(ImGuiKey_W, ImGuiKey_UpArrow) ? 1.0f : 0.0f) - (down(ImGuiKey_S, ImGuiKey_DownArrow) ? 1.0f : 0.0f);
        in.panX = (down(ImGuiKey_D, ImGuiKey_RightArrow) ? 1.0f : 0.0f) - (down(ImGuiKey_A, ImGuiKey_LeftArrow) ? 1.0f : 0.0f);
        in.rotate = (ImGui::IsKeyDown(ImGuiKey_E) ? 1.0f : 0.0f) - (ImGui::IsKeyDown(ImGuiKey_Q) ? 1.0f : 0.0f);
        in.zoom = io.MouseWheel;
        in.turnPiece = ImGui::IsKeyPressed(ImGuiKey_R, false);
        in.ndcX = (io.MousePos.x / screen.x) * 2.0f - 1.0f;
        in.ndcY = 1.0f - (io.MousePos.y / screen.y) * 2.0f;
        in.aspect = screen.x / screen.y;
        in.overWorld = !ImGui::IsMouseHoveringRect(p0, p1, false);
        in.place = in.overWorld && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
        in.selectTool = selected;
        engine.updateBuild(io.DeltaTime, in);

        if (GuiInput::backPressed()) {
            engine.exitBuild();
            state = back;
        }
    }
}
