#pragma once
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>
#include "imgui.h"
#include "../gameState.hpp"
#include "../style/guiCards.hpp"
#include "../style/guiStyle.hpp"
#include "../style/icons/itemIcon.hpp"
#include "../../engine/core/gameEngine.hpp"

// Conversación con el Profesor Oak para elegir al pokémon inicial. Lo que se ofrece son las pokéballs que quedan en la máquina del inicio (entrenadores distintos se van llevando
// iniciales al azar mientras el jugador no habla con Oak). Si no queda ninguna, Oak explica que el jugador llega tarde y de la máquina salen las pokéballs de reserva.
// Devuelve true al terminar de hablar (la elección se hace después, usando la máquina).
namespace StarterComponent {
    namespace detail {
        inline int stage = 0;     // 0 = Oak habla, 1 = elegir (pantalla de la máquina, solo con los sprites de los iniciales que quedan)
        inline int page = 0;      // línea de Oak
        inline int selected = -1; // inicial marcado (id de especie)
        inline float scroll = 0.0f; // desplazamiento de la lista cuando no caben todos
        inline bool fresh = true; // primer fotograma tras abrir la interfaz: el escenario decide si Oak habla o se elige

        inline void reset() { stage = 0; page = 0; selected = -1; scroll = 0.0f; fresh = true; }

        // Lo que dice Oak antes de dejar elegir.
        inline std::vector<std::string> lines(const Scene::StarterOffer& offer, const std::string& player) {
            if (offer.late) return {
                "¡Vaya, " + player + ", has llegado tarde! Otros entrenadores han venido a recoger a su pokémon inicial antes que tú y ya no queda ninguno en la máquina.",
                "Pero no te preocupes: para situaciones como esta guardé tres pokéballs de emergencia en un compartimento secreto de la máquina. ¡Mira, ya se está abriendo! Usa la máquina y elige una de ellas." };
            if (offer.taken > 0) return { "¡Hola, " + player + "! " + std::string(offer.taken == 1 ? "Ha venido un entrenador" : "Han venido " + std::to_string(offer.taken) + " entrenadores") + " a recoger su inicial, pero todavía quedan algunos. Usa la máquina y elige al que será tu compañero." };
            return { "¡Hola, " + player + "! Aquí están los pokémon iniciales. Usa la máquina y elige al que será tu compañero." };
        }
    }

