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
// Devuelve el id de la especie elegida cuando el jugador la confirma, o -1 mientras tanto.
namespace StarterComponent {
    namespace detail {
        inline int selected = -1; // id de la especie marcada
        inline int stage = 0;     // 0 = Oak habla, 1 = elegir
        inline int page = 0;      // línea de Oak

        inline void reset() { selected = -1; stage = 0; page = 0; }

        // Lo que dice Oak antes de dejar elegir.
        inline std::vector<std::string> lines(const Scene::StarterOffer& offer) {
            if (offer.late) return {
                "¡Vaya, has llegado tarde! Otros entrenadores han venido a recoger a su pokémon inicial antes que tú y ya no queda ninguno en la máquina.",
                "Pero no te preocupes: para situaciones como esta guardé dos pokéballs de emergencia en un compartimento secreto de la máquina. ¡Mira, ya se está abriendo! Elige una de ellas." };
            if (offer.taken > 0) return { std::string(offer.taken == 1 ? "Ha venido un entrenador" : "Han venido " + std::to_string(offer.taken) + " entrenadores") + " a recoger su inicial, pero todavía quedan estos. ¡Elige al que será tu compañero!" };
            return { "¡Aquí están los pokémon iniciales! Elige al que será tu compañero." };
        }
    }

    inline int render(GameEngine& engine) {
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
                if (++detail::page >= static_cast<int>(lines.size())) detail::stage = 1;
            }
            return -1;
        }

        ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0.0f, 0.0f), screen, IM_COL32(0, 0, 0, 190));
        GuiCards::centeredText(dl, ImVec2(screen.x * 0.5f, 70.0f), IM_COL32(255, 255, 255, 255), "ELIGE A TU POKÉMON INICIAL", 1.8f);
        const std::vector<const PokemonSpecies*>& offered = offer.species;
        const int count = static_cast<int>(offered.size());
        if (count == 0) return -1;
        if (detail::selected >= 0 && std::none_of(offered.begin(), offered.end(), [](const PokemonSpecies* sp) { return sp->id == detail::selected; })) detail::selected = -1;
        if (offer.late) GuiCards::centeredText(dl, ImVec2(screen.x * 0.5f, 110.0f), IM_COL32(255, 215, 90, 255), "Ninguno de los iniciales ha esperado: elige uno de reserva", 1.0f);

        constexpr float CARD_H = 300.0f, GAP = 30.0f;
        const float CARD_W = (std::min)(250.0f, (screen.x - 80.0f - static_cast<float>(count - 1) * GAP) / static_cast<float>(count)); // con más iniciales las tarjetas se estrechan para caber
        const float total = static_cast<float>(count) * CARD_W + static_cast<float>(count - 1) * GAP;
        float x = (screen.x - total) * 0.5f;
        const float y = screen.y * 0.5f - CARD_H * 0.5f - 10.0f;

        int confirmed = -1;
        for (const PokemonSpecies* choice : offered) {
            const PokemonSpecies& species = *choice;
            const ImVec2 a(x, y), b(x + CARD_W, y + CARD_H);
            ImGui::SetCursorScreenPos(a);
            ImGui::PushID(species.id);
            const bool clicked = ImGui::InvisibleButton("##starter", ImVec2(CARD_W, CARD_H));
            const bool hovered = ImGui::IsItemHovered();
            ImGui::PopID();
            if (clicked) detail::selected = species.id;

            const bool chosen = detail::selected == species.id;
            const ImU32 tone = species.types.empty() ? GuiStyle::SURFACE : GuiCards::withAlpha(GuiCards::typeColor(species.types.front()), hovered || chosen ? 240 : 190);
            dl->AddRectFilled(a, b, tone, GuiCards::ROUNDING);
            if (chosen) dl->AddRect(a, b, GuiCards::SELECT, GuiCards::ROUNDING, 0, 3.0f);
            ItemIcon::creature(dl, ImVec2(a.x + CARD_W * 0.5f, a.y + 80.0f), 44.0f, species.id);
            GuiCards::centeredText(dl, ImVec2(a.x + CARD_W * 0.5f, a.y + 150.0f), IM_COL32(255, 255, 255, 255), species.name.c_str(), 1.4f);

            float chipsWidth = 0.0f;
            for (const int id : species.types) if (const PokemonType* type = data.type(id)) chipsWidth += GuiCards::textWidth(type->name.c_str(), 0.9f) + 22.0f;
            ImVec2 chipAt(a.x + (CARD_W - chipsWidth) * 0.5f, a.y + 176.0f);
            for (const int id : species.types) if (const PokemonType* type = data.type(id)) chipAt.x += GuiCards::typeChip(dl, chipAt, *type) + 6.0f;

            ImGui::SetCursorScreenPos(ImVec2(a.x + 16.0f, a.y + 212.0f));
            ImGui::PushTextWrapPos(a.x + CARD_W - 16.0f);
            ImGui::TextUnformatted(species.description.c_str());
            ImGui::PopTextWrapPos();
            x += CARD_W + GAP;
        }

        ImGui::SetCursorScreenPos(ImVec2(screen.x * 0.5f - 130.0f, y + CARD_H + 36.0f));
        if (GuiCards::button("##confirmStarter", "ELEGIR", ImVec2(260.0f, 46.0f), detail::selected >= 0, IM_COL32(40, 150, 120, 255))) {
            confirmed = detail::selected;
            detail::reset();
        }
        return confirmed;
    }
}
