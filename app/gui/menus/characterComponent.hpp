#pragma once
#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>
#include "imgui.h"
#ifdef __ORBIS__
#include <orbis/CommonDialog.h>
#include <orbis/ImeDialog.h>
#include <orbis/Sysmodule.h>
#include <orbis/UserService.h>
#endif
#include "../gameState.hpp"
#include "../style/guiCards.hpp"
#include "../style/guiStyle.hpp"
#include "../window/guiInput.hpp"

// Personalización del personaje, antes de generar el mundo de una partida nueva: nombre y chico/chica.
// PC: teclado físico (InputText). PS4: teclado integrado del sistema (diálogo IME).
namespace CharacterComponent {
    inline constexpr int MAX_NAME = 12;

    namespace detail {
        inline char name[MAX_NAME + 1] = "";
        inline bool female = false;
        inline bool fresh = true;
        inline int filter(ImGuiInputTextCallbackData* data) {
            const ImWchar c = data->EventChar;
            return (c < 128 && (std::isalnum(static_cast<int>(c)) || c == ' ')) ? 0 : 1;
        }
#ifdef __ORBIS__
        inline bool imeOpen = false;
        inline wchar_t imeBuffer[MAX_NAME + 1];
        inline wchar_t imeText[MAX_NAME + 1];
        inline void openIme() {
            static bool loaded = false;
            if (!loaded) { sceSysmoduleLoadModule(ORBIS_SYSMODULE_IME_DIALOG); sceCommonDialogInitialize(); loaded = true; }
            OrbisUserServiceUserId user = 0;
            sceUserServiceGetInitialUser(&user);
            std::memset(imeBuffer, 0, sizeof(imeBuffer));
            for (int i = 0; name[i] && i < MAX_NAME; ++i) imeBuffer[i] = static_cast<wchar_t>(name[i]);
            std::memset(imeText, 0, sizeof(imeText));
            for (int i = 0; imeBuffer[i]; ++i) imeText[i] = imeBuffer[i];
            static wchar_t title[] = L"Nombre del personaje";
            OrbisImeDialogSetting setting;
            std::memset(&setting, 0, sizeof(setting));
            setting.userId = static_cast<uint32_t>(user);
            setting.type = ORBIS_TYPE_BASIC_LATIN;
            setting.supportedLanguages = 0;
            setting.enterLabel = ORBIS_BUTTON_LABEL_DEFAULT;
            setting.inputMethod = ORBIS__DEFAULT;
            setting.filter = nullptr;
            setting.option = 0;
            setting.maxTextLength = MAX_NAME;
            setting.inputTextBuffer = imeBuffer;
            setting.posx = 480.0f; setting.posy = 270.0f;
            setting.horizontalAlignment = ORBIS_H_CENTER;
            setting.verticalAlignment = ORBIS_V_CENTER;
            setting.placeholder = nullptr;
            setting.title = title;
            if (sceImeDialogInit(&setting, nullptr) == 0) imeOpen = true;
        }
        // Recoge el resultado del teclado del sistema cuando se cierra.
        inline void pollIme() {
            if (!imeOpen || sceImeDialogGetStatus() != ORBIS_DIALOG_STATUS_STOPPED) return;
            OrbisDialogResult result;
            std::memset(&result, 0, sizeof(result));
            sceImeDialogGetResult(&result);
            if (result.endstatus == ORBIS_DIALOG_OK) {
                int n = 0;
                for (int i = 0; imeBuffer[i] && n < MAX_NAME; ++i) {
                    const wchar_t c = imeBuffer[i];
                    if (c < 128 && (std::isalnum(static_cast<int>(c)) || c == L' ')) name[n++] = static_cast<char>(c);
                }
                name[n] = '\0';
            }
            sceImeDialogTerm();
            imeOpen = false;
        }
#endif
    }

    enum class Result { NONE, CONFIRM };

