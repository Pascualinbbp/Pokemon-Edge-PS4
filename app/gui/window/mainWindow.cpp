#include "../../utils/core/crashUtil.hpp"
#include "../../utils/core/loggerUtil.hpp"
#include <chrono>
#include <cstdio>
#include <thread>
#include "mainWindow.hpp"
#include "graphicsDevice.hpp"
#include "guiInput.hpp"
#include "inputHandler.hpp"
#include "../gameState.hpp"
#include "../style/icons/assetTexture.hpp"
#include "../style/guiStyle.hpp"
#include "../menus/titleComponent.hpp"
#include "../menus/menuComponent.hpp"
#include "../menus/slotsComponent.hpp"
#include "../menus/loadingComponent.hpp"
#include "../menus/characterComponent.hpp"
#include "../menus/introComponent.hpp"
#include "../game/hudComponent.hpp"
#include "../menus/pauseComponent.hpp"
#include "../menus/controlsComponent.hpp"
#include "../menus/mapComponent.hpp"
#include "../game/inventoryComponent.hpp"
#include "../game/pokemonComponent.hpp"
#include "../game/pokedexComponent.hpp"
#include "../game/typeChartComponent.hpp"
#include "../game/researchComponent.hpp"
#include "../game/seedComponent.hpp"
#include "../game/shopComponent.hpp"
#include "../game/baseComponent.hpp"
#include "../game/buildComponent.hpp"
#include "../game/battleComponent.hpp"
#include "../game/playerComponent.hpp"
#include "../game/starterComponent.hpp"
#include "../menus/updateComponent.hpp"
#include "../../managers/databaseManager.hpp"
#include "../../managers/saveManager.hpp"
#include "../../managers/sessionManager.hpp"
#include "../../managers/updateManager.hpp"
#include "../../utils/core/pathsUtil.hpp"
#include "../../utils/core/resourceUtil.hpp"
#include "../../utils/core/timeUtil.hpp"
#include "imguiSoft.hpp"
#include "../../utils/platform/platformIo.hpp"

#include <algorithm>
#include <cstdint>
#include "imgui.h"

namespace {
    constexpr double kDeviceRescanSeconds = 1.0;  // la consola no avisa de cambios de mandos: se sondea cada segundo
    constexpr double kMenuPollSeconds = 0.05;     // lectura del mando en los menús (solo con un mando conectado)
    constexpr float kMaxFrameSeconds = 0.1f;     // una pausa larga no debe disparar la simulación
    constexpr float kAutosaveSeconds = 30.0f;    // intervalo del autoguardado (solo cuenta mientras se juega)
    constexpr float kFirstAutosaveSeconds = 10.0f; // primer autoguardado tras entrar a la partida
    constexpr float kSavedNoticeSeconds = 2.5f;  // cuánto se muestra el aviso de guardado en el HUD
    constexpr float kSavedNoticeFadeIn = 0.25f;  // aparición del aviso
    constexpr float kSavedNoticeFadeOut = 0.5f;  // desvanecido final del aviso

    Texture g_logo;
    Texture g_titleBg; // fondo del título: el último fotograma del vídeo de introducción
    GameState g_state = GameState::INTRO; // al arrancar suena primero el vídeo de introducción
    float g_loadTimer = 0.0f;   // segundos desde que empezó la carga
    int g_selectedSlot = -1;    // ranura pendiente de confirmar en la pantalla de reemplazo
    int g_newSlot = -1;         // ranura de la partida nueva mientras se personaliza el personaje
    float g_autosaveTimer = 0.0f;  // segundos de juego desde el último guardado
    float g_savedNotice = 0.0f;    // segundos restantes del aviso de guardado en el HUD
    GameState g_backState = GameState::PLAYING; // a dónde vuelven la mochila y los pokémon al cerrarse (juego o menú de pausa)

    // Opacidad del aviso de guardado: aparece y se desvanece suavemente.
    float savingAlpha() {
        if (g_savedNotice <= 0.0f) return 0.0f;
        const float fadeIn = (kSavedNoticeSeconds - g_savedNotice) / kSavedNoticeFadeIn;
        const float fadeOut = g_savedNotice / kSavedNoticeFadeOut;
        return (std::clamp)((std::min)(fadeIn, fadeOut), 0.0f, 1.0f);
    }

