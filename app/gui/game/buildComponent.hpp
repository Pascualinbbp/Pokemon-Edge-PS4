#pragma once
#include <cstdio>
#include <string>
#include "imgui.h"
#include "../gameState.hpp"
#include "../style/costList.hpp"
#include "../style/guiCards.hpp"
#include "../style/guiStyle.hpp"
#include "../style/icons/hudIcons.hpp"
#include "../window/guiInput.hpp"
#include "../../engine/core/gameEngine.hpp"

// Modo construcción (como los Sims): cámara cenital libre sobre la base. Paleta a la izquierda con lo que se puede construir y su coste;
// la pieza elegida sigue al ratón (verde = cabe, rojo = no) y se coloca con clic. WASD mueve la cámara, Q/E la gira, la rueda acerca y aleja, R gira la pieza.
namespace BuildComponent {
    namespace detail {
        // Dibuja el icono (si no existe la imagen, un recuadro con la inicial).
        inline void icon(ImDrawList* dl, const std::string& sprite, const ImVec2& a, const ImVec2& b, const std::string& fallback) {
            const ImTextureID tex = sprite.empty() ? ImTextureID{} : HudIcons::texture("sprites/" + sprite + ".png");
            if (tex) { dl->AddImage(tex, a, b); return; }
            dl->AddRectFilled(a, b, IM_COL32(90, 90, 120, 255), 8.0f);
            GuiCards::centeredText(dl, ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f), IM_COL32(255, 255, 255, 255), fallback.substr(0, 1).c_str(), 1.4f);
        }
    }

    inline void render(GameState& state, GameState back, GameEngine& engine) {
        ImGuiIO& io = ImGui::GetIO();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 screen = io.DisplaySize;
        const std::vector<Scene::ToolInfo> tools = engine.buildTools();
        const std::vector<StationCategory>& categories = engine.stationCategories();
        const Base::BuildState& build = engine.buildState();
        const int toolCount = static_cast<int>(tools.size());
        static int category = -1;   // categoría abierta (-1 = ninguna)
        static int infoTool = -1;   // artículo cuya información se muestra
        if (category < 0 && !categories.empty()) category = categories.front().id;

        constexpr float BAR_H = 74.0f, CARD_W = 176.0f, CARD_H = 112.0f, GAP = 8.0f, MARGIN = 12.0f, TOOL = 56.0f;
        std::vector<std::pair<ImVec2, ImVec2>> panels; // zonas de interfaz: sobre ellas el ratón no coloca nada
        int selected = -1;

        // --- Categorías: barra inferior, repartidas a todo lo ancho (solo nombre e icono).
        const float barY0 = screen.y - MARGIN - BAR_H;
        const ImVec2 barA(MARGIN, barY0), barB(screen.x - MARGIN, barY0 + BAR_H);
        GuiCards::panel(dl, barA, barB);
        panels.push_back({ barA, barB });
        if (!categories.empty()) {
            const float cw = (barB.x - barA.x - GAP * static_cast<float>(categories.size() + 1)) / static_cast<float>(categories.size());
            for (size_t i = 0; i < categories.size(); ++i) {
                const StationCategory& c = categories[i];
                const ImVec2 a(barA.x + GAP + static_cast<float>(i) * (cw + GAP), barA.y + GAP), b(a.x + cw, barB.y - GAP);
                ImGui::SetCursorScreenPos(a);
                ImGui::PushID(static_cast<int>(1000 + i));
                const bool clicked = ImGui::InvisibleButton("##cat", ImVec2(b.x - a.x, b.y - a.y));
                const bool hovered = ImGui::IsItemHovered();
                ImGui::PopID();
                const bool open = category == c.id;
                dl->AddRectFilled(a, b, hovered ? IM_COL32(70, 70, 96, 255) : GuiStyle::SURFACE, 10.0f);
                if (open) dl->AddRect(a, b, GuiCards::SELECT, 10.0f, 0, 2.5f);
                const float iconSize = b.y - a.y - 14.0f;
                detail::icon(dl, c.sprite, ImVec2(a.x + 10.0f, a.y + 7.0f), ImVec2(a.x + 10.0f + iconSize, a.y + 7.0f + iconSize), c.name);
                GuiCards::centeredText(dl, ImVec2(a.x + 10.0f + iconSize + (b.x - a.x - iconSize - 10.0f) * 0.5f, (a.y + b.y) * 0.5f), IM_COL32(255, 255, 255, 255), c.name.c_str(), 1.0f);
                if (clicked) { category = c.id; infoTool = -1; }
            }
        }

        // --- Artículos de la categoría abierta: encima de la barra, con icono, nombre y precio. Clic izquierdo: elige y muestra más información.
        std::vector<int> shown;
        for (int i = 0; i < toolCount; ++i) if (tools[static_cast<size_t>(i)].categoryId == category) shown.push_back(i);
        if (!shown.empty()) {
            const float rowW = GAP + static_cast<float>(shown.size()) * (CARD_W + GAP);
            const float x0 = screen.x * 0.5f - rowW * 0.5f, y0 = barY0 - GAP - CARD_H - GAP * 2.0f;
            const ImVec2 rA(x0, y0), rB(x0 + rowW, y0 + CARD_H + GAP * 2.0f);
            GuiCards::panel(dl, rA, rB);
            panels.push_back({ rA, rB });
            for (size_t n = 0; n < shown.size(); ++n) {
                const int i = shown[n];
                const Scene::ToolInfo& info = tools[static_cast<size_t>(i)];
                const ImVec2 a(rA.x + GAP + static_cast<float>(n) * (CARD_W + GAP), rA.y + GAP), b(a.x + CARD_W, a.y + CARD_H);
                ImGui::SetCursorScreenPos(a);
                ImGui::PushID(i);
                const bool clicked = ImGui::InvisibleButton("##tool", ImVec2(CARD_W, CARD_H));
                const bool hovered = ImGui::IsItemHovered();
                ImGui::PopID();
                dl->AddRectFilled(a, b, hovered ? IM_COL32(70, 70, 96, 255) : GuiStyle::SURFACE, 10.0f);
                if (static_cast<int>(build.tool) == i) dl->AddRect(a, b, GuiCards::SELECT, 10.0f, 0, 2.5f);
                const float sz = 58.0f;
                detail::icon(dl, info.sprite, ImVec2((a.x + b.x) * 0.5f - sz * 0.5f, a.y + 8.0f), ImVec2((a.x + b.x) * 0.5f + sz * 0.5f, a.y + 8.0f + sz), info.name);
                GuiCards::centeredText(dl, ImVec2((a.x + b.x) * 0.5f, a.y + 80.0f), info.available ? IM_COL32(255, 255, 255, 255) : GuiStyle::MUTED, info.name.c_str(), 0.85f);
                char price[32];
                std::snprintf(price, sizeof(price), "%d", info.price);
                GuiCards::centeredText(dl, ImVec2((a.x + b.x) * 0.5f, a.y + 100.0f), engine.money() >= info.price ? IM_COL32(150, 235, 150, 255) : IM_COL32(240, 110, 110, 255), price, 0.9f);
                if (clicked) { selected = i; infoTool = i; }
            }
            // Información del artículo elegido.
            if (infoTool >= 0 && infoTool < toolCount) {
                const Scene::ToolInfo& info = tools[static_cast<size_t>(infoTool)];
                const float iw = 420.0f, ih = 150.0f;
                const ImVec2 iA(screen.x * 0.5f - iw * 0.5f, rA.y - GAP - ih), iB(iA.x + iw, iA.y + ih);
                GuiCards::panel(dl, iA, iB);
                panels.push_back({ iA, iB });
                GuiCards::centeredText(dl, ImVec2((iA.x + iB.x) * 0.5f, iA.y + 22.0f), IM_COL32(255, 255, 255, 255), info.name.c_str(), 1.1f);
                dl->AddText(ImGui::GetFont(), ImGui::GetFontSize() * 0.8f, ImVec2(iA.x + 16.0f, iA.y + 44.0f), GuiStyle::MUTED, info.description.c_str(), nullptr, iw - 32.0f);
                char line[160];
                std::snprintf(line, sizeof(line), "%d pokémonedas (tienes %d)  ·  %d x %d casillas", info.price, engine.money(), info.gridW, info.gridD);
                GuiCards::centeredText(dl, ImVec2((iA.x + iB.x) * 0.5f, iB.y - 38.0f), engine.money() >= info.price ? IM_COL32(150, 235, 150, 255) : IM_COL32(240, 110, 110, 255), line, 0.8f);
                GuiCards::centeredText(dl, ImVec2((iA.x + iB.x) * 0.5f, iB.y - 16.0f), GuiStyle::MUTED, info.note.c_str(), 0.72f);
            }
        }

        // --- Herramientas: arriba, centradas, solo un icono cada una; el nombre sale al pasar el ratón.
        struct Tool { int index; const char* sprite; const char* name; ImU32 tint; };
        const Tool extra[3] = { { engine.moveToolIndex(), "build/move", "Mover", IM_COL32(150, 200, 255, 255) }, { engine.rotateToolIndex(), "build/rotate", "Girar", IM_COL32(170, 235, 170, 255) }, { engine.removeToolIndex(), "build/remove", "Retirar (devuelve la mitad)", IM_COL32(240, 130, 130, 255) } };
        const float topW = GAP + 3.0f * (TOOL + GAP);
        const ImVec2 tA(screen.x * 0.5f - topW * 0.5f, MARGIN), tB(tA.x + topW, tA.y + TOOL + GAP * 2.0f);
        GuiCards::panel(dl, tA, tB);
        panels.push_back({ tA, tB });
        const char* hover = nullptr;
        for (int n = 0; n < 3; ++n) {
            const ImVec2 a(tA.x + GAP + static_cast<float>(n) * (TOOL + GAP), tA.y + GAP), b(a.x + TOOL, a.y + TOOL);
            ImGui::SetCursorScreenPos(a);
            ImGui::PushID(2000 + n);
            const bool clicked = ImGui::InvisibleButton("##utility", ImVec2(TOOL, TOOL));
            const bool hovered = ImGui::IsItemHovered();
            ImGui::PopID();
            dl->AddRectFilled(a, b, hovered ? IM_COL32(70, 70, 96, 255) : GuiStyle::SURFACE, 10.0f);
            if (static_cast<int>(build.tool) == extra[n].index) dl->AddRect(a, b, GuiCards::SELECT, 10.0f, 0, 2.5f);
            detail::icon(dl, extra[n].sprite, ImVec2(a.x + 6.0f, a.y + 6.0f), ImVec2(b.x - 6.0f, b.y - 6.0f), extra[n].name);
            if (hovered) hover = extra[n].name;
            if (clicked) { selected = extra[n].index; infoTool = -1; }
        }
        if (hover) {
            const ImVec2 size(GuiCards::textWidth(hover, 0.9f), ImGui::GetFontSize() * 0.9f);
            const ImVec2 a(screen.x * 0.5f - size.x * 0.5f - 10.0f, tB.y + 6.0f), b(a.x + size.x + 20.0f, a.y + size.y + 12.0f);
            dl->AddRectFilled(a, b, IM_COL32(20, 20, 30, 235), 8.0f);
            GuiCards::centeredText(dl, ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f), IM_COL32(255, 255, 255, 255), hover, 0.9f);
        }

        // Ayuda y aviso de la pieza.
        GuiCards::text(dl, ImVec2(MARGIN + 4.0f, MARGIN + 2.0f), IM_COL32(255, 255, 255, 200), "WASD mover cámara · Q/E girar cámara · Rueda zoom · R girar pieza · Clic colocar · ESC salir", 0.75f);
        if (!build.hint.empty()) GuiCards::centeredText(dl, ImVec2(screen.x * 0.5f, MARGIN + TOOL + 52.0f), IM_COL32(255, 150, 120, 255), build.hint.c_str(), 1.1f);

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
        in.overWorld = true;
        for (const auto& zone : panels) if (ImGui::IsMouseHoveringRect(zone.first, zone.second, false)) in.overWorld = false;
        in.place = in.overWorld && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
        in.selectTool = selected;
        engine.updateBuild(io.DeltaTime, in);

        if (GuiInput::backPressed()) {
            engine.exitBuild();
            state = back;
        }
    }
}
