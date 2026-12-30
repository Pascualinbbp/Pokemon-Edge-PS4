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

// Dos pantallas con el mismo diseño de tarjetas:
//  - la estación de la base: subir el nivel de la base (más trabajadores y más estaciones) y entrar en el modo construcción;
//  - una mesa de trabajo (parcela de cultivo, de árboles, mina...): su nivel propio, lo que mejora al subirla y, en las de extracción, qué material sacar.
// Todo sale de la base de datos: aquí solo se dibuja. ESC cierra.
namespace BaseComponent {
    namespace detail {
        constexpr float CARD_W = 270.0f, CARD_H = 270.0f, GAP = 16.0f, PAD = 26.0f;

        // Tarjeta clicable; devuelve true si se pulsó estando lista.
        inline bool card(ImDrawList* dl, int id, float x, float y, float w, float h, bool ready) {
            ImGui::SetCursorScreenPos(ImVec2(x, y));
            ImGui::PushID(id);
            const bool clicked = ImGui::InvisibleButton("##card", ImVec2(w, h));
            const bool hovered = ImGui::IsItemHovered();
            ImGui::PopID();
            dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), hovered && ready ? IM_COL32(70, 70, 96, 255) : GuiStyle::SURFACE, 14.0f);
            if (hovered && ready) dl->AddRect(ImVec2(x - 2.0f, y - 2.0f), ImVec2(x + w + 2.0f, y + h + 2.0f), GuiCards::SELECT, 16.0f, 0, 2.0f);
            return clicked && ready;
        }

        inline ImVec2 frame(ImDrawList* dl, int cards, const char* title) {
            const ImVec2 screen = ImGui::GetIO().DisplaySize;
            ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0.0f, 0.0f), screen, IM_COL32(0, 0, 0, 150));
            const float width = cards * CARD_W + (cards - 1) * GAP + PAD * 2.0f, height = CARD_H + PAD * 2.0f + 60.0f;
            const ImVec2 origin((screen.x - width) * 0.5f, (screen.y - height) * 0.5f);
            GuiCards::panel(dl, origin, ImVec2(origin.x + width, origin.y + height));
            GuiCards::centeredText(dl, ImVec2(origin.x + width * 0.5f, origin.y + PAD + 6.0f), IM_COL32(255, 255, 255, 255), title, 1.3f);
            return origin;
        }
    }

    // La estación de la base.
    inline void renderBase(GameState& state, GameState back, GameEngine& engine) {
        using namespace detail;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const Scene::BaseUpgrade up = engine.baseUpgrade();
        char title[96];
        std::snprintf(title, sizeof(title), "ESTACIÓN DE LA BASE   Nivel %d   ·   %d pokémon trabajadores", up.level + 1, up.workers);
        const ImVec2 origin = frame(dl, 2, title);
        const float y = origin.y + PAD + 48.0f;

        float x = origin.x + PAD;
        const bool ready = up.available && up.affordable;
        if (card(dl, 0, x, y, CARD_W, CARD_H, ready)) engine.upgradeBase();
        const float cx = x + CARD_W * 0.5f;
        if (up.available) {
            char name[64];
            std::snprintf(name, sizeof(name), "Subir la base al nivel %d", up.nextLevel + 1);
            GuiCards::centeredText(dl, ImVec2(cx, y + 28.0f), IM_COL32(255, 255, 255, 255), name, 1.0f);
            float line = y + 56.0f;
            if (up.nextWorkers > up.workers) { char t[64]; std::snprintf(t, sizeof(t), "+%d pokémon trabajador", up.nextWorkers - up.workers); GuiCards::centeredText(dl, ImVec2(cx, line), GuiStyle::MUTED, t, 0.8f); line += 20.0f; }
            for (const std::string& unlock : up.unlocks) { GuiCards::centeredText(dl, ImVec2(cx, line), GuiStyle::MUTED, unlock.c_str(), 0.8f); line += 20.0f; }
            line = CostList::draw(dl, engine, cx, (std::max)(line + 10.0f, y + 128.0f), up.cost);
            GuiCards::centeredText(dl, ImVec2(cx, y + CARD_H - 28.0f), ready ? IM_COL32(255, 215, 90, 255) : GuiStyle::MUTED, ready ? "Clic: subir de nivel" : "Faltan materiales", 0.95f);
        } else {
            GuiCards::centeredText(dl, ImVec2(cx, y + 28.0f), GuiStyle::MUTED, "Base al nivel máximo", 1.0f);
        }

        x += CARD_W + GAP;
        if (card(dl, 1, x, y, CARD_W, CARD_H, true) && engine.enterBuild()) state = GameState::BUILD;
        GuiCards::centeredText(dl, ImVec2(x + CARD_W * 0.5f, y + 28.0f), IM_COL32(255, 255, 255, 255), "Modo construcción", 1.0f);
        GuiCards::centeredText(dl, ImVec2(x + CARD_W * 0.5f, y + 70.0f), GuiStyle::MUTED, "Cámara cenital: coloca las", 0.78f);
        GuiCards::centeredText(dl, ImVec2(x + CARD_W * 0.5f, y + 92.0f), GuiStyle::MUTED, "estaciones que permita el", 0.78f);
        GuiCards::centeredText(dl, ImVec2(x + CARD_W * 0.5f, y + 114.0f), GuiStyle::MUTED, "nivel de tu base", 0.78f);
        GuiCards::centeredText(dl, ImVec2(x + CARD_W * 0.5f, y + CARD_H - 28.0f), IM_COL32(255, 215, 90, 255), "Clic: construir", 0.95f);
        GuiCards::text(dl, ImVec2(origin.x + PAD, origin.y + CARD_H + PAD * 2.0f + 70.0f), GuiStyle::MUTED, "ESC: cerrar", 0.9f);
        if (GuiInput::backPressed()) state = back;
    }

    // Una mesa de trabajo.
    inline void renderStation(GameState& state, GameState back, GameEngine& engine, int index) {
        using namespace detail;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const Scene::StationInfo info = engine.stationInfo(index);
        if (info.index < 0) { state = back; return; }
        const bool hasOutputs = !info.outputs.empty();
        char title[96];
        std::snprintf(title, sizeof(title), "%s   Nivel %d / %d", info.name.c_str(), info.level, info.maxLevel);
        const ImVec2 origin = frame(dl, hasOutputs ? 2 : 1, title);
        const float y = origin.y + PAD + 48.0f;
        float x = origin.x + PAD;

        const bool ready = info.canUpgrade && info.affordable;
        if (card(dl, 0, x, y, CARD_W, CARD_H, ready)) engine.upgradeStation(index);
        const float cx = x + CARD_W * 0.5f;
        char text[96];
        float line = y + 28.0f;
        const auto stat = [&](const char* label, int now, int next, const char* unit) {
            if (info.canUpgrade && next != now) std::snprintf(text, sizeof(text), "%s: %d%s  >  %d%s", label, now, unit, next, unit);
            else std::snprintf(text, sizeof(text), "%s: %d%s", label, now, unit);
            GuiCards::centeredText(dl, ImVec2(cx, line), IM_COL32(255, 255, 255, 255), text, 0.9f);
            line += 24.0f;
        };
        if (info.plants) stat("Huecos", info.slots, info.nextSlots, "");
        stat("Cosecha", info.yieldPercent, info.nextYieldPercent, "%");
        stat("Tiempo", info.timePercent, info.nextTimePercent, "%");
        if (info.canUpgrade) {
            std::snprintf(text, sizeof(text), "Subir al nivel %d", info.level + 1);
            GuiCards::centeredText(dl, ImVec2(cx, line + 6.0f), GuiStyle::MUTED, text, 0.85f);
            CostList::draw(dl, engine, cx, line + 34.0f, info.cost);
            GuiCards::centeredText(dl, ImVec2(cx, y + CARD_H - 28.0f), ready ? IM_COL32(255, 215, 90, 255) : GuiStyle::MUTED, ready ? "Clic: mejorar" : "Faltan materiales", 0.95f);
        } else {
            GuiCards::centeredText(dl, ImVec2(cx, line + 10.0f), GuiStyle::MUTED, "Nivel máximo", 0.95f);
        }

        if (hasOutputs) { // qué material saca (solo los que el nivel de la mesa ya desbloquea)
            x += CARD_W + GAP;
            dl->AddRectFilled(ImVec2(x, y), ImVec2(x + CARD_W, y + CARD_H), GuiStyle::SURFACE, 14.0f);
            GuiCards::centeredText(dl, ImVec2(x + CARD_W * 0.5f, y + 26.0f), IM_COL32(255, 255, 255, 255), "Material a sacar", 1.0f);
            float oy = y + 54.0f;
            int id = 10;
            for (const Scene::StationInfo::Output& out : info.outputs) {
                const float h = 46.0f;
                ImGui::SetCursorScreenPos(ImVec2(x + 14.0f, oy));
                ImGui::PushID(id++);
                const bool clicked = ImGui::InvisibleButton("##output", ImVec2(CARD_W - 28.0f, h));
                const bool hovered = ImGui::IsItemHovered();
                ImGui::PopID();
                dl->AddRectFilled(ImVec2(x + 14.0f, oy), ImVec2(x + CARD_W - 14.0f, oy + h), out.current ? IM_COL32(60, 110, 80, 255) : hovered && out.unlocked ? IM_COL32(70, 70, 96, 255) : IM_COL32(40, 40, 58, 255), 10.0f);
                if (out.unlocked) GuiCards::centeredText(dl, ImVec2(x + CARD_W * 0.5f, oy + 23.0f), IM_COL32(255, 255, 255, 255), out.name.c_str(), 0.95f);
                else { std::snprintf(text, sizeof(text), "%s (nivel %d)", out.name.c_str(), out.minLevel); GuiCards::centeredText(dl, ImVec2(x + CARD_W * 0.5f, oy + 23.0f), GuiStyle::MUTED, text, 0.85f); }
                if (clicked && out.unlocked) engine.setStationOutput(index, out.nodeId);
                oy += h + 8.0f;
            }
        }
        GuiCards::text(dl, ImVec2(origin.x + PAD, origin.y + CARD_H + PAD * 2.0f + 70.0f), GuiStyle::MUTED, "ESC: cerrar", 0.9f);
        if (GuiInput::backPressed()) state = back;
    }

    inline void render(GameState& state, GameState back, GameEngine& engine) {
        const int focus = engine.baseFocus();
        if (focus < 0) renderBase(state, back, engine);
        else renderStation(state, back, engine, focus);
    }
}