    // Arranca la pantalla de carga de la partida que acaba de prepararse.
    void beginLoading() {
        g_loadTimer = 0.0f;
        g_autosaveTimer = kAutosaveSeconds - kFirstAutosaveSeconds;
        g_savedNotice = 0.0f;
        g_state = GameState::LOADING;
    }

    // Partida nueva: primero se personaliza el personaje (nombre y sexo) y después se genera el mundo.
    void startNewGame(int slot) {
        g_newSlot = slot;
        g_state = GameState::CHARACTER;
    }

    void startSavedGame(int slot) {
        SessionManager::beginSaved(slot);
        beginLoading();
    }
}

void MainWindow::init() {
    constexpr int kBootSteps = 8;
    Platform::bootLog("MainWindow::init: inicio");
    if (!Platform::init()) { Logger::logError("PLATFORM", "No se pudo inicializar el vídeo."); Platform::bootLog("Platform::init FALLÓ"); }
    else Platform::bootLog("Platform::init correcto");
    Platform::bootScreen(1, kBootSteps);
    GraphicsDevice::init();
    Platform::bootLog("GraphicsDevice::init correcto");
    Platform::bootScreen(2, kBootSteps);
    AssetTexture::load("sprites/ui/title_bg.jpg", g_titleBg);
    AssetTexture::load("sprites/ui/logo.png", g_logo); // el logo es opcional: si falla solo se registra
    Platform::bootLog("logo cargado");
    Platform::bootScreen(3, kBootSteps);
    InputHandler::init();
    Platform::bootLog("entrada lista");

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;                                   // sin imgui.ini en disco
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;        // el mando navega los menús
    io.DisplaySize = ImVec2(static_cast<float>(GraphicsDevice::width()), static_cast<float>(GraphicsDevice::height()));
    GuiStyle::applyTheme();
    Platform::bootScreen(4, kBootSteps);
    Platform::bootLog("tema aplicado");
    ImGuiSoft::init();
    Platform::bootLog("ImGui listo");
    Platform::bootScreen(5, kBootSteps);

    SessionManager::engine().init(GraphicsDevice::device());
    Platform::bootLog("motor iniciado");
    Platform::bootScreen(6, kBootSteps);
    SessionManager::engine().setData(DatabaseManager::loadGameData());
    Platform::bootLog("datos del juego cargados");
    Platform::bootScreen(7, kBootSteps);
}

void MainWindow::cleanup() {
    InputHandler::setMouseCapture(false);
    SessionManager::engine().cleanup();
    g_logo.srv.Reset();
    g_titleBg.srv.Reset();

    // ImGui debe cerrarse ANTES de liberar el dispositivo D3D.
    if (ImGui::GetCurrentContext()) {
        ImGuiSoft::shutdown();
        ImGui::DestroyContext();
    }
    GraphicsDevice::cleanup();
    Platform::shutdown();
}