    inline bool render(GameEngine& engine) {
        const GameData& data = engine.data();
        engine.starterTick((std::min)(ImGui::GetIO().DeltaTime, 0.25f)); // las pokéballs de reserva salen de la máquina mientras se ve la escena
        const Scene::StarterOffer offer = engine.starterOffer();
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        ImDrawList* dl = ImGui::GetWindowDrawList();

        if (detail::fresh) { detail::fresh = false; detail::stage = offer.picking ? 1 : 0; }

        if (detail::stage == 1) { // pantalla de elección: solo el sprite de cada inicial que queda en la máquina
            const int count = static_cast<int>(offer.species.size());
            // Todos los iniciales a tamaño completo: se reparten en filas y, si no caben en pantalla, se pasa de fila con la rueda del ratón o con los botones.
            const float availW = screen.x - 120.0f, availH = screen.y - 40.0f - 150.0f - 70.0f;
            const float cell = 150.0f, gap = 22.0f;
            const int perRow = (std::max)(1, (std::min)(count, static_cast<int>((availW + gap) / (cell + gap))));
            const int rows = (count + perRow - 1) / perRow;
            const int visibleRows = (std::max)(1, (std::min)(rows, static_cast<int>((availH + gap) / (cell + gap))));
            const float radius = cell * 0.41f, listH = visibleRows * (cell + gap) - gap, maxScroll = (std::max)(0.0f, rows * (cell + gap) - gap - listH);
            const float w = (std::max)(600.0f, perRow * cell + (perRow - 1) * gap + 80.0f), h = 150.0f + listH + 70.0f;
            const ImVec2 a((screen.x - w) * 0.5f, (std::max)(20.0f, (screen.y - h) * 0.5f)), b(a.x + w, a.y + h);
            GuiCards::panel(dl, a, b);
            GuiCards::text(dl, ImVec2(a.x + 30.0f, a.y + 22.0f), IM_COL32(255, 215, 90, 255), "Elige a tu pokémon inicial", 1.3f);
            if (maxScroll > 0.0f) detail::scroll = (std::clamp)(detail::scroll - ImGui::GetIO().MouseWheel * (cell + gap) * 0.5f, 0.0f, maxScroll); else detail::scroll = 0.0f;
            const float listTop = a.y + 90.0f;
            dl->PushClipRect(ImVec2(a.x, listTop - 4.0f), ImVec2(b.x, listTop + listH + 4.0f), true);
            for (int i = 0; i < count; ++i) {
                const int row = i / perRow, col = i % perRow, inRow = (std::min)(perRow, count - row * perRow);
                const float rowWidth = inRow * cell + (inRow - 1) * gap;
                const ImVec2 topLeft(a.x + (w - rowWidth) * 0.5f + col * (cell + gap), listTop + row * (cell + gap) - detail::scroll);
                if (topLeft.y + cell < listTop - 4.0f || topLeft.y > listTop + listH + 4.0f) continue; // fuera del recuadro visible
                const int id = offer.species[static_cast<size_t>(i)]->id;
                ImGui::SetCursorScreenPos(topLeft);
                const bool picked = detail::selected == id;
                if (GuiCards::button(("##starterPick" + std::to_string(id)).c_str(), "", ImVec2(cell, cell), true, picked ? IM_COL32(40, 150, 120, 255) : IM_COL32(60, 64, 84, 255))) detail::selected = id;
                const ImVec2 centre(topLeft.x + cell * 0.5f, topLeft.y + cell * 0.5f - 6.0f);
                if (picked) dl->AddCircle(centre, radius + 6.0f, IM_COL32(255, 215, 90, 255), 40, 4.0f);
                ItemIcon::creature(dl, centre, radius, id, picked ? 1.0f : 0.85f, 0.0f, false);
                const std::string& label = offer.species[static_cast<size_t>(i)]->name;
                GuiCards::text(dl, ImVec2(centre.x - label.size() * 4.6f, topLeft.y + cell - 22.0f), picked ? IM_COL32(255, 215, 90, 255) : IM_COL32(225, 228, 240, 255), label.c_str(), 0.95f);
            }
            dl->PopClipRect();
            if (maxScroll > 0.0f) {
                GuiCards::text(dl, ImVec2(b.x - 470.0f, a.y + 30.0f), IM_COL32(170, 175, 195, 255), "Rueda del ratón o botones: ver más", 0.85f);
                ImGui::SetCursorScreenPos(ImVec2(b.x - 190.0f, a.y + 22.0f));
                if (GuiCards::button("##starterUp", "SUBIR", ImVec2(76.0f, 34.0f), detail::scroll > 0.0f, IM_COL32(60, 64, 84, 255))) detail::scroll = (std::max)(0.0f, detail::scroll - (cell + gap));
                ImGui::SetCursorScreenPos(ImVec2(b.x - 106.0f, a.y + 22.0f));
                if (GuiCards::button("##starterDown", "BAJAR", ImVec2(76.0f, 34.0f), detail::scroll < maxScroll, IM_COL32(60, 64, 84, 255))) detail::scroll = (std::min)(maxScroll, detail::scroll + (cell + gap));
            }
            const float by = b.y - 56.0f;
            ImGui::SetCursorScreenPos(ImVec2(b.x - 520.0f, by));
            if (GuiCards::button("##starterBack", "VOLVER", ImVec2(170.0f, 40.0f), true, IM_COL32(110, 60, 60, 255))) { detail::reset(); return true; }
            ImGui::SetCursorScreenPos(ImVec2(b.x - 330.0f, by));
            std::string okLabel = "ELEGIR";
            for (const PokemonSpecies* sp : offer.species) if (sp->id == detail::selected) okLabel = "ELEGIR A " + sp->name;
            if (GuiCards::button("##starterOk", okLabel.c_str(), ImVec2(290.0f, 40.0f), detail::selected >= 0, IM_COL32(40, 150, 120, 255))) {
                engine.starterChoose(detail::selected);
                detail::reset();
                return true;
            }
            return false;
        }

        if (detail::stage == 0) { // Oak habla: cuadro de diálogo abajo, la máquina se ve detrás
            const std::vector<std::string> lines = detail::lines(offer, engine.playerName());
            if (offer.late && detail::page >= static_cast<int>(lines.size()) - 1) engine.starterContinue(); // en la última frase se abre el compartimento secreto
            const float w = (std::min)(860.0f, screen.x - 80.0f), h = 150.0f;
            const ImVec2 a((screen.x - w) * 0.5f, screen.y - h - 40.0f), b(a.x + w, a.y + h);
            GuiCards::panel(dl, a, b);
            GuiCards::text(dl, ImVec2(a.x + 24.0f, a.y + 16.0f), IM_COL32(255, 215, 90, 255), "Profesor Oak", 1.1f);
            ImGui::SetCursorScreenPos(ImVec2(a.x + 24.0f, a.y + 46.0f));
            ImGui::PushTextWrapPos(b.x - 24.0f);
            ImGui::TextUnformatted(lines[static_cast<size_t>((std::min)(detail::page, static_cast<int>(lines.size()) - 1))].c_str());
            ImGui::PopTextWrapPos();
            ImGui::SetCursorScreenPos(ImVec2(b.x - 190.0f, b.y - 54.0f));
            if (GuiCards::button("##starterNext", "CONTINUAR", ImVec2(170.0f, 40.0f), true, IM_COL32(40, 150, 120, 255))) {
                if (++detail::page >= static_cast<int>(lines.size())) { detail::reset(); return true; }
            }
            return false;
        }

    return false;
    }
}