    // Devuelve CONFIRM al pulsar COMENZAR con un nombre válido (outName y outFemale ya rellenos).
    inline Result render(GameState& state, std::string& outName, bool& outFemale) {
        using namespace detail;
        if (fresh) { fresh = false; name[0] = '\0'; female = false; }
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        constexpr float MARGIN = 48.0f;
        #ifdef __ORBIS__
        const bool ime = imeOpen;
#else
        const bool ime = false;
#endif
        if (GuiCards::backButton(ImVec2(MARGIN, MARGIN - 8.0f)) || (!ime && GuiInput::backPressed())) { fresh = true; state = GameState::MAIN_MENU; return Result::NONE; }
        GuiCards::text(dl, ImVec2(MARGIN + 140.0f, MARGIN - 6.0f), IM_COL32(255, 255, 255, 255), "TU PERSONAJE", 1.6f);

        const float width = (std::min)(700.0f, screen.x - MARGIN * 2.0f);
        const ImVec2 a((screen.x - width) * 0.5f, MARGIN + 56.0f), b(a.x + width, screen.y - MARGIN * 0.6f);
        GuiCards::panel(dl, a, b);
        // Todo se encoge si la pantalla es baja, para que el teclado entre siempre en el panel.
        const float f = (std::min)(1.0f, (b.y - a.y) / 470.0f);
        float y = a.y + 14.0f * f;

        GuiCards::text(dl, ImVec2(a.x + 24.0f, y), IM_COL32(255, 215, 90, 255), "Nombre", 1.1f);
        y += 28.0f * f;
        ImGui::SetCursorScreenPos(ImVec2(a.x + 24.0f, y));
#ifdef __ORBIS__
        pollIme();
        if (GuiCards::button("##charName", name[0] ? name : "PULSA PARA ESCRIBIR TU NOMBRE", ImVec2(width - 48.0f, 34.0f * f), !imeOpen, IM_COL32(60, 64, 90, 255))) openIme();
#else
        ImGui::SetNextItemWidth(width - 48.0f);
        ImGui::InputTextWithHint("##charName", "Escribe tu nombre", name, sizeof(name), ImGuiInputTextFlags_CallbackCharFilter, filter);
#endif
        y += 44.0f * f;

        GuiCards::text(dl, ImVec2(a.x + 24.0f, y), IM_COL32(255, 215, 90, 255), "Eres", 1.1f);
        y += 28.0f * f;
        const float half = (width - 48.0f - 16.0f) * 0.5f;
        ImGui::SetCursorScreenPos(ImVec2(a.x + 24.0f, y));
        if (GuiCards::button("##charBoy", "CHICO", ImVec2(half, 40.0f * f), true, female ? IM_COL32(70, 70, 92, 255) : IM_COL32(60, 120, 220, 255))) female = false;
        ImGui::SetCursorScreenPos(ImVec2(a.x + 24.0f + half + 16.0f, y));
        if (GuiCards::button("##charGirl", "CHICA", ImVec2(half, 40.0f * f), true, female ? IM_COL32(220, 90, 150, 255) : IM_COL32(70, 70, 92, 255))) female = true;
        y += 52.0f * f;

        // Última fila: espacio, borrar y comenzar.
        std::string trimmed = name;
        while (!trimmed.empty() && trimmed.back() == ' ') trimmed.pop_back();
        size_t lead = 0;
        while (lead < trimmed.size() && trimmed[lead] == ' ') ++lead;
        trimmed = trimmed.substr(lead);
        y += 16.0f * f;
        ImGui::SetCursorScreenPos(ImVec2(a.x + 24.0f, y));
        if (GuiCards::button("##charOk", "COMENZAR", ImVec2(width - 48.0f, 46.0f * f), !trimmed.empty(), IM_COL32(40, 150, 120, 255))) {
            outName = trimmed;
            outFemale = female;
            fresh = true;
            return Result::CONFIRM;
        }
        return Result::NONE;
    }
}