void MainWindow::run() {
    GameEngine& engine = SessionManager::engine();
    TimeUtil::FrameTimer timer;
    TimeUtil::FrameTimer rescanClock;
    int redrawFrames = 2; // frames pendientes de dibujar cuando no hay animación continua
    bool wasPlaying = false;
    Platform::bootLog("bucle principal: primer fotograma");
    if (UpdateManager::active()) g_state = GameState::UPDATING; // con una actualización pendiente, es lo único que se muestra
    InputDevice shownDevice = InputHandler::activeDevice();

    const ImTextureID logoId = (ImTextureID)(intptr_t)g_logo.srv.Get();

    for (bool done = false; !done;) {
        Platform::pumpEvents();
        if (Platform::quitRequested()) done = true;
        if (done) break;
        // La comprobación de versión corre aparte (no retrasa el arranque): si encuentra una nueva mientras se está en los menús, pasa a la pantalla de actualización.
        if ((g_state == GameState::TITLE_SCREEN || g_state == GameState::MAIN_MENU) && UpdateManager::active()) { g_state = GameState::UPDATING; redrawFrames = 2; }
        CrashUtil::heartbeat();

        {   // la consola no avisa de mandos conectados o desconectados: se vuelve a buscar cada segundo
            static double sinceScan = 0.0;
            sinceScan += rescanClock.tick(1.0f);
            if (sinceScan >= kDeviceRescanSeconds) { sinceScan = 0.0; InputHandler::onDeviceChange(); }
        }
        InputHandler::refreshDevices();

        // Al entrar/salir del juego cambia quién lee el mando: el juego (InputHandler) o la interfaz (GuiInput).
        const bool playing = g_state == GameState::PLAYING;
        if (playing != wasPlaying) {
            if (playing) GuiInput::release();
            else GuiInput::suppress();
            wasPlaying = playing;
        }
        InputHandler::setMouseCapture(playing);

        // En los menús el mando también maneja la interfaz: solo se redibuja si algo cambió.
        if (!playing && InputHandler::hasGamepad() && GuiInput::pollChanged()) redrawFrames = 2;

        // El dispositivo activo cambió (mando conectado o desconectado, o cambio de uso): redibujar las ayudas.
        if (const InputDevice device = InputHandler::activeDevice(); device != shownDevice) {
            shownDevice = device;
            redrawFrames = 2;
        }

        if (redrawFrames == 0 && !isAnimated(g_state)) {
            // Espera pasiva. Sin mando (o sin foco) no se despierta nunca por iniciativa propia.
            // Con un mando conectado se despierta cada kMenuPollMs para leerlo: Windows no avisa de
            // las pulsaciones de los mandos Xbox (XInput).
            CrashUtil::idle();
            std::this_thread::sleep_for(std::chrono::duration<double>(InputHandler::hasGamepad() ? kMenuPollSeconds : 0.25));
            timer.reset(); // el tiempo dormido no cuenta como dt
            continue;
        }

        const float dt = timer.tick(kMaxFrameSeconds);
        using HitchClock = std::chrono::steady_clock;
        const auto hitchStart = HitchClock::now();
        double saveMs = 0.0;

        bool justPaused = false;
        if (g_state == GameState::PLAYING) {
            const InputState input = InputHandler::poll(dt);
            if (input.pause || engine.update(dt, input) || input.inventory || input.map || input.pokedex) {
                g_state = input.pause ? GameState::PAUSED : input.inventory ? GameState::PLAYER : input.map ? GameState::MAP : input.pokedex ? GameState::POKEDEX : GameState::PAUSED;
                g_backState = GameState::PLAYING;
                redrawFrames = 2;
                justPaused = true;
            } else if (engine.takeStarterSave()) {
                SessionManager::saveCurrent(); // se acaba de elegir el inicial en la máquina
            } else if (engine.takeStarterRequest()) {
                g_state = GameState::STARTER; // el Profesor Oak ofrece los iniciales
                StarterComponent::detail::reset();
                redrawFrames = 2;
                justPaused = true;
            } else if (engine.takeSeedRequest()) {
                g_state = GameState::SEEDS;
                g_backState = GameState::PLAYING;
                redrawFrames = 2;
                justPaused = true;
            } else if (engine.takeBaseRequest()) {
                g_state = GameState::BASE;
                g_backState = GameState::PLAYING;
                redrawFrames = 2;
                justPaused = true;
            } else if (engine.takeBattleRequest()) {
                g_state = GameState::BATTLE;
                g_backState = GameState::PLAYING;
                BattleComponent::begin();
                redrawFrames = 2;
                justPaused = true;
            } else if (engine.takeShopRequest()) {
                g_state = GameState::SHOP;
                g_backState = GameState::PLAYING;
                ShopComponent::reset();
                redrawFrames = 2;
                justPaused = true;
            } else if (engine.takeResearchRequest()) {
                g_state = GameState::RESEARCH;
                g_backState = GameState::PLAYING;
                redrawFrames = 2;
                justPaused = true;
            } else {
                g_savedNotice = (std::max)(0.0f, g_savedNotice - dt);
                g_autosaveTimer += dt;
                if (g_autosaveTimer >= kAutosaveSeconds) {
                    g_autosaveTimer = 0.0f;
                    const auto saveStart = HitchClock::now();
                    if (SessionManager::saveCurrent()) g_savedNotice = kSavedNoticeSeconds;
                    saveMs = std::chrono::duration<double, std::milli>(HitchClock::now() - saveStart).count();
                }
            }
        } else if (g_state == GameState::LOADING) {
            g_loadTimer += dt;
        }

        const auto hitchUpdated = HitchClock::now();
        // GUI: fondo de la GUI. Juego: fondo propio del motor.
        const bool inGame = isInGame(g_state);
        CrashUtil::stage("fotograma: empezar");
        GraphicsDevice::beginFrame(inGame ? GameEngine::CLEAR_COLOR : GuiStyle::BACKGROUND);
        if (inGame) engine.render(GraphicsDevice::context(), GraphicsDevice::width(), GraphicsDevice::height());
        const auto hitchRendered = HitchClock::now();

        CrashUtil::stage("fotograma: interfaz");
        ImGuiSoft::newFrame();
        if (g_state != GameState::PLAYING) GuiInput::feed();
        ImGui::NewFrame();
        // El ESC que acaba de pausar el juego no debe llegar también al menú de pausa (la cerraría al instante).
        if (justPaused) ImGui::GetIO().ClearInputKeys();

        const GameState prevState = g_state;

        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
        ImGui::Begin("MainCanvas", nullptr,
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoBringToFrontOnFocus);
        {
            static const char* const STAGES[] = { "interfaz: TITLE_SCREEN", "interfaz: MAIN_MENU", "interfaz: LOAD_MENU", "interfaz: REPLACE_MENU", "interfaz: LOADING", "interfaz: PLAYING", "interfaz: PAUSED", "interfaz: CONTROLS",
                "interfaz: MAP", "interfaz: INVENTORY", "interfaz: POKEDEX", "interfaz: TYPES", "interfaz: POKEMON", "interfaz: STARTER", "interfaz: PLAYER", "interfaz: RESEARCH", "interfaz: BATTLE",
                "interfaz: SHOP", "interfaz: SEEDS", "interfaz: PC", "interfaz: BASE", "interfaz: BUILD", "interfaz: UPDATING", "interfaz: INTRO", "interfaz: CHARACTER" };
            CrashUtil::stage(STAGES[static_cast<int>(g_state)]); // la etapa dice en qué pantalla estaba el juego al cerrarse
        }
        switch (g_state) {
            case GameState::TITLE_SCREEN:
                TitleComponent::render(g_state, logoId, g_logo.width, g_logo.height, (ImTextureID)(intptr_t)g_titleBg.srv.Get());
                break;
            case GameState::MAIN_MENU:
                switch (MenuComponent::render(g_state, SaveManager::hasSaves())) {
                    case MenuComponent::Action::NEW_GAME: {
                        const int slot = SaveManager::freeSlot();
                        if (slot >= 0) startNewGame(slot);
                        else g_state = GameState::REPLACE_MENU; // todas ocupadas: hay que eliminar una
                        break;
                    }
                    case MenuComponent::Action::LOAD_GAME:
                        g_state = GameState::LOAD_MENU;
                        break;
                    case MenuComponent::Action::NONE:
                        break;
                }
                break;
            case GameState::LOAD_MENU: {
                const int slot = SlotsComponent::renderLoad(g_state);
                if (slot >= 0) startSavedGame(slot);
                break;
            }
            case GameState::REPLACE_MENU: {
                const int slot = SlotsComponent::renderReplace(g_state, g_selectedSlot);
                if (slot >= 0) {
                    SaveManager::remove(slot);
                    startNewGame(slot);
                }
                break;
            }
            case GameState::INTRO: {
                bool introStarted = false;
                if (IntroComponent::render(g_state, introStarted)) { engine.stopIntroAudio(); redrawFrames = 2; }
                else if (introStarted) engine.startIntroAudio();
                engine.tickIntroAudio(ImGui::GetIO().DeltaTime);
                break;
            }
            case GameState::CHARACTER: {
                std::string characterName;
                bool characterFemale = false;
                if (CharacterComponent::render(g_state, characterName, characterFemale) == CharacterComponent::Result::CONFIRM) {
                    SessionManager::beginNew(g_newSlot, characterName, characterFemale);
                    beginLoading();
                }
                break;
            }
            case GameState::LOADING:
                if (LoadingComponent::render(g_state, g_loadTimer, SessionManager::loadReady())) SessionManager::finishLoad();
                break;
            case GameState::PLAYING:
                HudComponent::render(InputHandler::activeDevice(), engine.status(), savingAlpha());
                break;
            case GameState::PAUSED:
                PauseComponent::render(g_state);
                break;
            case GameState::MAP:
                MapComponent::render(g_state, g_backState, engine.status());
                break;
            case GameState::CONTROLS:
                ControlsComponent::render(g_state, InputHandler::activeDevice());
                break;
            case GameState::UPDATING:
                UpdateComponent::render(g_state);
                break;
            case GameState::INVENTORY:
                InventoryComponent::render(g_state, g_backState, engine.data(), engine.storage(), engine.inventory(), engine.progress(), engine.status().farm);
                break;
            case GameState::POKEDEX:
                PokedexComponent::render(g_state, g_backState, engine.data(), engine.storage(), engine.progress());
                break;
            case GameState::TYPES:
                TypeChartComponent::render(g_state, g_backState, engine.data());
                break;
            case GameState::POKEMON:
                PokemonComponent::render(g_state, g_backState, engine.data(), engine.storage(), engine.inventory(), engine.progress(), InputHandler::activeDevice());
                break;
            case GameState::PLAYER:
                PlayerComponent::render(g_state, g_backState, engine.progress(), engine.inventory(), engine.playerName());
                break;
            case GameState::RESEARCH:
                ResearchComponent::render(g_state, g_backState, engine.data(), engine.storage(), engine.inventory());
                break;
            case GameState::SEEDS:
                SeedComponent::render(g_state, g_backState, engine);
                break;
            case GameState::BASE:
                BaseComponent::render(g_state, g_backState, engine);
                break;
            case GameState::BUILD:
                BuildComponent::render(g_state, GameState::PLAYING, engine);
                break;
            case GameState::BATTLE:
                BattleComponent::render(g_state, g_backState, engine);
                break;
            case GameState::SHOP:
                ShopComponent::render(g_state, g_backState, engine);
                break;
            case GameState::PC:
                PokemonComponent::render(g_state, g_backState, engine.data(), engine.storage(), engine.inventory(), engine.progress(), InputHandler::activeDevice(), true);
                break;
            case GameState::STARTER:
                if (StarterComponent::render(engine)) g_state = GameState::PLAYING; // Oak solo habla: el inicial se elige después, en la máquina
                break;
        }
        ImGui::End();
        GuiInput::endFrame();

        ImGui::Render();
        ImGuiSoft::renderDrawData(ImGui::GetDrawData());
        CrashUtil::stage("fotograma: presentar");
        const auto hitchGui = HitchClock::now();
        GraphicsDevice::present();
        {   // un fotograma que tarda más de 70 ms deja en el registro en qué fase se fue el tiempo (para cazar los tirones)
            const auto hitchEnd = HitchClock::now();
            const auto ms = [](HitchClock::time_point a, HitchClock::time_point b) { return std::chrono::duration<double, std::milli>(b - a).count(); };
            if (ms(hitchStart, hitchEnd) > 70.0) {
                char text[256];
                std::snprintf(text, sizeof(text), "fotograma %.0f ms | logica=%.1f (autoguardado %.1f) dibujo3d=%.1f interfaz=%.1f presentar=%.1f | estado=%s",
                    ms(hitchStart, hitchEnd), ms(hitchStart, hitchUpdated), saveMs, ms(hitchUpdated, hitchRendered), ms(hitchRendered, hitchGui), ms(hitchGui, hitchEnd), gameStateName(g_state));
                Logger::logInfo("HITCH", text);
            }
        }

        if (g_state != prevState) {
            Logger::logInfo("STATE", std::string(gameStateName(prevState)) + " -> " + gameStateName(g_state));
            CrashUtil::note("pantalla %.0f -> %.0f", static_cast<double>(prevState), static_cast<double>(g_state));
            redrawFrames = 2;
            if (prevState == GameState::PAUSED && (g_state == GameState::INVENTORY || g_state == GameState::POKEMON || g_state == GameState::POKEDEX || g_state == GameState::TYPES || g_state == GameState::MAP || g_state == GameState::PLAYER)) g_backState = GameState::PAUSED;
            if (isInGame(prevState) && !isInGame(g_state)) { SessionManager::saveCurrent(); engine.silence(); } // salir al menú guarda la partida y apaga la radio
        } else if (redrawFrames > 0) {
            --redrawFrames;
        }
    }
    if (isInGame(g_state)) SessionManager::saveCurrent(); // cerrar el juego en plena partida también guarda
    cleanup();
}
