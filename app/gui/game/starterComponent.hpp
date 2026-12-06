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
// Devuelve true al terminar de hablar (la elección se hace después, acercándose a las pokéballs de la máquina).
namespace StarterComponent {
    namespace detail {
        inline int stage = 0;     // 0 = Oak habla, 1 = elegir
        inline int page = 0;      // línea de Oak

        inline void reset() { stage = 0; page = 0; }

        // Lo que dice Oak antes de dejar elegir.
        inline std::vector<std::string> lines(const Scene::StarterOffer& offer) {
            if (offer.late) return {
                "¡Vaya, has llegado tarde! Otros entrenadores han venido a recoger a su pokémon inicial antes que tú y ya no queda ninguno en la máquina.",
                "Pero no te preocupes: para situaciones como esta guardé dos pokéballs de emergencia en un compartimento secreto de la máquina. ¡Mira, ya se está abriendo! Acércate a la máquina y elige una de ellas." };
            if (offer.taken > 0) return { std::string(offer.taken == 1 ? "Ha venido un entrenador" : "Han venido " + std::to_string(offer.taken) + " entrenadores") + " a recoger su inicial, pero todavía quedan algunos. Acércate a la máquina y elige al que será tu compañero." };
            return { "¡Aquí están los pokémon iniciales! Acércate a la máquina, mira cada pokéball y elige al que será tu compañero." };
        }
    }

    inline bool render(GameEngine& engine) {
        const GameData& data = engine.data();
        engine.starterTick((std::min)(ImGui::GetIO().DeltaTime, 0.25f)); // las pokéballs de reserva salen de la máquina mientras se ve la escena
        const Scene::StarterOffer offer = engine.starterOffer();
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        ImDrawList* dl = ImGui::GetWindowDrawList();

        if (detail::stage == 0) { // Oak habla: cuadro de diálogo abajo, la máquina se ve detrás
            const std::vector<std::string> lines = detail::lines(offer);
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
