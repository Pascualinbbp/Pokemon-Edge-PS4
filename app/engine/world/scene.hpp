#pragma once
#include "../../utils/core/crashScope.hpp"
#include <algorithm>
#include <map>
#include <array>
#include <cmath>
#include <random>
#include <string>
#include <tuple>
#include <vector>
#include <DirectXMath.h>
#include "../core/gameStatus.hpp"
#include "../core/input.hpp"
#include "../physics/physicsWorld.hpp"
#include "../../models/gameData.hpp"
#include "../../utils/core/randomUtil.hpp"
#include "../../utils/core/loggerUtil.hpp"
#include <cstdio>
#include "camera.hpp"
#include "style/styleRegistry.hpp"
#include "entities/companion.hpp"
#include "spawn/chestField.hpp"
#include "rules/captureRules.hpp"
#include "rules/companionRules.hpp"
#include "rules/damageRules.hpp"
#include "rules/deathRules.hpp"
#include "rules/eggRules.hpp"
#include "entities/captureTarget.hpp"
#include "rules/rewardRules.hpp"
#include "rules/shopRules.hpp"
#include "rules/experienceRules.hpp"
#include "rules/ivRules.hpp"
#include "state/playerProgress.hpp"
#include "rules/pokemonRules.hpp"
#include "rules/perchRules.hpp"
#include "rules/baseRules.hpp"
#include "rules/costRules.hpp"
#include "base/homeBase.hpp"
#include "base/buildMode.hpp"
#include "state/researchMachine.hpp"
#include "state/portal.hpp"
#include "state/professor.hpp"
#include "state/starterMachine.hpp"
#include "state/eggIncubator.hpp"
#include "state/legendFight.hpp"
#include "spawn/groundSpawn.hpp"
#include "spawn/groundField.hpp"
#include "dayCycle.hpp"
#include "habitat/habitatMap.hpp"
#include "habitat/weatherSystem.hpp"
#include "spawn/wildSpawn.hpp"
#include "spawn/wildField.hpp"
#include "entities/fruit.hpp"
#include "geometry.hpp"
#include "../audio/radio.hpp"
#include "../audio/sounds.hpp"
#include "footprints.hpp"
#include "state/exploration.hpp"
#include "state/fishing.hpp"
#include "state/inventory.hpp"
#include "entities/player.hpp"
#include "entities/playerAction.hpp"
#include "entities/pokeball.hpp"
#include "state/pokemonStorage.hpp"
#include "state/farmWork.hpp"
#include "state/battle.hpp"
#include "entities/trainer.hpp"
#include <memory>
#include "spawn/resourceSpawn.hpp"
#include "spawn/cropField.hpp"
#include "state/playerHealth.hpp"
#include "spawn/spawnField.hpp"

struct Scene {
    static constexpr float HALF_SIZE = Physics::World::HALF_SIZE;

    // Lanzamiento
    static constexpr float THROW_SPEED = 40.0f;       // m/s: trayectoria tensa (la pokéball cae con la mitad de gravedad)
    static constexpr float THROW_COOLDOWN = 0.45f;    // segundos entre lanzamientos
    static constexpr float MAX_AIM_DISTANCE = 25.0f;  // si el rayo de apuntado no choca con nada, se apunta a esta distancia
    static constexpr float RANGE = 24.0f;             // alcance del jugador: porcentaje visible y fijado de cámara
    static constexpr float LOCK_RELEASE_MARGIN = 3.0f; // el fijado se mantiene un poco más allá del alcance
    static constexpr float LOCK_HIDDEN_GRACE = 0.8f;   // segundos que el fijado aguanta con el pokémon tapado
    static constexpr float CHEST_HEIGHT = 1.2f;        // altura desde la que el jugador ve a los pokémon
    static constexpr float SPAWN_SIDE = 0.35f;        // la pokéball sale por el hombro derecho
    static constexpr float SPAWN_FORWARD = 0.5f;
    static constexpr float SPAWN_HEIGHT = 1.1f;
    static constexpr float THROW_DELAY = 0.18f;       // la bola sale de la mano a mitad de la animación de lanzar
    static constexpr float AIM_STEP = 0.5f;           // paso de la marcha del rayo de apuntado contra el relieve
    static constexpr float TIDE_AMPLITUDE = 0.9f;     // la marea sube y baja esta altura (m) en el mar
    static constexpr float TIDE_PERIOD = 300.0f;      // segundos que dura un ciclo de marea
    static constexpr size_t MAX_BALLS = 12;
    static constexpr float MAX_SUBSTEP = 1.0f / 120.0f; // paso máximo de la física de los proyectiles
    static constexpr float NOTICE_TIME = 2.0f;
    inline static const std::string BOARD_NAME = "Tablón de encargos";
    static constexpr float CONCEAL_RADIUS = 1.6f;      // a esta distancia de un matorral el jugador queda oculto
    static constexpr float PROP_RANGE = 40.0f;         // solo los nodos tan cerca del jugador cuentan como sólidos

    Physics::World world;
    Player player;
    Camera camera;
    WildField wild;           // pokémon salvajes por chunks: solo los cercanos están cargados
    std::vector<Pokeball> balls;
    DayCycle dayCycle;
    HabitatMap habitats;      // zonas de cada hábitat, generadas al empezar la partida
    WeatherSystem weather;    // clima de cada hábitat
    Inventory inventory;
    ChestField chests;        // cofres: aparecen dinámicamente según el hábitat
    std::vector<ResourceNode> nodes; // materiales de recolección, colocados al generar el mundo (al final, los nodos vacíos de las parcelas)
    std::vector<Crops::Plot> plots;  // huecos de trabajo de las estaciones de la base (reserva creada al empezar; los activa su estación)
    Base::HomeBase home;             // nivel de la base y sus estaciones (parcelas, mina...), todo según la base de datos
    bool baseRequested = false;      // el jugador ha usado la estación de la base o una mesa de trabajo: la interfaz abre su pantalla
    int baseFocus = -1;              // -1 = la estación de la base; si no, la mesa de trabajo (índice en home.stations) que se usó
    FarmWork farmWork;               // pokémon que trabajan en la granja
    Exploration exploration;  // lo que el jugador ha explorado (el mapa grande lo muestra)
    Fishing fishing;          // pesca: corcho, picada y pokémon enganchado
    SpawnField<GroundItem> groundItems;
    std::vector<Fruit> fruits; // cocos y plátanos caídos de los árboles (pocos a la vez)
    Footprints footprints;     // huellas en la arena de todo lo que se mueve
    int radioStation = 0;      // emisora sintonizada (0 = radio apagada)
    // Poción que el jugador está usando sobre su acompañante (la dibuja Renderer3D::addPotionFx: en su mano, el spray y el brillo del pokémon).
    struct PotionFx { std::string model; DirectX::XMFLOAT3 tint = { 1.0f, 1.0f, 1.0f }; float time = -1.0f; bool sprayed = false; bool give = false; }; // give: revivir (se lo da al pokémon, sin spray)
    static constexpr float POTION_FX_TIME = 2.2f, POTION_SPRAY_FROM = 0.55f, POTION_SPRAY_TO = 1.75f, POTION_DISTANCE = 1.7f, GIVE_FROM = 0.4f, GIVE_TO = 1.0f;
    PotionFx potionFx;
    bool radioOpen = false;    // rueda de emisoras abierta (con ella la mira queda bloqueada y el ratón elige)
    float radioFade = 0.0f;    // apertura visible de la rueda (0..1)
    float radioCursorX = 0.0f, radioCursorY = 0.0f; // cursor de la rueda, en píxeles respecto al centro
    int radioHover = -1;       // emisora señalada (-1 ninguna, -2 fuera de la rueda)
    PokemonStorage storage;   // equipo (6) y PC
    PlayerProgress progress;  // nivel, experiencia y medallas del jugador
    PlayerHealth health;      // vida del jugador (caídas, ahogamiento)
    ResearchMachine machine;  // máquina de investigación (fija): el PC del inicio
    DirectX::XMFLOAT3 boardPos{ Crops::Farm::X + 4.5f, Physics::World::START_HEIGHT, Crops::Farm::Z + 5.0f }; // tablón de encargos, junto al vendedor de la base
    ResearchMachine baseMachine{ { Crops::Farm::X + Crops::STATION_X, Physics::World::START_HEIGHT, Crops::Farm::Z + Crops::STATION_Z + 3.2f }, 0.0f }; // el PC de dentro de la base, junto a la estación
    Portal gate{ { -6.0f, Physics::World::START_HEIGHT, 3.0f }, 0.6f };                                        // portal del inicio: lleva a la granja
    Portal farmGate{ { Crops::Farm::X, Physics::World::START_HEIGHT, Crops::Farm::Z }, 0.0f };               // portal de la granja: vuelve al inicio
    Professor oak;            // Profesor Oak (fijo junto al inicio)
    std::string playerName = "Entrenador"; // nombre del personaje (se elige al crear la partida)
    bool playerFemale = false;               // chica (true) o chico
    static_assert(StarterMachine::WALK_SPEED == Player::WALK_SPEED, "los entrenadores de iniciales caminan como el jugador");
    StarterMachine starterMachine; // pokéballs de los iniciales y los entrenadores que se las van llevando
    LegendFight legend;            // combate contra un legendario invocado en la estatua del inicio
    bool starterSaveRequested = false; // se acaba de elegir el inicial en la máquina: la interfaz guarda la partida
    bool starterPicking = false;   // la interfaz de Oak se abre para elegir (se usó la máquina tras hablar con él), no para hablar
    bool starterRequested = false; // el jugador ha hablado con Oak sin tener pokémon: la interfaz abre la elección del inicial
    bool seedRequested = false;     // junto a una parcela con varias semillas: la interfaz abre la pantalla de elección
    bool researchRequested = false; // el jugador ha usado la máquina: la interfaz abre su pantalla
    std::vector<Trainer> trainers;  // entrenadores de prueba junto al inicio
    std::shared_ptr<Battle> battle; // combate por turnos en curso (nullptr = ninguno)
    bool battleRequested = false;   // se acaba de empezar un combate por turnos: la interfaz abre su pantalla
    bool shopRequested = false;     // se acaba de hablar con el tendero: la interfaz abre la tienda
    // Animación del combate por turnos: quién ataca (0 jugador, 1 rival), si el golpe llega y el tiempo desde que empezó el mensaje.
    struct BattleFx { int attacker = -1; int target = -1; bool hit = false; float time = 0.0f; };
    BattleFx battleFx;
    Companion companion;      // el líder del equipo, que acompaña al jugador y trabaja recursos
    std::string noticeText;   // segunda línea del aviso: recompensa obtenida, pokémon capturado...

    Notice notice = Notice::NONE;
    float noticeTime = 0.0f;
    float throwCooldown = 0.0f;
    EggIncubator incubator;   // incubadora del inicio: los huevos que hay dentro y su tiempo se guardan con la partida
    bool aimMode = false;     // modo lanzamiento activado con el clic derecho
    CaptureTarget* lockedTarget = nullptr; // objetivo al que está fijada la cámara (nullptr = ninguno)

    // Dos paredes sencillas, más altas que el personaje: bloquean el paso, las pokéballs y la luz.
    explicit Scene(const GameData& gameData = GameData::empty(), unsigned worldSeed = RandomUtil::freshSeed()) : m_data(&gameData) {
        habitats.generate(gameData, worldSeed);
        habitats.applyTo(world);
        LoadProgress::set(0.74f);
        weather.setup(gameData);
        inventory.setData(gameData);
        storage.setData(gameData);
        groundItems.setup(GroundSpawn::COUNT);
        // El punto de partida no tiene paredes: el terreno de salida está despejado.
        world.flat = { true, Crops::Farm::X, Crops::Farm::Z, Crops::Farm::HALF, Physics::World::START_HEIGHT }; // la granja: mundo plano aparte
        nodes = ResourceSpawn::generate(gameData, habitats, worldSeed, world);
        LoadProgress::set(0.90f);
        home.createPool(gameData, nodes, plots);
        storage.setFarmSlots(BaseRules::workers(gameData, home.level));
        starterMachine.setup(gameData);
        incubator.setup(gameData);
        m_legendList.clear();
        for (size_t i = 0; i < gameData.species.size(); ++i) if (gameData.legendary(gameData.species[i])) m_legendList.push_back(static_cast<int>(i));
        trainers.push_back(Trainer("Entrenador Rojo", Trainer::Style::REAL_TIME, -1.0f, 10.0f, { 0.85f, 0.2f, 0.2f }));
        trainers.push_back(Trainer("Entrenador Azul", Trainer::Style::TURN_BASED, -5.0f, 10.0f, { 0.2f, 0.35f, 0.85f }));
        trainers.back().gym = true; // líder: al derrotarlo da su medalla de gimnasio
        trainers.back().badge = 0;
        trainers.push_back(Trainer("Entrenador Verde", Trainer::Style::DOUBLES, 2.0f, 10.0f, { 0.25f, 0.7f, 0.3f }));
        trainers.back().gym = true;
        trainers.back().badge = 1;
        trainers.push_back(Trainer("Tendero", Trainer::Style::SHOP, 5.0f, 10.0f, { 0.2f, 0.62f, 0.38f }));
        trainers.push_back(Trainer("Tienda de la base", Trainer::Style::SEEDS, Crops::Farm::X + 4.5f, Crops::Farm::Z + 2.5f, { 0.55f, 0.42f, 0.18f })); // tienda de la base, junto al portal (por ahora solo vende semillas)
        trainers.push_back(Trainer("Enfermera Joy", Trainer::Style::NURSE, 8.0f, 10.0f, { 0.96f, 0.58f, 0.72f }));
        m_home = player.body.position;
        LoadProgress::set(0.96f);
        for (const Skill& skill : gameData.skills) if (PlayerActions::parse(skill.animation) == PlayerAction::FISH) m_fishSkill = skill.id;
    }

    // Devuelve true si hay que pausar el juego (ESC fuera del modo lanzamiento).
    bool update(float dt, const InputState& rawInput) {
        CRASH_SCOPE();
        const InputState blank;
        InputState warpInput; // al cambiar de mapa no se controla nada, pero el personaje camina un poco hacia delante para que la pantalla cubierta no se sienta parada
        warpInput.moveY = WARP_WALK;
        const InputState& input = m_respawn > 0.0f ? blank : m_warpTo != 0 ? warpInput : rawInput; // mientras carga tras desmayarse no se controla nada
        bool pause = false;
        if (input.escape) {
            if (radioOpen) closeRadio();
            else if (aimMode) aimMode = false;
            else pause = true;
        }
        m_clock += dt;
        world.time = m_clock;
        world.tide = TIDE_AMPLITUDE * std::sin(m_clock * 6.2831853f / TIDE_PERIOD);
        const bool hasBalls = inventory.ownedCount() > 0; // sin pokéballs (de ninguna clase) no hay modo captura; si se agotan, se sale de él
        if (input.aimToggle) {
            aimMode = !aimMode && hasBalls;
            if (!hasBalls && !input.aimHold) showNotice(Notice::INFO, "No tienes Pokéballs.");
        }
        if (!hasBalls) aimMode = false;
        m_aiming = (aimMode || input.aimHold) && hasBalls;
        if (m_aiming != m_wasAiming) {
            if (m_aiming) { if (legend.active && legend.surrendered) inventory.selectItem(LegendFight::HONOR_BALL_ITEM); else inventory.selectFirst(); }
            Logger::logInfo("CAPTURE_MODE", std::string(m_aiming ? "Entra" : "Sale") + " del modo captura | pokéballs con unidades=" + std::to_string(inventory.ownedCount()) + " | elegida=" + (inventory.hasBalls() ? inventory.selectedBall().type.name : std::string("-")));
            m_wasAiming = m_aiming;
        }
        updatePotionFx(dt);
        const bool legendMenu = legend.active && !legend.surrendered; // en el combate contra un legendario, la rueda del ratón (L1/R1) elige el movimiento y el clic (R2) lo lanza; las teclas 1-4 siguen cambiando de pokémon
        const bool wheel = updateRadioWheel(dt, input); // con la rueda abierta la mira y el lanzamiento quedan bloqueados
        if (input.ballSwitch != 0 && !wheel) {
            if (legendMenu) legend.selectedMove = ((legend.selectedMove + input.ballSwitch) % 4 + 4) % 4;
            else if (nearStatue() && !legend.active) legendCycle(input.ballSwitch); // junto a la estatua, las teclas de cambio eligen al legendario
            else if (nearIncubator()) incubator.selected += input.ballSwitch; // junto a la incubadora, eligen el huevo que se mete
            else if (m_aiming) inventory.cycle(input.ballSwitch);
            else storage.cycleActive(input.ballSwitch); // fuera del modo captura cambia el pokémon que acompaña
        }
        if (legendMenu && input.throwBall && !wheel) legendMove(legend.selectedMove); // clic / R2: usa el movimiento elegido
        if (input.modeSwitch && legendMenu) legendMove(legend.selectedMove);
        else if (input.modeSwitch) {
            storage.cycleMode();
            showNotice(Notice::INFO, std::string("Modo: ") + CompanionRules::label(storage.mode));
        }
        if (input.teamSelect > 0) storage.setActive(input.teamSelect - 1); // la misma tecla que el que ya está fuera no cambia nada

        const bool farm = inFarm(); // en la granja no sale nada: ni pokémon, ni cofres, ni flores, ni objetos
        updateWarp(dt);
        if (!farm) wild.update(dt, player.body.position.x, player.body.position.z, camera.yaw(), player.body.underground, *m_data, habitats, [this](CaptureTarget& target) { return assignSpecies(target); },
                    [this](float x, float y, float z) { return canSee(x, y, z); });

        for (const CaptureTarget* target : wild.loaded()) { // lo que se ve de cerca queda registrado en la Pokédex
            if (target->hittable() && target->speciesIndex() >= 0 && nearPlayer(target->body.position, SEEN_RANGE) && visible(*target)) storage.markSeen(target->shownId());
        }

        if (input.lockCancel) lockedTarget = nullptr;
        else if (input.lockTap) cycleLock();
        validateLock(dt);

        m_swimLatch = (player.swimming() || player.diving()) ? 1.5f : (std::max)(0.0f, m_swimLatch - dt); // sigue unos instantes tras salir del agua (la orilla alterna)
        camera.setSwimming(m_swimLatch > 0.0f);
        camera.update(dt, m_aiming);
        if (lockedTarget) camera.trackToward(player.body.position, lockedTarget->center(), dt);
        else if (!wheel) camera.rotate(input.lookX, input.lookY);
        logSwimCamera(dt, input);

        // Los pokémon son sólidos para quien los pisa: el jugador los rodea igual que a las paredes.
        world.creatures.clear();
        for (const CaptureTarget* target : wild.loaded()) {
            if (target->hittable()) world.creatures.push_back(target->solid());
            else if (const CaptureSequence* seq = target->sequence()) { // la pokéball que captura también es sólida
                const CaptureSequence::BallPose pose = seq->ballPose();
                if (pose.scale > 0.2f) world.creatures.push_back({ pose.position, { BALL_SOLID, BALL_SOLID, BALL_SOLID }, false });
            }
        }
        world.props.clear();
        for (const Chest& chest : chests.entities) if (chest.closed()) world.props.push_back(chest.solid());
        for (const ResourceNode& node : nodes) if (!node.gone() && !node.vein() && !node.decor() && nearPlayer(node.body.position, PROP_RANGE)) world.props.push_back(node.solid());
        world.props.push_back(machine.solid());
        world.props.push_back(baseMachine.solid());
        world.props.push_back({ { boardPos.x, boardPos.y + 1.0f, boardPos.z }, { 0.9f, 1.0f, 0.2f } });
        world.props.push_back(gate.solid());
        world.props.push_back(farmGate.solid());
        world.props.push_back(oak.solid());
        if (incubator.built) world.props.push_back(incubator.solid()); // incubadora de huevos (si se ha construido)
        world.props.push_back({ { LegendFight::STATUE.x, LegendFight::STATUE.y + LegendFight::STATUE_HALF, LegendFight::STATUE.z }, { LegendFight::STATUE_HALF, LegendFight::STATUE_HALF, LegendFight::STATUE_HALF } }); // estatua de los legendarios
        for (const Physics::World::Box& box : starterMachine.solids()) world.props.push_back(box); // máquina de iniciales (redonda) y el entrenador que pasa
        for (const Trainer& trainer : trainers) world.props.push_back(trainer.solid());
        for (const Physics::World::Box& box : starterMachine.creatureBoxes()) world.creatures.push_back(box); // los entrenadores de iniciales son sólidos como cualquier pokémon

        player.aiming = m_aiming || camera.aimBlend() > 0.05f; // el personaje deja de apuntar cuando la cámara ya casi ha vuelto
        InputState moveInput = input;
        if (fishing.hooked()) moveInput.crouch = moveInput.crouchHeld = false; // los botones de decidir (Liberar) no agachan
        {   // reglas del motor por pokémon (columnas de la tabla pokemon): breathes_water da aire bajo el agua con él en el equipo; glows da luz con él fuera
            bool gills = false;
            for (const OwnedPokemon& member : storage.team()) {
                const PokemonSpecies* species = m_data->speciesById(member.speciesId);
                if (!species) continue;
                gills = gills || species->breathesWater;
            }
            player.breathesUnderwater = gills;
            const OwnedPokemon* out = storage.active();
            const PokemonSpecies* outSpecies = out ? m_data->speciesById(out->speciesId) : nullptr;
            m_glows = out && outSpecies && companion.active() && !companion.changing() && !storage.fainted(*out) && outSpecies->glows;
        }
        player.onCloud = habitats.cloudFloor(player.body.position.x, player.body.position.z, player.body.feet(), true);
        player.update(dt, moveInput, camera.yaw(), camera.lookAngle(), world);
        updateHealth(dt);

        weather.update(dt);
        throwCooldown = (std::max)(0.0f, throwCooldown - dt);
        noticeTime = (std::max)(0.0f, noticeTime - dt);
        updateFarmWork(dt);
        starterMachine.walkable = [this](float x, float z) { return habitats.playable(x, z); }; // (la escena puede moverse de sitio: no se guarda su dirección)
        starterMachine.observe(world, player.body.position.x, player.body.position.z);
        if (!needsStarter()) starterMachine.close(); else starterMachine.update(dt);
        if (m_aiming && input.throwBall && !wheel && !legendMenu && !aimingAtTrainerPokemon() && !aimingAtUnbeatenLegend()) m_throwQueued = THROW_BUFFER; // el clic se recuerda unos instantes: lanzar no depende de si caminamos, corremos o nadamos
        m_throwQueued = (std::max)(0.0f, m_throwQueued - dt);
        if (!m_aiming) m_throwQueued = 0.0f;
        if (m_throwQueued > 0.0f && throwCooldown <= 0.0f && m_throwDelay < 0.0f) { m_throwQueued = 0.0f; startThrow(); }
        if (m_throwDelay >= 0.0f && (m_throwDelay -= dt) < 0.0f) throwBall();

        for (CaptureTarget* target : wild.loaded()) {
            target->watch(camera.yaw());
            const CaptureTarget::Event event = target->update(dt, world);
            if (event == CaptureTarget::Event::ESCAPED && wild.isHooked(target)) fishing.renewHook(); // sigue enganchado
            handleCaptureEvent(*target, event);
        }
        updateBalls(dt);
        if (!farm) chests.update(dt, dayCycle.day(), player.body.position.x, player.body.position.z, *m_data, habitats, world);
        m_concealed = false;
        m_flowerTimer += dt;
        if (m_flowerTimer >= FLOWER_CHECK_SECONDS) {
            m_flowerTimer = 0.0f;
            // las flores son decorado: ya no brotan otras al recogerlas (no se recogen)
        }
        const bool atHome = inFarm();
        for (ResourceNode& node : nodes) {
            if ((node.plot() || node.reserved()) && !atHome) continue; // las parcelas del hogar no avanzan mientras estás fuera: al volver se simula el tiempo (ver updateFarmWork)
            node.update(dt);
            if (!m_concealed && concealsPlayer(node)) m_concealed = true;
        }
        exploration.reveal(player.body.position.x, player.body.position.z);
        groundItems.update(dt, GroundSpawn::DELAY,
            [&](GroundItem& item) { world.step(item.body, dt); item.update(dt); },
            [&](int spot) { return GroundSpawn::make(*m_data, spot); });
        if (!farm) GroundField::update(dt, m_groundTimer, player.body.position.x, player.body.position.z, player.body.underground, *m_data, habitats, world, groundItems.entities);
        updateFruits(dt);
        updateCompanion(dt);
        updateTrainerDuel(dt);
        updatePacks(dt);
        updateLegend(dt);
        updateLearning();
        updateHeldItems(dt);
        updateForage(dt);
        updateFootprints(dt);
        updateStrikes(dt);
        updateWeakTimer(dt);
        updateEggs(dt);
        updateInteraction();
        m_holdClock = (std::max)(0.0f, m_holdClock - dt);
        const bool hold = input.interactHeld && m_interaction.kind == Interaction::NODE && m_holdClock <= 0.0f; // mantener sigue trabajando el recurso
        const bool fished = updateFishing(dt, input);
        if (!fished && (input.interact || hold)) {
            interact();
            m_holdClock = HOLD_REPEAT;
        }
        updateAimInfo();
        return pause;
    }

    const GameData& data() const { return *m_data; }

    // Golpe reciente del acompañante (para dibujar el rayo de los ataques a distancia y el impacto, con el color de su tipo).
    struct Strike {
        DirectX::XMFLOAT3 from;
        DirectX::XMFLOAT3 to;
        int typeId = -1;
        bool ranged = false;
        float age = 0.0f;
    };
    static constexpr float STRIKE_TIME = 0.3f;
    std::vector<Strike> strikes;

    // Al empezar una partida nueva el jugador elige su pokémon inicial: aún no tiene ninguno.
    // El inicial se elige una sola vez, aunque antes se capture algún pokémon salvaje: la máquina sigue ahí hasta que se elige.
    bool starterChosen = false;
    bool needsStarter() const { return !starterChosen; }

    // Crea el pokémon inicial: nivel inicial, analizado, con su pokéball exclusiva y sus 3 mejores estadísticas (las suyas, no
    // las de su evolución) con el EV máximo al máximo; al evolucionar el S+ se adapta a la nueva forma.
    void chooseStarter(int speciesId) {
        const PokemonSpecies* species = m_data->speciesById(speciesId);
        const PokeballType* ball = m_data->starterBall();
        if (!species || !needsStarter()) return;
        if (starterMachine.open && !starterMachine.offers(speciesId)) return; // solo se elige entre las pokéballs que quedan en la máquina (y tras hablar con Oak)

        OwnedPokemon owned;
        owned.speciesId = species->id;
        owned.level = PokemonRules::STARTER_LEVEL;
        owned.ballId = ball ? ball->id : -1;
        owned.analyzed = true;
        owned.shiny = RandomUtil::roll(PokemonRules::STARTER_SHINY_CHANCE);
        owned.ivCaps = IvRules::starterCaps();
        owned.nature = m_data->randomNatureId();
        bool sentToPc = false;
        storage.add(owned, sentToPc);
        starterChosen = true;
        starterMachine.choose(speciesId);
        showNotice(Notice::INFO, "Tu pokémon inicial es " + species->name + ".");
    }

    // Lo que ofrece Oak al jugador: las pokéballs que quedan en la máquina. 'late': al hablar con él ya no quedaba ninguna.
    struct StarterOffer { std::vector<const PokemonSpecies*> species; bool late = false; bool refilled = false; bool picking = false; int taken = 0; };
    StarterOffer starterOffer() const {
        StarterOffer offer;
        for (const int id : starterMachine.balls) if (const PokemonSpecies* species = m_data->speciesById(id)) offer.species.push_back(species);
        offer.late = starterMachine.late;
        offer.refilled = starterMachine.refilled;
        offer.picking = starterPicking;
        offer.taken = static_cast<int>(starterMachine.taken.size());
        return offer;
    }
    void starterChoose(int speciesId) { if (!starterMachine.offers(speciesId)) return; chooseStarter(speciesId); starterSaveRequested = true; starterPicking = false; }
    void starterContinue() { starterMachine.refill(); } // Oak ya explicó que llega tarde: salen las de reserva
    void starterTick(float dt) { starterMachine.update(dt); } // la máquina sigue animándose mientras Oak habla

    DirectX::XMMATRIX getViewMatrix() const {
        if (battle) return battleView();
        if (camera.free()) return camera.freeMatrix();
        const DirectX::XMFLOAT3 at = camera.focus(player.body.position), full = camera.eye(player.body.position);
        const float feet = player.body.feet();
        const bool inWater = m_swimLatch > 0.0f;
        float pull = (std::max)(world.clearFraction(at, full, 0.5f), Camera::MIN_PULL); // una pared (galerías) acerca la cámara
        if (inWater) pull = (std::min)(pull, swimPull(at, full, feet)); // en el agua el fondo acerca la cámara, nunca la obliga a mirar en otra dirección
        const DirectX::XMFLOAT3 eye = { at.x + (full.x - at.x) * pull, at.y + (full.y - at.y) * pull, at.z + (full.z - at.z) * pull };
        const float ceiling = world.under(eye.x, eye.z, feet) ? world.ceiling(eye.x, eye.z) - 0.3f : Physics::World::ABOVE;
        const float minEye = inWater ? -1.0e9f : world.surfaceHeight(eye.x, eye.z, feet) + 0.35f;
        m_viewPull = pull;
        m_viewEyeY = eye.y;
        m_viewEye = { eye.x, (std::min)((std::max)(eye.y, minEye), ceiling), eye.z }; // dónde está de verdad la cámara (tras el acercamiento y sin hundirse en el suelo)
        m_viewEyeValid = true;
        return camera.viewMatrix(player.body.position, minEye, ceiling, pull); // la cámara no se hunde en el terreno (bajo el agua sí se sumerge)
    }

    // Fracción (0..1) del trayecto del punto de mira a la cámara que queda libre de fondo marino.
    float swimPull(const DirectX::XMFLOAT3& at, const DirectX::XMFLOAT3& full, float feet) const {
        constexpr int STEPS = 24;
        float last = 1.0f;
        for (int i = 1; i <= STEPS; ++i) {
            const float t = static_cast<float>(i) / STEPS;
            const float x = at.x + (full.x - at.x) * t, y = at.y + (full.y - at.y) * t, z = at.z + (full.z - at.z) * t;
            if (y < world.groundHeight(x, z, feet) + 0.25f) { last = static_cast<float>(i - 1) / STEPS; break; }
        }
        return (std::max)(last, Camera::MIN_PULL);
    }

    // Traza de la cámara en el agua: una línea cada medio segundo (y siempre que se mueva el ratón) en el log.
    void logSwimCamera(float dt, const InputState& input) {
        if (m_swimLatch <= 0.0f) { m_swimLogTime = 0.0f; return; }
        m_swimLogTime += dt;
        const bool looking = std::fabs(input.lookX) + std::fabs(input.lookY) > 0.0f;
        if (m_swimLogTime < 0.5f && !(looking && m_swimLogTime > 0.1f)) return;
        m_swimLogTime = 0.0f;
        char text[512];
        std::snprintf(text, sizeof(text),
            "swim=%d dive=%d latch=%.2f lock=%d aim=%d look=(%.1f,%.1f) yaw=%.3f pitch=%.3f minPitch=%.3f pull=%.2f eyeY=%.2f feetY=%.2f move=(%.1f,%.1f) vy=%.2f",
            player.swimming(), player.diving(), m_swimLatch, lockedTarget != nullptr, m_aiming, input.lookX, input.lookY,
            camera.yaw(), camera.pitch(), camera.lowestPitch(), m_viewPull, m_viewEyeY, player.body.feet(), input.moveX, input.moveY, player.body.velocity.y);
        Logger::logInfo("CAMERA_WATER", text);
    }

    void fillEggHud(GameStatus& s) const {
        s.eggs.inReach = nearIncubator();
        if (!s.eggs.inReach) return;
        const std::vector<const Item*> owned = EggRules::owned(*m_data, inventory);
        if (!owned.empty()) {
            const int n = static_cast<int>(owned.size());
            const Item* egg = owned[static_cast<size_t>(((incubator.selected % n) + n) % n)];
            s.eggs.choice = egg->name + " (x" + std::to_string(inventory.count(egg->id)) + ")";
            s.eggs.choices = n;
        }
        for (const EggIncubator::Slot& slot : incubator.slots) s.eggs.slots.push_back({ slot.busy(), slot.rarity, slot.progress(), slot.total * (1.0f - slot.progress()) });
    }

    void fillLegendHud(GameStatus& s) const {
        s.legend.picking = !legend.active && nearStatue() && !m_legendList.empty();
        if (const PokemonSpecies* choice = legendChoice(); choice && s.legend.picking) s.legend.choice = choice->name;
        if (!legend.active) return;
        const CaptureTarget* boss = wild.foe();
        const PokemonSpecies* species = boss ? m_data->speciesById(boss->speciesId()) : nullptr;
        s.legend.active = true;
        s.legend.surrendered = legend.surrendered;
        s.legend.bossName = species ? species->name : std::string();
        s.legend.bossLevel = boss ? boss->level() : 0;
        s.legend.bossHp = boss ? boss->hpFraction() : 0.0f;
        s.legend.shield = legend.shield;
        s.legend.attempts = legend.attempts;
        s.legend.selected = legend.selectedMove;
        if (const OwnedPokemon* lead = storage.active()) {
            for (size_t i = 0; i < lead->moves.size() && i < 4; ++i) {
                GameStatus::LegendHud::Move move;
                if (const Move* m = m_data->move(lead->moves[i])) {
                    move.name = m->name;
                    move.typeId = m->typeId;
                    move.damaging = m->damaging();
                    move.total = move.damaging ? (std::min)(4.5f, 1.2f + static_cast<float>(m->power) / 70.0f) : 7.0f;
                }
                move.cooldown = legend.cooldown[i];
                s.legend.moves.push_back(std::move(move));
            }
        }
    }

    GameStatus status() const {
        const Interaction ia = validInteraction();
        GameStatus s;
        fillLegendHud(s);
        fillEggHud(s);
        s.aimBlend = camera.aimBlend();
        s.loading = loadingFade();
        s.warp = warpCover();
        s.deathTitle = &m_deathTitle;
        s.deathDetail = &m_deathDetail;
        s.playerLevel = progress.level();
        s.playerXp = progress.xpFraction();
        s.levelCap = progress.levelCap();
        s.notice = noticeTime > 0.0f ? notice : Notice::NONE;
        s.locked = lockedTarget != nullptr;
        s.inventory = &inventory;
        s.data = m_data;
        s.aiming = m_aiming;
        s.canLock = anyLockable();
        if (m_missingSkill >= 0) if (const Skill* skill = m_data->skill(m_missingSkill)) {
            s.missingSkill = &skill->name;
            s.missingLevel = m_missingLevel;
            s.missingPos = m_missingPos;
        }
        s.interactPos = interactionAnchor();
        s.interactTime = ia.kind == Interaction::WEAKENED && !(m_weak && m_weak->boss) ? (std::max)(1.0f - m_weakAge / CompanionRules::WEAK_PROMPT_TIME, 0.0f) : -1.0f;
        s.interactOnScreen = ia.kind == Interaction::WEAKENED; // el aviso de capturar al debilitado va fijo en la pantalla del jugador
        fillLocation(s);
        fillWorldState(s);
        s.habitatMap = &habitats;
        s.exploration = &exploration;
        if (inFarm()) {
            s.farm = true;
            s.farmX = world.flat.x; s.farmZ = world.flat.z; s.farmHalf = world.flat.half;
            for (const Crops::Plot& plot : plots) if (plot.built) s.farmMarks.push_back({ plot.position.x, plot.position.z, 0.0f });
            s.farmMarks.push_back({ farmGate.body.position.x, farmGate.body.position.z, 1.0f });
        }
        for (const Physics::World::Box& wall : world.obstacles) s.mapBlocks.push_back({ wall.center.x, wall.center.z, wall.half.x, wall.half.z });
        s.mapBlocks.push_back({ ResearchMachine::POSITION.x, ResearchMachine::POSITION.z, ResearchMachine::WIDTH * 0.5f, ResearchMachine::DEPTH * 0.5f });
        s.mapBlocks.push_back({ baseMachine.position.x, baseMachine.position.z, ResearchMachine::WIDTH * 0.5f, ResearchMachine::DEPTH * 0.5f });
        s.playerX = player.body.position.x;
        s.playerZ = player.body.position.z;
        s.playerYaw = camera.yaw();
        s.dayAngle = dayCycle.sunAngle();
        if (storage.active()) s.companionMode = CompanionRules::label(storage.mode);
        addNameTags(s);
        for (size_t i = 0; i < storage.team().size(); ++i) {
            const OwnedPokemon& owned = storage.team()[i];
            if (const PokemonSpecies* species = m_data->speciesById(owned.speciesId)) {
                s.team.push_back({ species, owned.level, owned.shiny, owned.ballId, static_cast<int>(i) == storage.activeIndex(), storage.fainted(owned) });
            }
        }
        if (!noticeText.empty()) s.noticeText = &noticeText;
        if (ia.kind == Interaction::WEAKENED && m_weak) {
            const PokemonSpecies* species = m_data->speciesById(m_weak->shownId());
            s.interactVerb = CAPTURE_VERB;
            s.interactTarget = species ? &species->name : &GROUND_NAME;
        } else if (ia.kind == Interaction::CHEST) {
            s.interactVerb = CHEST_VERB;
            s.interactTarget = &m_data->chests[chests.entities[ia.index].typeIndex()].name;
        } else if (ia.kind == Interaction::PLOT) {
            s.interactVerb = PLANT_VERB;
            const std::vector<int> seedCrops = availableSeeds(plots[ia.index].type, plotLevel(plots[ia.index]));
            const Material* seeds = seedCrops.size() == 1 ? seedMaterial(seedCrops.front()) : nullptr;
            s.interactTarget = seeds ? &seeds->name : &PLOT_NAME;
        } else if (ia.kind == Interaction::NODE) {
            const ResourceNode& node = nodes[ia.index];
            const ResourceNodeType& type = m_data->nodes[node.typeIndex()];
            const Skill* skill = usesSkill(node) ? m_data->skill(skillFor(node, type)) : nullptr;
            s.interactVerb = skill ? skill->name.c_str() : type.action.c_str();
            s.interactTarget = &type.name;
            const Material* material = m_data->material(type.materialId);
            if (!skill && material && type.action == PICK_VERB) s.interactTarget = &material->name; // "Recoger Baya"; los árboles siguen en "Talar Roble"
            if (node.fruitTree() && !node.growing()) { s.interactVerb = PICK_VERB; s.interactTarget = &treeFruitName(node.typeId()); } // frutal crecido: "Recoger Coco"
        } else if (ia.kind == Interaction::GROUND) {
            s.interactVerb = PICK_VERB;
            s.interactTarget = &GROUND_NAME;
            const GroundItem& item = groundItems.entities[ia.index];
            if (item.reward() >= 0) {
                if (const Item* found = m_data->rewardItem(m_data->rewards[item.reward()])) s.interactTarget = &m_data->itemName(*found);
            }
        } else if (ia.kind == Interaction::FRUIT) {
            s.interactVerb = PICK_VERB;
            s.interactTarget = &fruitName(fruits[ia.index]);
        } else if (ia.kind == Interaction::PROFESSOR) {
            s.interactVerb = TALK_VERB;
            s.interactTarget = &PROFESSOR_NAME;
        } else if (ia.kind == Interaction::TRAINER) {
            const Trainer::Style kind = trainers[ia.index].style;
            s.interactVerb = kind == Trainer::Style::SHOP || kind == Trainer::Style::SEEDS ? SHOP_VERB : kind == Trainer::Style::NURSE ? NURSE_VERB : FIGHT_VERB;
            s.interactTarget = &trainers[ia.index].name;
        } else if (ia.kind == Interaction::STARTER) {
            s.interactVerb = starterMachine.talked ? USE_VERB : EXAMINE_VERB;
            s.interactTarget = &STARTER_MACHINE_NAME;
        } else if (ia.kind == Interaction::STATUE) {
            s.interactVerb = legend.active ? EXAMINE_VERB : INVOKE_VERB;
            s.interactTarget = &LEGEND_STATUE_NAME;
        } else if (ia.kind == Interaction::EGGS) {
            s.interactVerb = INSERT_VERB;
            s.interactTarget = &INCUBATOR_NAME;
        } else if (ia.kind == Interaction::MACHINE) {
            s.interactVerb = USE_VERB;
            s.interactTarget = &MACHINE_NAME;
        } else if (ia.kind == Interaction::BOARD) {
            s.interactVerb = EXAMINE_VERB;
            s.interactTarget = &BOARD_NAME;
        } else if (ia.kind == Interaction::STATION) {
            s.interactVerb = USE_VERB;
            s.interactTarget = &STATION_NAME;
        } else if (ia.kind == Interaction::WORKTABLE) {
            s.interactVerb = USE_VERB;
            const StationType* type = ia.index >= 0 && ia.index < static_cast<int>(home.stations.size()) ? m_data->station(home.stations[static_cast<size_t>(ia.index)].typeId) : nullptr;
            s.interactTarget = type ? &type->name : &STATION_NAME;
        } else if (ia.kind == Interaction::PORTAL) {
            s.interactVerb = USE_VERB;
            s.interactTarget = inFarm() ? &PORTAL_HOME_NAME : &PORTAL_FARM_NAME;
        }
        s.radioStation = radioStation;
        s.radioFade = radioFade;
        s.radioCursorX = radioCursorX; s.radioCursorY = radioCursorY;
        s.radioHover = radioHover;
        if (m_aimTarget) {
            const CaptureTarget& t = *m_aimTarget;
            s.hasAimTarget = true;
            s.aimOwned = aimingAtTrainerPokemon();
            s.behind = isBehind(t);
            s.hidden = m_concealed;
            s.eating = t.eating();
            s.chancePercent = static_cast<int>(std::lround(chancePercent(t, inventory.captureMultiplier(t.shiny()))));
        }
        return s;
    }

    private:
    // "Pradera · Arcoíris": hábitat que más pesa donde está el jugador y el clima más fuerte.
    void fillLocation(GameStatus& s) const {
        const WildSpawn::Context context = spawnContext(player.body.position.x, player.body.position.z, 0, player.body.underground);
        if (context.habitats.empty()) return;
        const int habitat = static_cast<int>(std::max_element(context.habitats.begin(), context.habitats.end()) - context.habitats.begin());
        const Weather* current = context.weather.empty() ? nullptr : m_data->weather(context.weather.front().weatherId);
        s.habitatName = &m_data->habitats[habitat].name;
        s.weatherName = current ? &current->name : nullptr;
        s.weatherId = current ? current->id : 1;
        m_data->worldWeatherId = s.weatherId;
    }

    // Temperatura, altura, aire, región y ayudas inferiores.
    void fillWorldState(GameStatus& s) const {
        const DirectX::XMFLOAT3& p = player.body.position;
        const HabitatMap::Region* region = habitats.regionAt(p.x, p.z);
        s.temperature = temperatureAt(p.x, p.z);
        s.burning = health.burning();
        s.spring = m_pool < 0 ? 0 : m_poolTime < HealthRules::SPRING_SAFE_TIME ? 1 : 2;
        s.springLeft = (std::max)(0.0f, HealthRules::SPRING_SAFE_TIME - m_poolTime);
        s.altitude = (std::max)(0.0f, p.y);
        s.health = health.fraction();
        s.hurt = health.hurtFlash();
        s.heal = health.healFlash();
        s.oxygen = player.oxygen();
        s.exhausted = player.exhausted();
        s.showOxygen = player.diving() || player.exhausted() || !player.oxygenFull();
        const DirectX::XMFLOAT3 eye = camera.eye(p);
        s.underwater = player.diving() && eye.y < world.waterLevel(eye.x, eye.z, player.body.feet());
        s.darkness = habitats.darkness(p.x, p.z, player.body.feet());
        s.layer = static_cast<int>(habitats.layerAt(p.x, p.z, player.body.feet()));
        s.climbing = player.climbing();
        s.swimming = player.swimming();
        s.diving = player.diving();
        if (player.body.underground) {
            if (const Underground::System* system = habitats.systemAt(p.x, p.z)) s.regionName = &m_data->habitats[system->habitat].name;
        } else if (region) {
            s.regionName = &m_data->habitats[region->habitat].name;
        }
        s.fishing = fishing.active();
        s.bobber = fishing.bobber();
        s.biteAlert = fishing.phase() == Fishing::Phase::BITING ? 1.0f - fishing.biteProgress() : 0.0f;
        fillPrompts(s);
    }

    // °C donde está el jugador: las regiones tienen su clima; en tierra baja con la altura (menos en zonas volcánicas) y cada hábitat suma el
    // suyo (la lava, las aguas termales y los volcanes calientan; el hielo enfría).
    float temperatureAt(float x, float z) const {
        const bool deep = player.body.underground;
        float base;
        if (deep) {
            const Underground::System* system = habitats.systemAt(x, z);
            base = system && system->kind == Underground::Kind::MINE ? MINE_TEMPERATURE : CAVE_TEMPERATURE;
        } else if (const HabitatMap::Region* region = habitats.regionAt(x, z)) {
            switch (region->kind) {
                default: return SKY_TEMPERATURE;
            }
        } else {
            base = 0.0f;
        }
        const float altitude = (std::max)(world.groundHeight(x, z), 0.0f);
        std::vector<float> weights;
        habitats.weights(x, z, weights, deep);
        float sum = 0.0f, temperature = 0.0f;
        for (size_t h = 0; h < weights.size() && h < m_data->habitats.size(); ++h) {
            const Habitat& habitat = m_data->habitats[h];
            const float local = deep ? base : HabitatMap::temperature(altitude, habitat.altitudeCooling);
            temperature += weights[h] * (local + habitat.warmth);
            sum += weights[h];
        }
        temperature = sum > 0.0f ? temperature / sum : (deep ? base : HabitatMap::temperature(altitude));
        if (!deep) {
            temperature += HealthRules::LAVA_HEAT * world.lavaHeat(x, z);
            if (world.springAt(x, z, player.body.feet()) >= 0) temperature += HealthRules::SPRING_HEAT;
        }
        return (std::max)(temperature, HealthRules::MIN_TEMPERATURE);
    }

    // Ayudas inferiores: la pesca (lanzar, recoger, Capturar / Liberar) y el buceo.
    void fillPrompts(GameStatus& s) const {
        using Phase = Fishing::Phase;
        const auto add = [&](PromptAction action, std::string text, bool enabled = true) { s.prompts.push_back({ action, std::move(text), enabled }); };
        switch (fishing.phase()) {
            case Phase::CASTING:
            case Phase::WAITING: add(PromptAction::INTERACT, "Recoger la caña"); break;
            case Phase::BITING:  add(PromptAction::INTERACT, "¡Pica! Recoger"); break;
            case Phase::HOOKED:
                if (hookReady()) {
                    add(PromptAction::INTERACT, inventory.basicIndex() >= 0 ? "Capturar con " + inventory.ball(inventory.basicIndex()).type.name : "Capturar (sin pokéballs)", inventory.basicIndex() >= 0);
                    add(PromptAction::RELEASE, "Liberar");
                }
                break;
            default:
                if (m_castHint) add(PromptAction::INTERACT, "Pescar");
                break;
        }
    }

    // Nombre y nivel sobre cada pokémon visible (los salvajes y el acompañante).
    void addNameTags(GameStatus& s) const {
        constexpr float TAG_RANGE = 30.0f;
        constexpr float TAG_LIFT = 0.35f;
        const auto add = [&](int speciesId, int level, bool shiny, const DirectX::XMFLOAT3& head, float hp = 1.0f) {
            const PokemonSpecies* species = m_data->speciesById(speciesId);
            if (species && Geometry::within(head, player.body.position, TAG_RANGE)) {
                s.nameTags.push_back({ { head.x, head.y + TAG_LIFT, head.z }, (shiny ? "* " : "") + species->name + "  Nv. " + std::to_string(level) +
                    (hp < 1.0f ? "  PS " + std::to_string(static_cast<int>(std::ceil(hp * 100.0f))) + "%" : std::string()), shiny });
            }
        };
        for (const CaptureTarget* target : wild.loaded()) {
            if (target->hittable()) add(target->shownId(), target->level(), target->shiny(), { target->body.position.x, target->body.position.y + CaptureTarget::SIZE, target->body.position.z }, target->hpFraction());
        }
        if (companion.active() && !companion.changing() && storage.active()) {
            const OwnedPokemon& lead = *storage.active();
            add(companion.speciesId(), lead.level, companion.shiny(), { companion.body.position.x, companion.body.position.y + Companion::SIZE, companion.body.position.z }, companionHpFraction());
        }
    }

    bool nearPlayer(const DirectX::XMFLOAT3& at, float range) const {
        return Geometry::within(at, player.body.position, range);
    }

    // Punto del mundo sobre lo que se interactúa, donde se dibuja la ayuda de cómo hacerlo.
    DirectX::XMFLOAT3 interactionAnchor() const {
        const Interaction ia = validInteraction();
        const auto above = [](const Physics::Body& body, float height) { return DirectX::XMFLOAT3{ body.position.x, body.position.y + height, body.position.z }; };
        switch (ia.kind) {
            case Interaction::CHEST:   return above(chests.entities[ia.index].body, Chest::HEIGHT + 0.5f);
            case Interaction::NODE:    return nodeAnchor(nodes[ia.index]);
            case Interaction::PLOT:    return { plots[ia.index].position.x, plots[ia.index].position.y + 0.9f, plots[ia.index].position.z };
            case Interaction::GROUND:  return above(groundItems.entities[ia.index].body, 0.9f);
            case Interaction::FRUIT:   return above(fruits[ia.index].body, 0.7f);
            case Interaction::MACHINE: return above(ia.index == 1 ? baseMachine.body : machine.body, ResearchMachine::HEIGHT + 0.5f);
            case Interaction::STARTER: {
                if (ia.index >= 0) { DirectX::XMFLOAT3 at = starterMachine.ballPosition(ia.index); at.y += 0.5f; return at; }
                return { StarterMachine::POSITION.x, StarterMachine::POSITION.y + StarterMachine::DECK_HEIGHT + 1.4f, StarterMachine::POSITION.z };
            }
            case Interaction::STATUE:  return { LegendFight::STATUE.x, LegendFight::STATUE.y + 4.4f, LegendFight::STATUE.z };
            case Interaction::BOARD:   return { boardPos.x, boardPos.y + 2.6f, boardPos.z };
            case Interaction::EGGS:    return { incubator.position.x, incubator.position.y + EggIncubator::HEIGHT + 1.2f, incubator.position.z };
            case Interaction::PORTAL:  return above(inFarm() ? farmGate.body : gate.body, Portal::HEIGHT + 0.5f);
            case Interaction::STATION: return { stationPos().x, stationPos().y + 1.9f, stationPos().z };
            case Interaction::WORKTABLE: { const Base::Station& st = home.stations[static_cast<size_t>(ia.index)]; return { st.position.x, st.position.y + 1.2f, st.position.z }; }
            case Interaction::PROFESSOR: return above(oak.body, Professor::HEIGHT + 0.5f);
            case Interaction::TRAINER: return above(trainers[ia.index].body, Trainer::HEIGHT + 0.5f);
            case Interaction::WEAKENED: return m_weak ? DirectX::XMFLOAT3{ m_weak->body.position.x, m_weak->body.position.y + CaptureTarget::SIZE + 0.9f, m_weak->body.position.z } : DirectX::XMFLOAT3{};
            default:                   return {};
        }
    }

    static DirectX::XMFLOAT3 nodeAnchor(const ResourceNode& node) {
        const float height = (std::min)(ResourceStyle::look(node.typeId()).height, 1.6f) + 0.5f; // los árboles altos: a mano del jugador
        return { node.body.position.x, node.body.position.y + height, node.body.position.z };
    }

    // --- Porcentaje de captura ---
    // ¿Oculta este nodo al jugador? Solo los matorrales y la hierba alta (forma BUSH) y (con o sin frutos).
    // Daño por caída (física: la altura equivalente a la velocidad de impacto) y por ahogarse; si la vida llega a 0 vuelve al inicio.
    void updateHealth(float dt) {
        health.update(dt);
        const float impact = player.takeImpact();
        const DirectX::XMFLOAT3& at = player.body.position;
        const bool cloud = habitats.cloudFloor(at.x, at.z, player.body.feet()), bounce = habitats.cloudFloor(at.x, at.z, player.body.feet(), true); // rebota solo en el suelo de nube; en toda la isla no hay daño
        if (bounce && impact >= HealthRules::CLOUD_BOUNCE_MIN) player.body.velocity.y = impact * HealthRules::CLOUD_BOUNCE; // la nube rebota según lo alto que se cayó y cada rebote es menor
        if (!cloud) health.hurt(HealthRules::fallDamage(impact), DeathRules::Cause::FALL); // el suelo de nube no hace daño
        if (player.drowning()) health.hurt(HealthRules::DROWN_PER_SECOND * dt, DeathRules::Cause::DROWN);
        updateBurn(dt);
        updateSpring(dt);
        if (m_respawn <= 0.0f && (health.dead() || storage.teamWiped())) { // desmayado: pantalla de carga y, ya a oscuras, vuelta al inicio
            m_respawn = RESPAWN_TIME;
            m_respawnMoved = false;
            m_deathTitle = DeathRules::title(health.dead() ? health.lastCause() : DeathRules::Cause::TEAM);
            m_deathDetail = DeathRules::detail(RESPAWN_PLACE);
            showNotice(Notice::FAINTED);
        }
        if (m_respawn <= 0.0f) return;
        m_respawn = (std::max)(0.0f, m_respawn - dt);
        if (!m_respawnMoved && m_respawn <= RESPAWN_TIME * 0.5f) {
            m_respawnMoved = true;
            player.body.position = m_home;
            player.body.velocity = { 0.0f, 0.0f, 0.0f };
            health.restore();
            storage.healTeam(); // al volver al inicio, el equipo se cura
        }
    }

    bool inFarm() const { return world.flat.contains(player.body.position.x, player.body.position.z, 2.0f); }

    void startWarp(int to) {
        if (m_warpTo != 0 || m_respawn > 0.0f) return;
        m_warpTo = to;
        m_warp = 0.0f;
        m_warpMoved = false;
        if (fishing.active()) endFishing(true);
        aimMode = false;
        lockedTarget = nullptr;
    }

    // --- Trabajadores del hogar ---
    // Al llegar al hogar se simula lo que pasó mientras estabas fuera (con tope): crecen las plantas y los pokémon trabajan; se avisa de lo recogido.
    // Dentro del hogar se ven trabajando. Los oficios están en FarmWork; aquí se aplican a las parcelas reales.
    void updateFarmWork(float dt) {
        const bool here = inFarm() && m_warpTo != WARP_HOME;
        if (here && !m_wasFarm) {
            const double away = farmWork.settle();
            m_summary.clear();
            m_quiet = true;
            for (double t = 0.0; t < away; t += FarmWork::STEP_SECONDS) {
                for (const Crops::Plot& plot : plots) if (plot.built) nodes[static_cast<size_t>(plot.node)].update(FarmWork::STEP_SECONDS);
                stepCrew(FarmWork::STEP_SECONDS, false);
            }
            m_quiet = false;
            std::string text;
            for (const auto& [itemId, count] : m_summary) {
                const Item* item = m_data->item(itemId);
                if (item) text += (text.empty() ? "" : ", ") + std::to_string(count) + "x " + m_data->itemName(*item);
            }
            if (!text.empty()) showNotice(Notice::REWARD, "Trabajadores: " + text);
            m_summary.clear();
        } else if (!here && m_wasFarm) farmWork.leave();
        m_wasFarm = here;
        if (here) { stepCrew(dt, true); stepBuilders(dt); }
    }

    // Sitios de trabajo del hogar: los huecos de las estaciones (un trabajador guarda el índice).
    int siteCount() const { return static_cast<int>(plots.size()); }
    const Crops::Plot& site(int i) const { return plots[static_cast<size_t>(i)]; }
    bool siteUsable(int i) const { const Crops::Plot& p = site(i); return p.built && p.node >= 0 && p.node < static_cast<int>(nodes.size()); }
    const StationType* stationOf(const Crops::Plot& plot) const { return m_data->station(plot.type); }
    const Base::Station* homeStationOf(const Crops::Plot& plot) const { return plot.station >= 0 && plot.station < static_cast<int>(home.stations.size()) ? &home.stations[static_cast<size_t>(plot.station)] : nullptr; }
    // Multiplicadores de la estación a la que pertenece un hueco (nivel propio de la estación, tabla station_level).
    float timeFactor(const Crops::Plot& plot) const { const StationType* t = stationOf(plot); const Base::Station* s = homeStationOf(plot); return t && s ? BaseRules::timeFactor(*t, s->level) : 1.0f; }
    float yieldFactor(const ResourceNode& node) const {
        const int index = static_cast<int>(&node - nodes.data());
        for (const Crops::Plot& plot : plots) if (plot.node == index) { const StationType* t = stationOf(plot); const Base::Station* s = homeStationOf(plot); return plot.built && t && s ? BaseRules::yield(*t, s->level) : 1.0f; }
        return 1.0f;
    }

    bool plotRipe(const Crops::Plot& plot) const {
        if (!plot.built || plot.ore) return false;
        const ResourceNode& node = nodes[static_cast<size_t>(plot.node)];
        if (node.gone()) return false;
        if (node.fruitTree()) return node.fruitReady();
        return !ResourceStyle::isTree(ResourceStyle::look(node.typeId()).shape) && !node.growing() && node.plant() && node.workable(); // los árboles no frutales no los talan los trabajadores
    }

    bool plotChoppable(const Crops::Plot& plot) const {
        if (!plot.built || plot.ore) return false;
        const ResourceNode& node = nodes[static_cast<size_t>(plot.node)];
        return !node.gone() && !node.fruitTree() && !node.growing() && node.plant() && ResourceStyle::isTree(ResourceStyle::look(node.typeId()).shape) && node.workable();
    }

    bool plotMinable(const Crops::Plot& plot) const {
        if (!plot.built || !plot.ore || plot.node < 0) return false;
        const ResourceNode& node = nodes[static_cast<size_t>(plot.node)];
        return !node.gone() && node.workable();
    }

    bool plotPlantable(const Crops::Plot& plot) const {
        if (!plot.built || plot.ore || plot.plan < 0 || !nodes[static_cast<size_t>(plot.node)].gone()) return false;
        const Plantable* plant = m_data->plantable(plot.plan);
        if (!plant || plant->stationTypeId != plot.type) return false;
        const Item* seeds = seedItem(plot.plan);
        return seeds && inventory.count(seeds->id) > 0 && Crops::typeIndexOf(*m_data, plot.plan) >= 0;
    }

    // Sitio al que va un trabajador según su oficio, o -1 si no hay nada que hacer. Cada sitio lo atiende un solo trabajador (salvo el riego, que puede repetir).
    int pickPlot(FarmWork::Role role, const std::vector<FarmWork::Worker>& crew, size_t self) const {
        const int count = siteCount();
        const FarmWork::Worker& w = crew[self];
        (void)w;
        const auto taken = [&](int i) { for (size_t k = 0; k < crew.size(); ++k) if (k != self && crew[k].plot == i) return true; return false; };
        const auto nearer = [&](int best, int i) { // la parcela más cercana al trabajador
            if (best < 0) return i;
            const auto dist = [&](int k) { const float dx = site(k).position.x - w.x, dz = site(k).position.z - w.z; return dx * dx + dz * dz; };
            return dist(i) < dist(best) ? i : best;
        };
        const auto growing = [&](int i) { return siteUsable(i) && !site(i).ore && !nodes[static_cast<size_t>(site(i).node)].gone() && nodes[static_cast<size_t>(site(i).node)].growing(); };
        int best = -1;
        if (role == FarmWork::Role::WATER) { // riega las plantas que aún crecen: la más cercana libre (si todas están cogidas, la más cercana)
            for (int i = 0; i < count; ++i) if (growing(i) && !taken(i)) best = nearer(best, i);
            if (best < 0) for (int i = 0; i < count; ++i) if (growing(i)) best = nearer(best, i);
            return best;
        } else if (role == FarmWork::Role::CHOP || role == FarmWork::Role::MINE) {
            for (int i = 0; i < count; ++i) if (!taken(i) && (role == FarmWork::Role::CHOP ? plotChoppable(site(i)) : plotMinable(site(i)))) best = nearer(best, i);
            return best;
        } else if (role == FarmWork::Role::GATHER) { // primero lo que está listo; si no, sembrar lo designado
            for (int i = 0; i < count; ++i) if (!taken(i) && plotRipe(site(i))) best = nearer(best, i);
            if (best >= 0) return best;
            for (int i = 0; i < count; ++i) if (!taken(i) && plotPlantable(site(i))) best = nearer(best, i);
            return best;
        }
        return -1;
    }

    bool jobValid(FarmWork::Role role, int index) const {
        if (index < 0 || index >= siteCount() || !siteUsable(index)) return false;
        const Crops::Plot& plot = site(index);
        const ResourceNode& node = nodes[static_cast<size_t>(plot.node)];
        if (role == FarmWork::Role::WATER) return !plot.ore && !node.gone() && node.growing();
        if (role == FarmWork::Role::CHOP) return plotChoppable(plot);
        if (role == FarmWork::Role::MINE) return plotMinable(plot);
        return plotRipe(plot) || plotPlantable(plot);
    }

    // --- Registro de los trabajadores: cada línea dice qué hace o por qué no hace nada (solo se escribe cuando cambia, no cada fotograma). ---
    static const char* roleName(FarmWork::Role role) {
        switch (role) { case FarmWork::Role::WATER: return "regar"; case FarmWork::Role::GATHER: return "recolectar"; case FarmWork::Role::CHOP: return "talar"; case FarmWork::Role::MINE: return "picar"; default: return "ninguno"; }
    }
    void crewLog(FarmWork::Worker& w, size_t index, const PokemonSpecies* species, FarmWork::Role role, const std::string& message) {
        const std::string line = "#" + std::to_string(index) + " " + (species ? species->name : std::string("?")) + " (" + roleName(role) + "): " + message;
        if (line == w.note) return;
        w.note = line;
        Logger::logInfo("CREW", line);
    }
    // Describe una parcela: estación, posición, nodo (crecimiento, golpes, listo) y designación de siembra con lo que falla.
    std::string plotDescribe(int index) const {
        if (index < 0 || index >= siteCount()) return "parcela " + std::to_string(index) + " fuera de rango (" + std::to_string(siteCount()) + " sitios)";
        const Crops::Plot& plot = site(index);
        std::string out = "parcela " + std::to_string(index) + " [" + (stationOf(plot) ? stationOf(plot)->name : std::string("sin estación")) + " en " + std::to_string(plot.position.x) + "," + std::to_string(plot.position.z) + "]";
        if (!plot.built) return out + " sin construir";
        if (plot.node < 0 || plot.node >= static_cast<int>(nodes.size())) return out + " sin nodo (node=" + std::to_string(plot.node) + ")";
        const ResourceNode& node = nodes[static_cast<size_t>(plot.node)];
        out += std::string(plot.ore ? " mina" : " cultivo") + " nodo tipo " + std::to_string(node.typeId()) + (node.gone() ? " vacío" : " con planta") + " crecimiento " + std::to_string(node.growth()) + " golpes " + std::to_string(node.hits()) + (node.growing() ? " creciendo" : "") + (node.workable() ? " recolectable" : " no recolectable");
        if (plot.plan >= 0) {
            const Plantable* plant = m_data->plantable(plot.plan);
            const Item* seeds = plant ? seedItem(plot.plan) : nullptr;
            out += " designada " + std::to_string(plot.plan) + (plant ? "" : " (SIN fila en plantable)") + (plant && plant->stationTypeId != plot.type ? " (su estación es otra: " + std::to_string(plant->stationTypeId) + " vs " + std::to_string(plot.type) + ")" : "")
                + (seeds ? " semillas " + std::to_string(inventory.count(seeds->id)) : " (SIN objeto de semilla)") + (Crops::typeIndexOf(*m_data, plot.plan) < 0 ? " (SIN tipo de nodo)" : "");
        } else out += " sin designación de siembra";
        return out;
    }
    // Por qué un trabajador no encuentra nada que hacer: recuento de lo que hay en el hogar.
    std::string idleReason(FarmWork::Role role) const {
        const int count = siteCount();
        int usable = 0, growingN = 0, ripe = 0, plantable = 0, planned = 0, emptyN = 0, minable = 0, choppable = 0;
        for (int i = 0; i < count; ++i) {
            if (!siteUsable(i)) continue;
            ++usable;
            const Crops::Plot& plot = site(i);
            const ResourceNode& node = nodes[static_cast<size_t>(plot.node)];
            if (!plot.ore && node.growing() && !node.gone()) ++growingN;
            if (plotRipe(plot)) ++ripe;
            if (plotPlantable(plot)) ++plantable;
            if (plotMinable(plot)) ++minable;
            if (plotChoppable(plot)) ++choppable;
            if (!plot.ore && node.gone()) { ++emptyN; if (plot.plan >= 0) ++planned; }
        }
        return "sin tarea: " + std::to_string(usable) + "/" + std::to_string(count) + " sitios usables, creciendo " + std::to_string(growingN) + ", listos " + std::to_string(ripe) + ", vacíos " + std::to_string(emptyN) + " (con designación " + std::to_string(planned)
            + ", sembrables ahora " + std::to_string(plantable) + "), minables " + std::to_string(minable) + ", talables " + std::to_string(choppable) + (role == FarmWork::Role::NONE ? "; su especie no tiene oficio" : "");
    }

    // Devuelve si el trabajo cambió algo (crecimiento, golpes, cosecha, siembra); el llamador lo escribe en el registro.
    bool performJob(FarmWork::Role role, int index, const PokemonSpecies& species) {
        Crops::Plot& plot = plots[static_cast<size_t>(index)];
        ResourceNode& node = nodes[static_cast<size_t>(plot.node)];
        const auto signature = [&]() { return std::make_tuple(node.gone(), node.growth(), node.hits(), node.fruitRipeness()); };
        const auto before = signature();
        const long long stock = inventoryTotal();
        if (role == FarmWork::Role::WATER) node.water(FarmWork::speed(species));
        else if (role == FarmWork::Role::CHOP || role == FarmWork::Role::MINE) { node.prepareHarvest(); workNode(node, false); }
        else if (plotRipe(plot)) {
            if (node.fruitTree()) collectTreeFruit(node);
            else { node.prepareHarvest(); workNode(node, false); } // cosecha: el cultivo da su material y el hueco queda libre (la planta muere)
        } else if (plotPlantable(plot)) {
            m_seedCrop = plot.plan;
            sow(index, false);
        }
        return signature() != before || inventoryTotal() != stock;
    }
    long long inventoryTotal() const { long long total = inventory.money(); for (const Item& item : m_data->items) total += static_cast<long long>(item.id + 1) * inventory.count(item.id); return total; }

    // Colisión de un trabajador: las mesas construidas (salvo aquella en la que trabaja), los demás trabajadores y el jugador lo empujan fuera.
    void collideWorker(std::vector<FarmWork::Worker>& crew, size_t self, int ownStation) {
        FarmWork::Worker& w = crew[self];
        constexpr float R = 0.45f;
        for (size_t k = 0; k < home.stations.size(); ++k) {
            const Base::Station& st = home.stations[k];
            if (!st.built || static_cast<int>(k) == ownStation) continue;
            const StationType* t = m_data->station(st.typeId);
            if (!t) continue;
            const DirectX::XMFLOAT2 h = footprintHalf(*t, st.yaw);
            const float nx = (std::clamp)(w.x, st.position.x - h.x, st.position.x + h.x), nz = (std::clamp)(w.z, st.position.z - h.y, st.position.z + h.y);
            float dx = w.x - nx, dz = w.z - nz;
            const float d2 = dx * dx + dz * dz;
            if (d2 >= R * R) continue;
            if (d2 < 1e-6f) { // dentro de la mesa: sale por el lado más cercano
                const float ex = h.x - std::fabs(w.x - st.position.x), ez = h.y - std::fabs(w.z - st.position.z);
                if (ex < ez) w.x = st.position.x + (w.x >= st.position.x ? 1.0f : -1.0f) * (h.x + R);
                else w.z = st.position.z + (w.z >= st.position.z ? 1.0f : -1.0f) * (h.y + R);
            } else { const float d = std::sqrt(d2); w.x = nx + dx / d * R; w.z = nz + dz / d * R; }
        }
        const auto separate = [&](float ox, float oz, float minDist) {
            float dx = w.x - ox, dz = w.z - oz;
            const float d = std::sqrt(dx * dx + dz * dz);
            if (d >= minDist) return;
            if (d < 1e-4f) { dx = 1.0f; dz = 0.0f; } else { dx /= d; dz /= d; }
            w.x = ox + dx * minDist;
            w.z = oz + dz * minDist;
        };
        for (size_t k = 0; k < crew.size(); ++k) if (k != self && crew[k].placed) separate(crew[k].x, crew[k].z, R * 2.0f);
        separate(player.body.position.x, player.body.position.z, 0.8f);
    }

    // Un paso del trabajo de los pokémon del hogar. 'visual': caminan hasta el sitio (en la simulación de la ausencia llegan al instante).
    void stepCrew(float dt, bool visual) {
        const std::vector<OwnedPokemon>& team = storage.farm();
        farmWork.sync(team.size());
        std::vector<FarmWork::Worker>& crew = farmWork.crew();
        for (size_t i = 0; i < team.size(); ++i) {
            FarmWork::Worker& w = crew[i];
            const PokemonSpecies* species = m_data->speciesById(team[i].speciesId);
            const FarmWork::Role role = species ? FarmWork::roleOf(*species) : FarmWork::Role::NONE;
            const float angle = static_cast<float>(i) * 1.0472f + 0.5f, restX = world.flat.x + std::cos(angle) * 6.5f, restZ = world.flat.z + std::sin(angle) * 6.5f;
            if (!w.placed) { w.x = restX; w.z = restZ; w.placed = true; w.phase = static_cast<float>(i) * 12.0f; }
            w.phase = std::fmod(w.phase + dt, FarmWork::WORK_SECONDS + FarmWork::REST_SECONDS);
            w.working = false;
            const bool shift = role != FarmWork::Role::NONE && w.phase < FarmWork::WORK_SECONDS && siteCount() > 0;
            if (shift && w.plot >= 0 && !jobValid(role, w.plot)) w.plot = -1; // ya no hay nada que hacer ahí (lo hizo el jugador, etc.)
            if (shift && w.plot < 0) {
                w.plot = pickPlot(role, crew, i);
                w.cycle = 0.0f;
                if (w.plot >= 0) crewLog(w, i, species, role, "va a " + plotDescribe(w.plot));
            }
            w.idleLog -= dt;
            if (w.idleLog <= 0.0f && species) { // sin tarea: se escribe por qué (como mucho cada 5 s, y solo si el motivo cambió)
                w.idleLog = 5.0f;
                if (role == FarmWork::Role::NONE) crewLog(w, i, species, role, "no trabaja: la especie no tiene habilidad de oficio (skill_id=" + std::to_string(species->skillId) + ")");
                else if (shift && w.plot < 0) crewLog(w, i, species, role, idleReason(role));
            }
            float tx = restX, tz = restZ;
            if (shift && w.plot >= 0) {
                const Crops::Plot& plot = site(w.plot);
                const StationType* type = stationOf(plot);
                const float stand = !type ? 1.5f : type->plants() ? type->slotSize * 0.5f + 1.0f : type->size * 0.5f; // junto al hueco (plantas) o al borde de la mesa (mina)
                const float dx = world.flat.x - plot.position.x, dz = world.flat.z - plot.position.z, d = (std::max)(0.01f, std::sqrt(dx * dx + dz * dz));
                tx = plot.position.x + dx / d * stand;
                tz = plot.position.z + dz / d * stand;
            } else w.plot = -1;
            const float dx = tx - w.x, dz = tz - w.z, d = std::sqrt(dx * dx + dz * dz);
            if (visual && d > 0.45f) {
                const float step = (std::min)(d, FarmWork::WALK_SPEED * dt);
                w.x += dx / d * step;
                w.z += dz / d * step;
                w.yaw = std::atan2(dx, dz);
                collideWorker(crew, i, shift && w.plot >= 0 ? site(w.plot).station : -1);
                continue;
            }
            if (!visual) { w.x = tx; w.z = tz; }
            if (w.plot < 0 || !shift) continue;
            const Crops::Plot& plot = site(w.plot);
            w.yaw = std::atan2(plot.position.x - w.x, plot.position.z - w.z); // mira a lo que trabaja
            w.working = true;
            w.cycle += dt;
            if (species && w.cycle >= FarmWork::cycleSeconds(*species) * timeFactor(plot)) { // la mejora de la estación acorta cada trabajo
                const std::string before = plotDescribe(w.plot);
                const bool changed = performJob(role, w.plot, *species);
                if (visual) w.note.clear(); // en pantalla el resultado de cada trabajo se escribe; en la simulación de la ausencia solo si cambia (si no, cientos de líneas iguales)
                crewLog(w, i, species, role, changed ? "hecho en " + plotDescribe(w.plot) : "SIN EFECTO en " + before + " -> ahora: " + plotDescribe(w.plot));
                if (visual) w.note.clear();
                w.last = w.plot;
                w.plot = -1;
                w.cycle = 0.0f;
            }
        }
    }

    // Los constructores se ven en la base: van a la obra en marcha (la más cercana a cada uno) y martillean; sin obra esperan junto a la estación.
    void stepBuilders(float dt) {
        const std::vector<OwnedPokemon>& team = storage.builders();
        std::vector<FarmWork::Worker>& crew = farmWork.builderCrew();
        crew.resize(team.size());
        for (size_t i = 0; i < team.size(); ++i) {
            FarmWork::Worker& w = crew[i];
            const float angle = 3.6f + static_cast<float>(i) * 0.9f, restX = world.flat.x + std::cos(angle) * 8.5f, restZ = world.flat.z + std::sin(angle) * 8.5f;
            if (!w.placed) { w.x = restX; w.z = restZ; w.placed = true; }
            w.working = false;
            int target = -1;
            float best = 1e9f;
            for (size_t k = 0; k < home.stations.size(); ++k) {
                const Base::Station& st = home.stations[k];
                if (!st.built || st.buildLeft <= 0.0f) continue;
                const float dx = st.position.x - w.x, dz = st.position.z - w.z, d2 = dx * dx + dz * dz;
                if (d2 < best) { best = d2; target = static_cast<int>(k); }
            }
            float tx = restX, tz = restZ, lookX = 0.0f, lookZ = 0.0f;
            if (target >= 0) {
                const Base::Station& st = home.stations[static_cast<size_t>(target)];
                const StationType* type = m_data->station(st.typeId);
                const float stand = (type ? type->size * 0.5f : 1.5f) + 0.9f;
                const float a = static_cast<float>(i) * 2.2f + 0.6f;
                tx = st.position.x + std::cos(a) * stand;
                tz = st.position.z + std::sin(a) * stand;
                lookX = st.position.x; lookZ = st.position.z;
            }
            const float dx = tx - w.x, dz = tz - w.z, d = std::sqrt(dx * dx + dz * dz);
            if (d > 0.45f) {
                const float step = (std::min)(d, FarmWork::WALK_SPEED * dt);
                w.x += dx / d * step; w.z += dz / d * step;
                w.yaw = std::atan2(dx, dz);
                continue;
            }
            if (target >= 0) { w.yaw = std::atan2(lookX - w.x, lookZ - w.z); w.working = true; }
        }
    }

    public:
    // --- Estación de la base: subir el nivel de la base; las mesas de trabajo (cada una con su nivel) y el modo construcción ---
    DirectX::XMFLOAT3 stationPos() const { return { Crops::Farm::X + Crops::STATION_X, Physics::World::START_HEIGHT, Crops::Farm::Z + Crops::STATION_Z }; }
    int baseLevel() const { return home.level; }
    int baseWorkers() const { return BaseRules::workers(*m_data, home.level); }

    bool canPay(const std::vector<MaterialCost>& cost) const { return CostRules::canPay(*m_data, inventory, cost); }
    std::string materialName(int materialId) const { return CostRules::name(*m_data, materialId); }
    int materialCount(int materialId) const { return CostRules::owned(*m_data, inventory, materialId); }

    // Subir la base: lo que cuesta, cuántos trabajadores más da y qué estaciones nuevas caben (generado desde las tablas base_level y base_limit).
    struct BaseUpgrade {
        int level = 0, nextLevel = 0, workers = 0, nextWorkers = 0;
        std::vector<MaterialCost> cost;
        std::vector<std::string> unlocks;
        bool available = false, affordable = false;
    };
    BaseUpgrade baseUpgrade() const {
        BaseUpgrade up;
        up.level = home.level;
        up.nextLevel = home.level + 1;
        up.workers = baseWorkers();
        up.available = BaseRules::canUpgradeBase(*m_data, home.level);
        if (!up.available) return up;
        up.nextWorkers = BaseRules::workers(*m_data, up.nextLevel);
        up.cost = BaseRules::upgradeBaseCost(*m_data, home.level);
        for (const StationType& type : m_data->stations) {
            const int more = BaseRules::limit(*m_data, up.nextLevel, type.id) - BaseRules::limit(*m_data, home.level, type.id);
            if (more > 0) up.unlocks.push_back("+" + std::to_string(more) + " " + type.name);
        }
        up.affordable = canPay(up.cost);
        return up;
    }

    bool upgradeBase() {
        const BaseUpgrade up = baseUpgrade();
        if (!up.available || !up.affordable) return false;
        CostRules::pay(*m_data, inventory, up.cost);
        ++home.level;
        storage.setFarmSlots(baseWorkers());
        showNotice(Notice::INFO, "Base nivel " + std::to_string(home.level));
        return true;
    }

    // Una mesa de trabajo construida, para su pantalla: nivel, qué mejora al subirla y qué puede sacar.
    struct StationInfo {
        int index = -1;
        std::string name;
        bool plants = false;
        int level = 1, maxLevel = 1, slots = 1, nextSlots = 1, yieldPercent = 100, nextYieldPercent = 100, timePercent = 100, nextTimePercent = 100;
        std::vector<MaterialCost> cost;
        bool canUpgrade = false, affordable = false;
        struct Output { int nodeId; std::string name; int minLevel; bool unlocked; bool current; };
        std::vector<Output> outputs;
    };
    StationInfo stationInfo(int index) const {
        StationInfo info;
        if (index < 0 || index >= static_cast<int>(home.stations.size()) || !home.stations[static_cast<size_t>(index)].built) return info;
        const Base::Station& st = home.stations[static_cast<size_t>(index)];
        const StationType* type = m_data->station(st.typeId);
        if (!type) return info;
        const auto percent = [](float v) { return static_cast<int>(std::lround(v * 100.0f)); };
        info.index = index;
        info.name = type->name;
        info.plants = type->plants();
        info.level = st.level;
        info.maxLevel = type->maxLevel();
        info.slots = BaseRules::slots(*type, st.level);
        info.yieldPercent = percent(BaseRules::yield(*type, st.level));
        info.timePercent = percent(BaseRules::timeFactor(*type, st.level));
        info.canUpgrade = BaseRules::canUpgradeStation(*type, st.level) && st.buildLeft <= 0.0f;
        const int next = info.canUpgrade ? st.level + 1 : st.level;
        info.nextSlots = BaseRules::slots(*type, next);
        info.nextYieldPercent = percent(BaseRules::yield(*type, next));
        info.nextTimePercent = percent(BaseRules::timeFactor(*type, next));
        if (info.canUpgrade) { info.cost = BaseRules::upgradeStationCost(*type, st.level); info.affordable = canPay(info.cost); }
        for (const StationOutput& o : type->outputs) {
            const int t = Crops::typeIndexOf(*m_data, o.nodeId);
            info.outputs.push_back({ o.nodeId, t >= 0 ? m_data->nodes[static_cast<size_t>(t)].name : "?", o.minLevel, o.minLevel <= st.level, o.nodeId == st.output });
        }
        return info;
    }
    // Obra: construir o mejorar una estación tarda (base.build_seconds por nivel) y solo avanza si hay pokémon constructores; cada uno suma su velocidad.
    float builderSpeed() const {
        float total = 0.0f;
        for (const OwnedPokemon& b : storage.builders()) if (const PokemonSpecies* s = m_data->speciesById(b.speciesId); s && s->skillId == FarmWork::SKILL_BUILD) total += FarmWork::speed(*s);
        return total;
    }
    float buildSeconds(int level) const { return m_data->setting("base.build_seconds", 20.0f) * static_cast<float>((std::max)(1, level)); }
    void updateConstruction(float dt) {
        const float speed = builderSpeed();
        if (speed <= 0.0f) return;
        for (size_t i = 0; i < home.stations.size(); ++i) if (home.stations[i].buildLeft > 0.0f && home.progress(*m_data, nodes, plots, static_cast<int>(i), dt * speed)) {
            const StationType* t = m_data->station(home.stations[i].typeId);
            showNotice(Notice::INFO, (t ? t->name : std::string("Obra")) + " terminada");
        }
    }
    bool upgradeStation(int index) {
        const StationInfo info = stationInfo(index);
        if (info.index < 0 || !info.canUpgrade || !info.affordable) return false;
        CostRules::pay(*m_data, inventory, info.cost);
        home.beginUpgrade(*m_data, nodes, plots, index, buildSeconds(info.level + 1));
        showNotice(Notice::INFO, info.name + ": obra de mejora a nivel " + std::to_string(info.level + 1) + (builderSpeed() > 0.0f ? " en marcha" : " pendiente de un constructor"));
        return true;
    }
    bool setStationOutput(int index, int nodeId) { return home.setOutput(*m_data, nodes, plots, index, nodeId); }

    // Herramientas del modo construcción: una por tipo de estación (tabla station_type, mismo orden) y al final retirar.
    struct ToolInfo {
        int typeId = -1;
        std::string name, note, description, sprite;
        int categoryId = 0;
        std::vector<MaterialCost> cost; // (ya no se usa para construir: solo cuesta pokémonedas)
        int price = 0;                  // pokémonedas que cuesta construirla
        int gridW = 1, gridD = 1;       // casillas que ocupa
        int placed = 0, cap = 0;
        bool available = false;   // el nivel de la base permite otra y queda hueco en la reserva
        bool affordable = false;
    };

    std::vector<ToolInfo> buildTools() const {
        std::vector<ToolInfo> list;
        for (const StationType& type : m_data->stations) {
            ToolInfo info;
            info.typeId = type.id;
            info.name = type.name;
            info.description = type.description;
            info.sprite = type.sprite;
            info.categoryId = type.categoryId;
            info.price = type.buildPrice;
            info.gridW = type.gridW;
            info.gridD = type.gridD;
            info.placed = home.builtCount(type.id);
            info.cap = home.cap(*m_data, type.id);
            info.available = home.hasRoom(*m_data, type.id);
            info.note = std::to_string(info.placed) + " / " + std::to_string(info.cap) + " en la base nivel " + std::to_string(home.level);
            if (!info.available && info.placed >= info.cap) info.note += " · sube la base para más";
            info.affordable = info.available && inventory.money() >= info.price;
            list.push_back(info);
        }
        return list;
    }
    int removeTool() const { return static_cast<int>(m_data->stations.size()); }
    int moveTool() const { return static_cast<int>(m_data->stations.size()) + 1; }
    int rotateTool() const { return static_cast<int>(m_data->stations.size()) + 2; }

    using BuildInput = Base::BuildInput;
    Base::BuildState build;

    bool enterBuild() {
        if (!inFarm()) return false;
        build = Base::BuildState{};
        build.active = true;
        build.camX = player.body.position.x;
        build.camZ = player.body.position.z;
        return true;
    }
    void exitBuild() {
        build.active = false;
        camera.clearFree();
    }

    // --- Cuadrícula del modo construcción: cada estación ocupa un número fijo de casillas (tabla station_type: grid_w x grid_d) y se encaja en ellas. ---
    float gridCell() const { return m_data->setting("base.grid_cell_meters", 1.75f); }
    static float gridOriginX() { return Crops::Farm::X - Crops::Farm::HALF; }
    static float gridOriginZ() { return Crops::Farm::Z - Crops::Farm::HALF; }
    // Mitad del ancho y del fondo (m) de lo que ocupa, con el giro de la pieza (a 90º se intercambian).
    DirectX::XMFLOAT2 footprintHalf(const StationType& type, float yaw) const {
        const bool turned = std::fabs(std::sin(yaw)) > 0.7f;
        const float cell = gridCell();
        return { (turned ? type.gridD : type.gridW) * cell * 0.5f, (turned ? type.gridW : type.gridD) * cell * 0.5f };
    }
    // Centro de la pieza encajado en la cuadrícula (la esquina de su rectángulo cae sobre una línea).
    DirectX::XMFLOAT2 snapToGrid(const StationType& type, float yaw, float x, float z) const {
        const float cell = gridCell();
        const DirectX::XMFLOAT2 half = footprintHalf(type, yaw);
        const float w = half.x * 2.0f / cell, d = half.y * 2.0f / cell;
        const float ix = std::round((x - gridOriginX()) / cell - w * 0.5f), iz = std::round((z - gridOriginZ()) / cell - d * 0.5f);
        return { gridOriginX() + (ix + w * 0.5f) * cell, gridOriginZ() + (iz + d * 0.5f) * cell };
    }
    static bool overlaps(float ax, float az, const DirectX::XMFLOAT2& ah, float bx, float bz, const DirectX::XMFLOAT2& bh) {
        return std::fabs(ax - bx) < ah.x + bh.x - 0.01f && std::fabs(az - bz) < ah.y + bh.y - 0.01f;
    }
    static bool overlapsCircle(float x, float z, const DirectX::XMFLOAT2& half, float cx, float cz, float r) {
        const float nx = (std::clamp)(cx, x - half.x, x + half.x), nz = (std::clamp)(cz, z - half.y, z + half.y);
        return (nx - cx) * (nx - cx) + (nz - cz) * (nz - cz) < r * r;
    }
    // Zona construible: un único rectángulo de casillas completas en el centro de la isla (el modo construcción dibuja una sola cuadrícula sobre ella).
    // Radio medio del mayor cuadrado centrado en la isla que cabe entero dentro de su contorno (irregular) con un margen al borde: la cuadrícula queda toda dentro de la isla.
    float zoneMargin() const {
        static float cached = -1.0f;
        if (cached >= 0.0f) return cached;
        constexpr float EDGE_GAP = 3.0f;
        for (float m = Crops::Farm::HALF; m > 1.0f; m -= 0.25f) {
            bool inside = true;
            for (int k = 0; k <= 96 && inside; ++k) { // perímetro del cuadrado
                const float t = -m + 2.0f * m * static_cast<float>(k) / 96.0f;
                const float pts[4][2] = { { t, -m }, { t, m }, { -m, t }, { m, t } };
                for (const auto& pt : pts) {
                    const float r = std::hypot(pt[0], pt[1]), limit = Physics::World::Flat::edgeAt(Crops::Farm::HALF, std::atan2(pt[1], pt[0])) - EDGE_GAP;
                    if (r > limit) { inside = false; break; }
                }
            }
            if (inside) { cached = m; return m; }
        }
        cached = 4.0f;
        return cached;
    }
    struct BuildZone { float minX, maxX, minZ, maxZ; int cellsX, cellsZ; };
    BuildZone buildZone() const {
        const float cell = gridCell(), margin = zoneMargin();
        const int i0 = static_cast<int>(std::ceil((Crops::Farm::X - margin - gridOriginX()) / cell - 0.001f)), i1 = static_cast<int>(std::floor((Crops::Farm::X + margin - gridOriginX()) / cell + 0.001f));
        const int j0 = static_cast<int>(std::ceil((Crops::Farm::Z - margin - gridOriginZ()) / cell - 0.001f)), j1 = static_cast<int>(std::floor((Crops::Farm::Z + margin - gridOriginZ()) / cell + 0.001f));
        return { gridOriginX() + i0 * cell, gridOriginX() + i1 * cell, gridOriginZ() + j0 * cell, gridOriginZ() + j1 * cell, i1 - i0, j1 - j0 };
    }
    // ¿Cabe la pieza con su centro (ya encajado) en x, z? Dentro de la isla, sin pisar el portal, la estación de la base, el jugador ni otra mesa ya construida.
    bool placeValid(const StationType& type, float yaw, float x, float z, int skip = -1) const {
        const DirectX::XMFLOAT2 half = footprintHalf(type, yaw);
        const BuildZone zone = buildZone();
        if (x - half.x < zone.minX - 0.01f || x + half.x > zone.maxX + 0.01f || z - half.y < zone.minZ - 0.01f || z + half.y > zone.maxZ + 0.01f) return false;
        if (overlapsCircle(x, z, half, Crops::Farm::X, Crops::Farm::Z, 2.4f)) return false; // el portal
        const DirectX::XMFLOAT3 st = stationPos();
        if (overlapsCircle(x, z, half, st.x, st.z, 1.8f)) return false;                       // la estación de la base
        if (overlapsCircle(x, z, half, baseMachine.position.x, baseMachine.position.z, 1.6f)) return false; // el PC de la base
        if (overlapsCircle(x, z, half, boardPos.x, boardPos.z, 1.5f)) return false; // el tablón de encargos
        if (overlapsCircle(x, z, half, player.body.position.x, player.body.position.z, 0.6f)) return false; // el propio jugador
        for (const Trainer& t : trainers) if (t.style == Trainer::Style::SEEDS && overlapsCircle(x, z, half, t.body.position.x, t.body.position.z, 1.4f)) return false; // el tendero de semillas
        for (size_t oi = 0; oi < home.stations.size(); ++oi) {
            const Base::Station& other = home.stations[oi];
            if (!other.built || static_cast<int>(oi) == skip) continue;
            const StationType* t = m_data->station(other.typeId);
            if (t && overlaps(x, z, half, other.position.x, other.position.z, footprintHalf(*t, other.yaw))) return false;
        }
        return true;
    }

    // Estación construida que queda bajo el ratón, o -1.
    int stationAt(float x, float z) const {
        int best = -1;
        float bestD2 = 1.0e9f;
        for (size_t i = 0; i < home.stations.size(); ++i) {
            const Base::Station& st = home.stations[i];
            const StationType* t = m_data->station(st.typeId);
            if (!st.built || !t) continue;
            const DirectX::XMFLOAT2 half = footprintHalf(*t, st.yaw);
            const float d2 = (st.position.x - x) * (st.position.x - x) + (st.position.z - z) * (st.position.z - z);
            if (std::fabs(st.position.x - x) <= half.x && std::fabs(st.position.z - z) <= half.y && d2 < bestD2) { bestD2 = d2; best = static_cast<int>(i); }
        }
        return best;
    }

    // Retira una estación: devuelve la mitad de lo que costó construirla y subirla, y sus trabajadores buscan otra cosa.
    void removeStation(int index) {
        const Base::Station& st = home.stations[static_cast<size_t>(index)];
        if (const StationType* type = m_data->station(st.typeId)) {
            inventory.addMoney(type->buildPrice / 2); // devuelve la mitad de lo que costó construirla
            for (int l = 2; l <= st.level; ++l) if (const StationLevel* level = type->at(l)) CostRules::refund(*m_data, inventory, level->cost);
        }
        home.remove(*m_data, nodes, plots, index);
        for (FarmWork::Worker& w : farmWork.crew()) if (w.plot >= 0 && w.plot < siteCount() && plots[static_cast<size_t>(w.plot)].station == index) w.plot = -1;
    }

    // Un fotograma del modo construcción: cámara cenital libre, vista previa bajo el ratón y colocación.
    void updateBuild(float dt, const BuildInput& in) {
        if (!build.active) return;
        const int tools = static_cast<int>(m_data->stations.size());
        if (in.selectTool >= 0 && in.selectTool <= tools + 2) { if (in.selectTool != build.tool) build.carry = -1; build.tool = in.selectTool; }
        const float gy = Physics::World::START_HEIGHT;
        Base::updateCamera(build, camera, dt, in, gy);
        build.target = -1;
        build.valid = false;
        build.hint.clear();
        if (!build.hasGhost) return;
        if (build.tool == tools + 1) { // mover: primer clic coge la mesa, segundo la deja (conserva nivel, salida y cultivos)
            if (build.carry < 0) {
                build.target = stationAt(build.ghostX, build.ghostZ);
                build.valid = build.target >= 0;
                if (in.place && build.valid) { build.carry = build.target; build.ghostYaw = home.stations[static_cast<size_t>(build.carry)].yaw; }
                return;
            }
            const Base::Station& st = home.stations[static_cast<size_t>(build.carry)];
            const StationType* mt = m_data->station(st.typeId);
            if (!mt) { build.carry = -1; return; }
            const DirectX::XMFLOAT2 sn = snapToGrid(*mt, build.ghostYaw, build.ghostX, build.ghostZ);
            build.ghostX = sn.x; build.ghostZ = sn.y;
            build.ghostHalfX = footprintHalf(*mt, build.ghostYaw).x; build.ghostHalfZ = footprintHalf(*mt, build.ghostYaw).y;
            build.valid = placeValid(*mt, build.ghostYaw, build.ghostX, build.ghostZ, build.carry);
            if (!build.valid) build.hint = "No se puede dejar aquí";
            if (in.place && build.valid) {
                home.move(*m_data, world, nodes, plots, build.carry, build.ghostX, build.ghostZ, build.ghostYaw);
                build.carry = -1;
                Sound::emit(Sound::Sfx::PICK, { build.ghostX, gy, build.ghostZ });
            }
            return;
        }
        if (build.tool == tools + 2) { // girar: un clic sobre una mesa la gira 90° en su sitio
            build.target = stationAt(build.ghostX, build.ghostZ);
            build.valid = build.target >= 0;
            if (in.place && build.valid) {
                const Base::Station& st = home.stations[static_cast<size_t>(build.target)];
                const StationType* rt = m_data->station(st.typeId);
                const float yaw = st.yaw + DirectX::XM_PIDIV2;
                if (rt) {
                    const DirectX::XMFLOAT2 sn = snapToGrid(*rt, yaw, st.position.x, st.position.z);
                    if (placeValid(*rt, yaw, sn.x, sn.y, build.target)) { home.move(*m_data, world, nodes, plots, build.target, sn.x, sn.y, yaw); Sound::emit(Sound::Sfx::PICK, { sn.x, gy, sn.y }); }
                    else build.hint = "No cabe girada aquí";
                }
            }
            return;
        }
        if (build.tool >= tools) { // retirar
            build.target = stationAt(build.ghostX, build.ghostZ);
            build.valid = build.target >= 0;
            if (in.place && build.valid) { removeStation(build.target); Sound::emit(Sound::Sfx::PICK, { build.ghostX, gy, build.ghostZ }); }
            return;
        }
        const StationType& type = m_data->stations[static_cast<size_t>(build.tool)];
        const DirectX::XMFLOAT2 snapped = snapToGrid(type, build.ghostYaw, build.ghostX, build.ghostZ); // la pieza se encaja en la cuadrícula
        build.ghostX = snapped.x;
        build.ghostZ = snapped.y;
        build.ghostHalfX = footprintHalf(type, build.ghostYaw).x;
        build.ghostHalfZ = footprintHalf(type, build.ghostYaw).y;
        const std::vector<ToolInfo> info = buildTools();
        const ToolInfo& tool = info[static_cast<size_t>(build.tool)];
        if (!tool.available) build.hint = tool.placed >= tool.cap ? "No caben más a este nivel de la base" : "No hay hueco en la reserva";
        else if (!placeValid(type, build.ghostYaw, build.ghostX, build.ghostZ)) build.hint = "No se puede construir aquí";
        else if (!tool.affordable) build.hint = "Faltan pokémonedas";
        else build.valid = true;
        if (in.place && build.valid) {
            inventory.addMoney(-type.buildPrice);
            const int placedIndex = home.freeStation(type.id);
            home.place(*m_data, world, nodes, plots, placedIndex, build.ghostX, build.ghostZ, build.ghostYaw);
            home.stations[static_cast<size_t>(placedIndex)].buildLeft = home.stations[static_cast<size_t>(placedIndex)].buildTotal = buildSeconds(1);
            home.apply(*m_data, nodes, plots, placedIndex);
            Sound::emit(Sound::Sfx::PICK, { build.ghostX, gy, build.ghostZ });
        }
    }

    // Estado de la base para la partida guardada. Líneas: "base|nivel", "st|estación|construida|x|z|giro|nivel|material" y "sl|hueco|designada|planta (0 = vacío)|crecimiento|fruta".
    std::vector<std::string> storePlots() const {
        std::vector<std::string> list = { "base|" + std::to_string(home.level) };
        for (size_t i = 0; i < home.stations.size(); ++i) {
            const Base::Station& st = home.stations[i];
            if (!st.built) continue;
            list.push_back("st|" + std::to_string(i) + "|1|" + std::to_string(st.position.x) + "|" + std::to_string(st.position.z) + "|" + std::to_string(st.yaw) + "|" + std::to_string(st.level) + "|" + std::to_string(st.output) + "|" + std::to_string(st.buildLeft) + "|" + std::to_string(st.buildTotal) + "|" + std::to_string(st.upgradeTo));
        }
        for (size_t i = 0; i < plots.size(); ++i) {
            const Crops::Plot& plot = plots[i];
            if (!plot.built || plot.ore) continue;
            const ResourceNode& node = nodes[static_cast<size_t>(plot.node)];
            list.push_back("sl|" + std::to_string(i) + "|" + std::to_string(plot.plan) + "|" + std::to_string(node.gone() ? 0 : node.typeId()) + "|" + std::to_string(node.growth()) + "|" + std::to_string(node.fruitRipeness()));
        }
        for (const Order& o : orders) list.push_back("or|" + std::to_string(o.itemId) + "|" + std::to_string(o.quantity) + "|" + std::to_string(o.reward));
        return list;
    }

    void restorePlots(const std::vector<std::string>& list) {
        for (const std::string& text : list) { // nivel de la base y estaciones
            int a = 0, built = 0, level = 1, output = 0, upTo = 0;
            float x = 0.0f, z = 0.0f, yaw = 0.0f, left = 0.0f, total = 0.0f;
            if (std::sscanf(text.c_str(), "base|%d", &a) == 1) home.level = (std::clamp)(a, 0, (std::max)(0, m_data->maxBaseLevel()));
            else if (std::sscanf(text.c_str(), "st|%d|%d|%f|%f|%f|%d|%d|%f|%f|%d", &a, &built, &x, &z, &yaw, &level, &output, &left, &total, &upTo) >= 5 && built && a >= 0 && a < static_cast<int>(home.stations.size())) {
                home.place(*m_data, world, nodes, plots, a, x, z, yaw, level, output);
                Base::Station& st = home.stations[static_cast<size_t>(a)];
                st.buildLeft = (std::max)(0.0f, left); st.buildTotal = total; st.upgradeTo = upTo;
                if (st.buildLeft > 0.0f) home.apply(*m_data, nodes, plots, a);
            }
        }
        orders.clear();
        for (const std::string& text : list) { int item = 0, qty = 0, reward = 0; if (std::sscanf(text.c_str(), "or|%d|%d|%d", &item, &qty, &reward) == 3 && m_data->item(item) && qty > 0 && static_cast<int>(orders.size()) < ORDER_SLOTS) orders.push_back({ item, qty, reward }); }
        refillOrders();
        storage.setFarmSlots(baseWorkers());
        for (const std::string& text : list) { // lo plantado en cada hueco
            int index = 0, plan = -1, typeId = 0;
            float growth = 0.0f, fruit = 0.0f;
            if (std::sscanf(text.c_str(), "sl|%d|%d|%d|%f|%f", &index, &plan, &typeId, &growth, &fruit) < 5 || index < 0 || index >= static_cast<int>(plots.size()) || !plots[static_cast<size_t>(index)].built) continue;
            Crops::Plot& plot = plots[static_cast<size_t>(index)];
            const Plantable* plan_ = m_data->plantable(plan);
            plot.plan = plan_ && plan_->stationTypeId == plot.type ? plan : -1;
            const Plantable* planted = typeId > 0 ? m_data->plantable(typeId) : nullptr;
            const int t = planted && planted->stationTypeId == plot.type ? Crops::typeIndexOf(*m_data, typeId) : -1;
            if (t < 0) continue;
            const ResourceNodeType& type = m_data->nodes[static_cast<size_t>(t)];
            ResourceNode& node = nodes[static_cast<size_t>(plot.node)];
            node.sow(t, type.id, type.hits, growSecondsOf(*planted, type), RandomUtil::range(0.0f, 6.2831853f), planted->fruit);
            node.setState(growth, fruit);
        }
    }

    private:

    void updateWarp(float dt) {
        if (m_warpTo == 0) return;
        m_warp += dt;
        if (!m_warpMoved && m_warp >= WARP_COVER) { // ya cubierta la pantalla: se cambia de mapa
            m_warpMoved = true;
            const Portal& exit = m_warpTo == WARP_FARM ? farmGate : gate;
            player.body.position = exit.exitPoint();
            player.body.velocity = { 0.0f, 0.0f, 0.0f };
            player.body.onGround = false;
            lockedTarget = nullptr;
        }
        if (m_warpMoved && m_warp >= WARP_TIME && player.body.onGround) { // todo cargado (tiempo mínimo y pisando suelo): se descubre
            m_warpTo = 0;
            m_warp = 0.0f;
            m_warpMoved = false;
        }
    }

    // 0 = sin velo; 1 = pantalla cubierta. Se cubre rápido, aguanta mientras carga y se descubre poco a poco.
    float warpCover() const {
        if (m_warpTo == 0) return 0.0f;
        const float in = (std::min)(m_warp / WARP_COVER, 1.0f);
        const float reveal = m_warp - (WARP_TIME - WARP_REVEAL);
        return (std::min)(in, m_warpMoved && reveal > 0.0f ? (std::max)(0.0f, 1.0f - reveal / WARP_REVEAL) : 1.0f);
    }

    // 0 = sin pantalla de carga; 1 = pantalla completa (se funde a negro, espera y vuelve).
    float loadingFade() const {
        if (m_respawn <= 0.0f) return 0.0f;
        return (std::min)((RESPAWN_TIME - m_respawn) / 0.7f, 1.0f) * (std::min)(m_respawn / 0.9f, 1.0f);
    }

    // Lava: daño y quemadura. La quemadura se apaga con agua o deslizándose por el suelo.
    void updateBurn(float dt) {
        const DirectX::XMFLOAT3& at = player.body.position;
        if (world.inLava(at.x, at.z, player.body.feet())) {
            health.hurt(HealthRules::LAVA_PER_SECOND * dt, DeathRules::Cause::LAVA);
            health.ignite();
        } else if (health.burning() && (player.sliding() || world.waterDepth(at.x, at.z, player.body.feet()) > 0.2f)) {
            health.extinguish();
        }
    }

    // Aguas termales: cada charca tiene su temporizador, que empieza de 0 al entrar en ella. Mientras no vence cura poco a poco; después daña.
    void updateSpring(float dt) {
        const DirectX::XMFLOAT3& at = player.body.position;
        const int pool = world.springAt(at.x, at.z, player.body.feet());
        if (pool != m_pool) { m_pool = pool; m_poolTime = 0.0f; }
        if (pool < 0) return;
        m_poolTime += dt;
        if (m_poolTime < HealthRules::SPRING_SAFE_TIME) {
            health.heal(HealthRules::SPRING_HEAL_PER_SECOND * dt);
            healCompanion(HealthRules::SPRING_HEAL_PER_SECOND * 0.01f * dt); // el compañero también se cura en el agua caliente
        }
        else health.hurt(HealthRules::SPRING_HURT_PER_SECOND * dt, DeathRules::Cause::SPRING);
    }

    bool concealsPlayer(const ResourceNode& node) const {
        if (ResourceStyle::look(node.typeId()).shape != ResourceStyle::Shape::BUSH) return false;
        return Geometry::within(node.body.position, player.body.position, CONCEAL_RADIUS) && std::fabs(node.body.position.y - player.body.position.y) < 1.5f;
    }

    bool isBehind(const CaptureTarget& t) const {
        return CaptureRules::isBehind(t.body.position, t.yaw(), player.body.position);
    }

    float chancePercent(const CaptureTarget& t, float ballMultiplier) const {
        const PokemonSpecies* species = m_data->speciesById(t.speciesId());
        const float base = species ? CaptureRules::basePercent(species->catchRate, t.level(), progress.level()) * CaptureRules::hpFactor(t.hpFraction()) * (t.shiny() ? CaptureRules::SHINY_RATE : 1.0f) : 0.0f;
        return CaptureRules::percent(base, isBehind(t), m_concealed, ballMultiplier, t.eating());
    }

    // Recoge lo usado desde el menú sobre un pokémon: una poción sobre el acompañante la usa el jugador (se vuelve hacia él, el pokémon se acerca, le rocía
    // y la guarda); sobre otro del equipo solo suena. Una evolución por objeto suena igual.
    void updatePotionFx(float dt) {
        PokemonStorage::MedicineUse use;
        if (storage.takeMedicine(use)) {
            const bool onActive = use.inTeam && use.index == storage.activeIndex();
            const TrainingItem* type = m_data->training(use.trainingId);
            if (use.onCompanion && storage.active()) m_shownUid = storage.active()->uid; // sobre el acompañante nunca se recoge ni vuelve a salir
            if (use.evolved) {
                if (onActive && storage.active()) m_itemEvolveUid = storage.active()->uid; // el efecto de evolución lo hace el acompañante en cuanto está fuera
                else Sound::emit(Sound::Sfx::EVOLVE, player.body.position);
            } else if (onActive && type && storage.active()) {
                m_pendingPotion = { type, storage.active()->uid, 6.0f }; // la usa en cuanto el pokémon está fuera (si salía otro, primero vuelve a su bola)
            } else Sound::emitGlobal(Sound::Sfx::HEAL);
        }
        if (m_pendingPotion.type) {
            const OwnedPokemon* lead = storage.active();
            m_pendingPotion.wait -= dt;
            if (!lead || lead->uid != m_pendingPotion.uid || m_pendingPotion.wait <= 0.0f) m_pendingPotion.type = nullptr;
            else if (lead->uid == m_shownUid && companion.active() && companion.speciesId() == lead->speciesId && !companion.changing() && !companion.tripActive() && potionFx.time < 0.0f) {
                const TrainingItem& type = *m_pendingPotion.type;
                potionFx = { type.asset, type.rgb >= 0 ? StyleRegistry::unpack(type.rgb) : DirectX::XMFLOAT3{ 1.0f, 1.0f, 1.0f }, 0.0f, false, type.effect == TrainingItem::Effect::REVIVE };
                player.act(PlayerAction::POTION);
                m_pendingPotion.type = nullptr;
            }
        }
        if (potionFx.time < 0.0f) return;
        potionFx.time += dt;
        const DirectX::XMFLOAT3& pet = companion.body.position;
        player.actionYaw = std::atan2(pet.x - player.body.position.x, pet.z - player.body.position.z);
        if (!potionFx.sprayed && potionFx.time >= (potionFx.give ? GIVE_TO : POTION_SPRAY_FROM)) { potionFx.sprayed = true; Sound::emit(Sound::Sfx::HEAL, companion.center()); }
        if (potionFx.time > POTION_FX_TIME) potionFx.time = -1.0f;
    }

    // Rueda de emisoras. T la abre / cierra; con ella abierta el ratón (o el stick) mueve un cursor en lugar de la cámara, el clic sobre una emisora
    // la sintoniza y cierra la rueda con calma, y el clic fuera del círculo la cierra sin cambiar nada. Devuelve true mientras controla la entrada.
    bool updateRadioWheel(float dt, const InputState& input) {
        if (input.radio) { if (radioOpen) closeRadio(); else openRadio(); }
        if (m_radioHold > 0.0f && (m_radioHold -= dt) <= 0.0f) radioOpen = false; // tras elegir, la rueda aguanta un instante y se desvanece
        radioFade = approach(radioFade, radioOpen ? 1.0f : 0.0f, dt / (radioOpen ? RADIO_FADE_IN : RADIO_FADE_OUT));
        if (!radioOpen || m_radioHold > 0.0f) return radioOpen;
        radioCursorX += input.lookX;
        radioCursorY += input.lookY;
        const float length = std::sqrt(radioCursorX * radioCursorX + radioCursorY * radioCursorY);
        if (length > Radio::Wheel::REACH) { radioCursorX *= Radio::Wheel::REACH / length; radioCursorY *= Radio::Wheel::REACH / length; }
        radioHover = Radio::Wheel::hit(radioCursorX, radioCursorY);
        if (input.throwBall) {
            if (radioHover >= 0) tuneRadio(radioHover);
            else if (radioHover == -2) closeRadio();
        }
        return true;
    }

    void openRadio() { radioOpen = true; m_radioHold = 0.0f; radioCursorX = radioCursorY = 0.0f; radioHover = -1; }
    void closeRadio() { radioOpen = false; m_radioHold = 0.0f; }

    // Sintoniza una emisora (0 = apagada) con una interferencia, y cierra la rueda sin brusquedad.
    void tuneRadio(int station) {
        if (station != radioStation) Sound::emitGlobal(Sound::Sfx::RADIO_TUNE);
        radioStation = station;
        m_radioHold = RADIO_PICK_HOLD;
    }

    static float approach(float value, float target, float step) { return value < target ? (std::min)(value + step, target) : (std::max)(value - step, target); }

    void showNotice(Notice kind, std::string text = {}) {
        notice = kind;
        noticeText = std::move(text);
        noticeTime = NOTICE_TIME;
    }

    // El resultado se decide al tocar la bola al pokémon, pero se anuncia cuando la animación lo revela.
    void handleCaptureEvent(const CaptureTarget& target, CaptureTarget::Event event) {
        if (event == CaptureTarget::Event::NONE) return;
        if (event == CaptureTarget::Event::ESCAPED) {
            if (target.boss && legend.active) { // un legendario que se libera: si ya no quedan intentos, se marcha para siempre
                if (legend.attempts <= 0) { const PokemonSpecies* gone = m_data->speciesById(target.speciesId()); endLegend((gone ? gone->name : std::string("El legendario")) + " se ha escapado y se marcha"); }
                else showNotice(Notice::INFO, "Se ha liberado. Te quedan " + std::to_string(legend.attempts) + " pokéballs");
                return;
            }
            showNotice(Notice::ESCAPED);
            return;
        }

        std::string text;
        float rarityXp = 1.0f; // la rareza de la especie multiplica la experiencia que da capturarla
        if (const PokemonSpecies* species = m_data->speciesById(target.speciesId()); species && m_data->legendary(*species)) {
            // Un legendario no se queda con el jugador: solo se registran sus datos en la Pokédex y el laboratorio lo agradece.
            storage.dexProgress.captured(species->id, target.shiny(), target.level());
            m_legendCaught = true;
            progress.addXp(static_cast<int>(std::lround(static_cast<float>(Xp::CAPTURE) * m_data->xpMultiplier(*species))));
            showNotice(Notice::REWARD, "Laboratorio del Profesor Oak: ¡Gracias por recoger los datos de " + species->name + "! Su registro ya está en la Pokédex y el legendario vuelve a su santuario. Nos ayudará a entender mejor el equilibrio del mundo.");
            return;
        }
        if (const PokemonSpecies* species = m_data->speciesById(target.speciesId())) {
            rarityXp = m_data->xpMultiplier(*species);
            OwnedPokemon owned;
            owned.speciesId = species->id;
            owned.level = (std::min)(target.level(), progress.levelCap()); // no puede pasar del límite del jugador
            owned.shiny = target.shiny();
            owned.ballId = target.ballId();
            owned.ivCaps = IvRules::rollCaps(CaptureRules::minimumRank(target.throwKind()));
            owned.nature = m_data->randomNatureId();
            bool sentToPc = false;
            const bool stored = storage.add(owned, sentToPc);
            text = (owned.shiny ? "* " : "") + species->name + "  Nv. " + std::to_string(owned.level) +
                   (!stored ? " (sin espacio)" : sentToPc ? " (enviado al PC)" : "");
        }
        if (const int levels = progress.addXp(static_cast<int>(std::lround(static_cast<float>(Xp::CAPTURE) * rarityXp))); levels > 0) text += "   ¡Nivel " + std::to_string(progress.level()) + "!";
        if (event == CaptureTarget::Event::CAPTURED && storage.active()) { // el compañero también gana (menos que si lo derrotara: misma fórmula, reducida)
            const int xp = storage.active()->level >= progress.levelCap() ? 0 : ExperienceRules::pokemonXp(target.level(), storage.active()->level, 1, rarityXp, ExperienceRules::Source::CAPTURE);
            storage.addXp(storage.activeIndex(), xp, progress.levelCap());
            if (xp > 0) text += "   +" + std::to_string(xp) + " PX";
        }
        switch (target.throwKind()) {
            case CaptureRules::Throw::LUCKY:       showNotice(Notice::LUCKY, text); break;
            case CaptureRules::Throw::SUPER_LUCKY: showNotice(Notice::SUPER_LUCKY, text); break;
            default:                               showNotice(Notice::CAPTURED, text); break;
        }
    }

    // Hábitat, clima y hora de un punto del mundo: lo que decide qué pokémon aparecen ahí.
    WildSpawn::Context spawnContext(float x, float z, int rod = 0, bool underground = false) const {
        WildSpawn::Context context;
        habitats.weights(x, z, context.habitats, underground);
        context.weather = weather.at(context.habitats);
        context.night = dayCycle.isNight();
        context.depth = underground ? habitats.under().depthAt(x, z) : world.waterDepth(x, z);
        context.rod = rod;
        if (!underground) { // ¿hay agua cerca? (para los pokémon que no se acercan al agua)
            for (int ring = 1; ring <= 3 && !context.nearWater; ++ring)
                for (int k = 0; k < 8 && !context.nearWater; ++k) {
                    const float a = static_cast<float>(k) * 0.7853982f, r = static_cast<float>(ring) * 5.0f;
                    context.nearWater = world.waterDepth(x + std::cos(a) * r, z + std::sin(a) * r) > WildSpawn::MAX_LAND_DEPTH;
                }
        }
        return context;
    }

    // Especie de un pokémon salvaje que acaba de aparecer, según el hábitat, el clima y la hora de donde sale.
    // false si ahí no puede vivir ninguno (el sitio se descarta).
    bool assignSpecies(CaptureTarget& target) const {
        const int index = WildSpawn::pick(*m_data, spawnContext(target.body.position.x, target.body.position.z, 0, target.deepSlot()));
        if (index < 0) return false;
        target.setSpecies(index, m_data->species[index].id, PokemonRules::rollLevel(m_data->species[index]), PokemonRules::rollShiny());
        warnIfOutOfBand(m_data->species[index], target.level());
        const PokemonSpecies& chosen = m_data->species[index];
        const float depthHere = world.waterDepth(target.body.position.x, target.body.position.z);
        target.setSwims(chosen.waterMode >= 2 && chosen.waterMode <= 3 ? true : chosen.waterMode == 1 && depthHere > WildSpawn::MAX_LAND_DEPTH);
        target.setMotion(chosen.floats, chosen.flies, chosen.skates, chosen.glides);
        if (chosen.waterMode == 2 || (chosen.waterMode == 1 && depthHere > WildSpawn::MAX_LAND_DEPTH)) target.setDive(0.0f, true); // se queda en la superficie
        if (chosen.name == "Zorua" || chosen.name == "Zoroark" || chosen.name == "Ditto") { // se hace pasar por otro pokémon de por aquí
            const WildSpawn::Context context = spawnContext(target.body.position.x, target.body.position.z, 0, target.deepSlot());
            for (int attempt = 0; attempt < 12; ++attempt) {
                const int other = WildSpawn::pick(*m_data, context);
                if (other < 0 || other == index) continue;
                const PokemonSpecies& mask = m_data->species[static_cast<size_t>(other)];
                if (mask.name == "Zorua" || mask.name == "Zoroark" || mask.name == "Ditto" || m_data->legendary(mask) || mask.waterMode != chosen.waterMode) continue;
                target.setDisguise(mask.id);
                break;
            }
        }
        return perchOnTree(target, m_data->species[index].name);
    }

    // Si un salvaje naciera fuera de la franja de nivel de su etapa lo deja escrito en el registro (no debería pasar nunca).
    static void warnIfOutOfBand(const PokemonSpecies& species, int level) {
        if (level >= (std::min)(species.minLevel, PokemonRules::bandTop(species)) && level <= PokemonRules::bandTop(species)) return;
        Logger::logError("SPAWN_NIVEL", species.name + " nivel " + std::to_string(level) + " fuera de su franja " + std::to_string(species.minLevel) + "-" + std::to_string(PokemonRules::bandTop(species)));
    }

    // Reglas de colocación respecto a los árboles (ver PerchRules): cuelga, posa, trepa o ronda junto a un árbol cercano.
    // false si la especie necesita un árbol y no hay ninguno cerca (el sitio se descarta).
    bool perchOnTree(CaptureTarget& target, const std::string& species) const {
        const PerchRules::Kind kind = PerchRules::kindOf(species);
        if (kind == PerchRules::Kind::NONE || target.deepSlot()) return true;
        const int wanted = PerchRules::treeFor(species);
        const float px = target.body.position.x, pz = target.body.position.z;
        const ResourceNode* best = nullptr;
        float bestD2 = PERCH_RADIUS * PERCH_RADIUS;
        for (const ResourceNode& node : nodes) {
            if (node.gone() || node.plot() || node.body.underground || !isTreeNode(node) || node.growth() < 0.99f || (wanted && node.typeId() != wanted)) continue;
            const float dx = node.body.position.x - px, dz = node.body.position.z - pz, d2 = dx * dx + dz * dz;
            if (d2 < bestD2) { bestD2 = d2; best = &node; }
        }
        if (!best) return kind == PerchRules::Kind::NEARBY; // los de suelo viven sin árbol; los demás no
        const ResourceStyle::Look look = ResourceStyle::look(best->typeId());
        const DirectX::XMFLOAT3& t = best->body.position;
        const float angle = RandomUtil::range(0.0f, 6.2831853f);
        if (kind == PerchRules::Kind::NEARBY) {
            const float r = RandomUtil::range(1.4f, 3.0f), x = t.x + std::cos(angle) * r, z = t.z + std::sin(angle) * r;
            target.moveTo(x, habitats.height(x, z), z); // conserva la especie ya elegida
            return true;
        }
        float radius = 1.0f, height = look.height * 0.6f;
        if (kind == PerchRules::Kind::HANG) { radius = RandomUtil::range(0.9f, 1.5f); height = look.height * RandomUtil::range(0.50f, 0.68f); }
        else if (kind == PerchRules::Kind::REST) { radius = RandomUtil::range(0.7f, 1.6f); height = look.height * RandomUtil::range(0.60f, 0.80f); }
        else { radius = look.half + 0.18f; height = RandomUtil::range(1.0f, (std::min)(3.0f, look.height * 0.4f)); }
        target.perch(t.x + std::cos(angle) * radius, t.y + height, t.z + std::sin(angle) * radius);
        return true;
    }

    // Pokémon que pica: especie según el agua de donde está el corcho y el nivel de la caña.
    bool assignFished(CaptureTarget& target) const {
        const int index = WildSpawn::pick(*m_data, spawnContext(target.body.position.x, target.body.position.z, rodLevel()));
        if (index < 0) return false;
        target.setSpecies(index, m_data->species[index].id, PokemonRules::rollLevel(m_data->species[index]), PokemonRules::rollShiny());
        target.setSwims(true);
        return true;
    }

    public:
    bool atFarm() const { return inFarm(); } // el jugador está en la base (la granja)
    bool companionGlows() const { return m_glows; } // el pokémon que acompaña tiene Bioluminiscencia: él brilla, no el entrenador
    DirectX::XMFLOAT3 companionLightPoint() const { return { companion.body.position.x, companion.body.position.y + Companion::SIZE * 0.6f, companion.body.position.z }; }
    private:

    // --- Pesca ---
    // Modelo de la herramienta que el jugador tiene en la mano para esa acción: "<asset del objeto>_<nivel>" (assets/models/items/herramientas/44_2.glb).
    // Nivel 0 si no la tiene o la acción no usa una herramienta.
    public:
    struct HeldTool { std::string model; int level = 0; };
    HeldTool heldTool(PlayerAction action) const {
        for (const Skill& skill : m_data->skills) {
            if (PlayerActions::parse(skill.animation) != action) continue;
            for (const Tool& tool : m_data->tools) {
                if (tool.skillId != skill.id) continue;
                const Item* item = m_data->toolItem(tool.id);
                const int level = (std::min)(inventory.skillLevel(skill.id), tool.maxLevel());
                if (!item || item->asset.empty() || level < 1) return {};
                return { item->asset + "_" + std::to_string(level), level };
            }
        }
        return {};
    }
    private:

    int rodLevel() const { return m_fishSkill >= 0 ? inventory.skillLevel(m_fishSkill) : 0; }
    bool hookReady() const { return wild.hookActive() && wild.hooked().hittable() && !wild.hooked().leaving(); }

    // Fin de la pesca (recoge la línea y, si hay pokémon enganchado, lo suelta).
    void endFishing(bool releaseHooked) {
        if (releaseHooked && wild.hookActive()) wild.releaseHook(player.body.position.x, player.body.position.z);
        fishing.reset();
        player.hold(PlayerAction::NONE);
    }

    // Capturar al enganchado: la pokéball sale de la mano hacia él (como un lanzamiento normal).
    void captureHooked() { captureDirect(wild.hooked()); }

    // Lanza la pokéball seleccionada directamente a un pokémon (el enganchado o el debilitado por el acompañante).
    // Siempre con la pokéball básica (la Honor Ball si es un legendario), sea cual sea la elegida en la rueda.
    void captureDirect(const CaptureTarget& wildTarget) {
        int basic = wildTarget.boss ? inventory.indexOfItem(LegendFight::HONOR_BALL_ITEM) : -1; // la captura rápida del legendario usa la Honor Ball
        if (basic < 0) basic = inventory.basicIndex();
        if (basic < 0) {
            return;
        }
        const DirectX::XMFLOAT3 target = wildTarget.center();
        const DirectX::XMFLOAT3 hand = handPosition();
        DirectX::XMFLOAT3 dir = { target.x - hand.x, target.y - hand.y, target.z - hand.z };
        const float length = (std::max)(std::sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z), 1.0e-3f);
        dir = { dir.x / length, dir.y / length, dir.z / length };
        player.act(PlayerAction::THROW);
        launch(target, dir, basic);
    }

    // Entrada y eventos de la pesca. true si la pulsación de interactuar se ha usado aquí.
    bool updateFishing(float dt, const InputState& input) {
        using Event = Fishing::Event;
        bool used = false, reel = false;
        const float yaw = camera.yaw();
        const DirectX::XMFLOAT3& p = player.body.position;
        const bool standing = !player.swimming() && !player.climbing() && player.body.onGround;
        DirectX::XMFLOAT3 water;
        m_castHint = !fishing.active() && !inFarm() && rodLevel() > 0 && standing && m_interaction.kind == Interaction::NONE && Fishing::findWater(world, p.x, p.z, yaw, water, player.body.feet());

        if (fishing.active() && rodLevel() <= 0) endFishing(true);
        if (fishing.active()) {
            if (input.interact) {
                used = true;
                if (fishing.hooked()) { if (hookReady()) captureHooked(); }
                else reel = true;
            }
            if (input.release && fishing.hooked() && hookReady()) endFishing(true);
        } else if (input.interact && m_castHint) {
            used = fishing.cast(world, p.x, p.z, yaw, inventory.skillSpeed(m_fishSkill), player.body.feet());
            if (used) {
                player.act(PlayerAction::FISH);
                player.hold(PlayerAction::FISH);
            }
        }
        if (fishing.active()) player.faceTarget(fishing.bobber().x, fishing.bobber().z); // mira hacia donde cayó el corcho, no hacia donde apunte la cámara

        switch (fishing.update(dt, reel, world, p.x, p.z)) {
            case Event::HOOKED:
                if (!wild.hook(fishing.bobber().x, fishing.bobber().y, fishing.bobber().z, yaw, [this](CaptureTarget& target) { return assignFished(target); })) {
                    endFishing(false);
                    showNotice(Notice::ESCAPED);
                }
                break;
            case Event::MISSED:   showNotice(Notice::ESCAPED); endFishing(false); break;
            case Event::TIMEOUT:
            case Event::LINE_CUT: endFishing(true); break;
            default: break;
        }
        if (fishing.hooked() && !wild.hookActive()) endFishing(false); // lo capturó o se fue
        if (!fishing.active() && !wild.hookActive()) player.hold(PlayerAction::NONE);
        return used;
    }

    // Un pokémon que evoluciona al remontar una cascada (Magikarp) que pasa cerca de una va hacia ella para intentar subirla: cada intento
    // tiene una probabilidad de éxito (si lo logra, evoluciona) y, si falla, descansa un rato antes de volver a intentarlo.
    // Devuelve el punto de la cascada hacia el que va (nullptr si no hay intento en marcha).
    const DirectX::XMFLOAT3* updateWaterfall(float dt, const PokemonSpecies* species) {
        m_cascadeRest = (std::max)(0.0f, m_cascadeRest - dt);
        const bool evolveReady = companion.takeEvolveReady();
        if (evolveReady && storage.active() && storage.active()->speciesId != companion.speciesId()) { // evolución por objeto: cambia de especie en pleno destello
            const PokemonSpecies* next = m_data->speciesById(storage.active()->speciesId);
            m_shownSpecies = storage.active()->speciesId;
            m_itemEvolveUid = 0; // evolución por objeto terminada: de ahí en adelante un cambio de especie sí cambiaría de pokémon
            if (next) companion.morph(next->id, m_data->levitates(*next));
        } else if (evolveReady && storage.active()) { // en lo alto de la cascada, en pleno destello
            const std::string before = storage.active()->speciesId >= 0 ? m_data->speciesById(storage.active()->speciesId)->name : std::string();
            if (const PokemonSpecies* next = storage.evolveBy(storage.activeIndex(), Evolution::Method::WATERFALL)) {
                m_shownSpecies = next->id; // misma criatura: no hay cambio de pokéball
                companion.morph(next->id, m_data->levitates(*next));
                showNotice(Notice::INFO, "¡" + before + " ha remontado la cascada y ha evolucionado a " + next->name + "!");
            }
        }
        if (companion.tripActive()) return nullptr;
        bool climbs = false;
        if (species) for (const Evolution& e : species->evolutions) climbs = climbs || e.method == Evolution::Method::WATERFALL;
        {   // el jugador remonta una cascada nadando con él al lado: tras unos segundos evoluciona
            float px = 0.0f, pz = 0.0f;
            const DirectX::XMFLOAT3& p = player.body.position;
            const float cx = companion.body.position.x - p.x, cz = companion.body.position.z - p.z;
            const bool together = cx * cx + cz * cz <= CASCADE_TOGETHER * CASCADE_TOGETHER;
            if (climbs && !companionDown() && !companion.changing() && together && (player.swimming() || player.diving()) && habitats.nearestCascade(p.x, p.z, CASCADE_PLAYER_RANGE, px, pz)) {
                m_cascadeTime += dt;
                if (m_cascadeTime >= CASCADE_TIME) { m_cascadeTime = 0.0f; companion.beginEvolve(); return nullptr; }
            } else {
                m_cascadeTime = (std::max)(0.0f, m_cascadeTime - dt);
            }
        }
        float fx = 0.0f, fz = 0.0f;
        if (!climbs || companionDown() || m_engaged || m_cascadeRest > 0.0f || companion.changing() ||
            !habitats.nearestCascade(companion.body.position.x, companion.body.position.z, CASCADE_SEEK, fx, fz)) return nullptr;
        m_cascadeGoal = { fx, companion.body.position.y, fz };
        if (!Geometry::within(m_cascadeGoal, companion.body.position, CASCADE_RANGE)) return &m_cascadeGoal; // todavía va hacia allí
        float tx = fx, ty = 0.0f, tz = fz;
        if (!habitats.cascadeTop(fx, fz, CASCADE_TOP_REACH, tx, ty, tz)) { m_cascadeRest = CASCADE_REST_MIN; return nullptr; }
        m_cascadeRest = RandomUtil::range(CASCADE_REST_MIN, CASCADE_REST_MAX);
        companion.beginClimb({ tx, ty + 0.1f, tz }, RandomUtil::range(0.0f, 1.0f) < CASCADE_SUCCESS, RandomUtil::range(0.35f, 0.75f));
        return nullptr;
    }

    // El líder del equipo acompaña al jugador y trabaja solo lo cercano: recoge plantas crecidas y objetos sueltos (cualquier
    // pokémon) y trabaja los nodos y riega las plantas si su habilidad del mundo llega al nivel que piden.
    void updateCompanion(float dt) {
        if (m_respawn <= 0.0f && storage.active() && storage.fainted(*storage.active()) && !companion.changing()) { // el compañero cae: vuelve a su bola y sale el siguiente
            const int next = storage.nextUsable();
            if (next >= 0) {
                const PokemonSpecies* fallen = m_data->speciesById(storage.active()->speciesId);
                storage.setActive(next);
                showNotice(Notice::INFO, (fallen ? fallen->name : std::string("Tu pokémon")) + " está debilitado");
            }
        }
        const OwnedPokemon* lead = storage.active();
        const PokemonSpecies* species = lead ? m_data->speciesById(lead->speciesId) : nullptr;
        if (!lead && companion.active()) companion.set(-1, false, false, player.body.position, camera.yaw());
        else if (lead && species && (lead->uid != m_shownUid || (lead->speciesId != m_shownSpecies && lead->uid != m_itemEvolveUid))) {
            m_shownUid = lead->uid; // otro pokémon (o ha evolucionado): vuelve el que está fuera y sale su pokéball
            m_shownSpecies = lead->speciesId;
            companion.swap(species->id, m_data->levitates(*species), lead->ballId, lead->shiny, player.body.position, camera.yaw());
        }
        if (m_itemEvolveUid != 0 && lead && lead->uid == m_itemEvolveUid && companion.active() && !companion.changing() && !companion.tripActive()) {
            if (companion.speciesId() == lead->speciesId) m_itemEvolveUid = 0; // ya sale con la nueva especie: solo brilla
            companion.beginEvolve(); // el destello cambia la especie (updateWaterfall) y entonces termina la evolución por objeto
        }
        if (companion.changing() || companion.tripActive()) species = nullptr; // durante el cambio o el intento de subir la cascada no trabaja
        updateDuel(dt, lead, species);
        if (companionDown()) species = nullptr; // debilitado: solo sigue al jugador hasta que lo reviva un objeto o el centro pokémon

        // Busca lo más cercano que sabe trabajar dentro de su radio de búsqueda; si está lejos, va hacia ello (aunque se separe
        // del jugador) y, al llegar, lo trabaja. Sin nada que hacer vuelve a seguir al jugador.
        ResourceNode* nodeTarget = nullptr;
        GroundItem* groundTarget = nullptr;
        Fruit* fruitTarget = nullptr;
        int level = 1;
        float best = 1.0e9f;
        const auto distance2 = [&](const DirectX::XMFLOAT3& at) { return Geometry::distance2XZ(at, companion.body.position); };
        const auto inRange = [&](const DirectX::XMFLOAT3& at) { return nearPlayer(at, Companion::SEARCH_RANGE); };
        // En un duelo siempre pelea; si un alfa nos ataca también se defiende aunque esté en recolección (en captura sigue capturando).
        if (species && (!m_engaged || !m_engaged->hostile)) { // quien nos ataca (el alfa o su manada vengadora) tiene prioridad sobre cualquier otra cosa
            if (CaptureTarget* attacker = nearestWild(Companion::SEARCH_RANGE, [&](const CaptureTarget& t) { return t.hostile && !t.boss && hitOn(t).lands(); })) { m_engaged = attacker; m_captureRest = 0.0f; }
        }
        const bool alphaFight = m_engaged && m_engaged->hostile && engagedValid(CompanionRules::Mode::BATTLE);
        const CompanionRules::Mode mode = (m_duelTrainer >= 0 || alphaFight) ? CompanionRules::Mode::BATTLE : storage.mode;
        tickCollectWindow(dt);
        // Lo que ya empezó (un árbol a medio talar, una roca a medio picar) lo termina aunque se cierre la ventana de recolección, pero no encadena el siguiente.
        if (m_taskNode >= 0) {
            ResourceNode& task = nodes[static_cast<size_t>(m_taskNode)];
            const ResourceNodeType& type = m_data->nodes[task.typeIndex()];
            if (species && inFarm() && mode == CompanionRules::Mode::COLLECT && task.workable() && !task.plant() && task.hits() > 0 && inRange(task.body.position)) {
                nodeTarget = &task;
                best = distance2(task.body.position);
                level = (std::max)(1, species->levelIn(type.skillId));
            } else m_taskNode = -1;
        }
        if (!nodeTarget && species && mode == CompanionRules::Mode::COLLECT && m_collecting) {
            // Las habilidades solo se usan en la base: en el mundo recolecta lo que puede coger (objetos del suelo y frutos caídos).
            for (ResourceNode& node : nodes) {
                if (!inFarm()) break;
                if (!node.canWork(false) || !treeWorkable(node, false) || !inRange(node.body.position)) continue;
                const ResourceNodeType& type = m_data->nodes[node.typeIndex()];
                const int skillLevel = species->levelIn(skillFor(node, type));
                if (usesSkill(node)) {
                    if (skillLevel < (watering(node) && isTreeNode(node) ? 1 : type.level)) continue; // no sabe regar / extraer esto, o no llega al nivel
                }
                const float d2 = distance2(node.body.position);
                if (d2 < best) {
                    best = d2;
                    nodeTarget = &node;
                    groundTarget = nullptr;
                    level = (std::max)(1, skillLevel);
                }
            }
            for (GroundItem& item : groundItems.entities) {
                if (!item.available() || !inRange(item.body.position)) continue;
                const float d2 = distance2(item.body.position);
                if (d2 < best) {
                    best = d2;
                    groundTarget = &item;
                    fruitTarget = nullptr;
                    nodeTarget = nullptr;
                    level = 1;
                }
            }
            for (Fruit& fruit : fruits) { // también recoge los frutos caídos (el jugador tiene prioridad: si los coge antes, ya no están)
                if (!fruit.available() || !fruit.body.onGround || !inRange(fruit.body.position)) continue;
                const float d2 = distance2(fruit.body.position);
                if (d2 < best) {
                    best = d2;
                    fruitTarget = &fruit;
                    groundTarget = nullptr;
                    nodeTarget = nullptr;
                    level = 1;
                }
            }
        }
        m_captureRest = (std::max)(0.0f, m_captureRest - dt);
        // Ataca al mismo salvaje hasta terminar con él (en captura, hasta dejarlo en el punto de captura rápida); el descanso
        // antes de ir a por otro empieza entonces, no tras cada golpe.
        const bool defending = m_engaged && m_engaged->hostile && engagedValid(mode); // un alfa nos ataca: en recolección también se defiende
        if (m_engaged && ((mode == CompanionRules::Mode::COLLECT && !defending) || !engagedValid(mode))) {
            m_engaged = nullptr;
            if (mode != CompanionRules::Mode::COLLECT) m_captureRest = RandomUtil::range(CompanionRules::CAPTURE_REST_MIN, CompanionRules::CAPTURE_REST_MAX);
        }
        const bool resting = m_duelTrainer < 0 && !m_engaged && m_captureRest > 0.0f; // (en un duelo no descansa: combate sin pausa) // entre combates sigue al jugador
        CaptureTarget* fightTarget = nullptr;
        if (species && (mode != CompanionRules::Mode::COLLECT || defending) && !resting) {
            fightTarget = m_engaged ? m_engaged : (m_duelTrainer >= 0 && wild.foe() && wild.foe()->hittable() ? wild.foe() : fightTargetFor(mode));
            m_engaged = fightTarget;
        }
        if (fightTarget) best = distance2(fightTarget->body.position);
        const DirectX::XMFLOAT3* fallGoal = (!nodeTarget && !groundTarget && !fruitTarget && !fightTarget) ? updateWaterfall(dt, species) : nullptr;
        const DirectX::XMFLOAT3* goal = nodeTarget ? &nodeTarget->body.position : groundTarget ? &groundTarget->body.position : fruitTarget ? &fruitTarget->body.position :
                                        fightTarget ? &fightTarget->body.position : fallGoal;
        const bool ranged = species && DamageRules::styleOf(*species) == DamageRules::Style::RANGED;
        const float fightReach = ranged ? CompanionRules::RANGED_RANGE : CompanionRules::ATTACK_RANGE;
        const float reach = fallGoal ? CASCADE_RANGE : nodeTarget ? Companion::WORK_RANGE + ResourceStyle::look(nodeTarget->typeId()).half :
                            fightTarget ? fightReach : Companion::WORK_RANGE;
        const float approach = fightTarget && ranged ? fightReach * CompanionRules::RANGED_APPROACH : Companion::APPROACH;
        bool arrived = goal && best <= reach * reach;
        if (arrived && fightTarget && ranged) arrived = !world.blocked(companion.center(), fightTarget->center()); // sin roca de por medio
        if (arrived && fightTarget && !ranged) arrived = best <= fightReach * fightReach;
        if (nodeTarget && arrived) nodeTarget->companionWorking();
        const float teamBonus = nodeTarget && arrived ? nodeTarget->teamBonus(false) : 1.0f;
        const float power = arrived ? Companion::workPower(fightTarget ? 1 : level, teamBonus) : 0.0f;
        const bool tending = potionFx.time >= 0.0f && potionFx.time < POTION_SPRAY_TO; // viene a donde el jugador le está curando
        if (!companion.update(dt, world, player.body.position, camera.yaw(), tending ? 0.0f : power, tending ? &player.body.position : goal, tending ? POTION_DISTANCE : approach, fightTarget != nullptr && !tending)) return;
        if (nodeTarget) workNode(*nodeTarget, false);
        else if (groundTarget) collect(*groundTarget);
        else if (fruitTarget) collectFruit(*fruitTarget);
        else if (fightTarget) {
            if (m_duelTurn == DuelTurn::COMPANION) { // combate por turnos: pega uno y luego el otro, así ninguno se pasa la pelea huyendo del otro
                strike(*fightTarget);
                const HeldItem* held = leadHeld();
                const bool again = held && held->effect == HeldItem::Effect::QUICK_CLAW && chance(held->amount); // Garra rápida: vuelve a pegar antes de que responda
                m_duelTurn = again ? DuelTurn::COMPANION : DuelTurn::WILD;
                m_turnClock = 0.0f;
            }
        }
    }

    // Combate por turnos contra el salvaje al que ataca el acompañante: tras cada golpe suyo responde el salvaje (de cerca si es físico, de lejos si
    // es especial) con el mismo cálculo (tipos y estadísticas) contra la vida del acompañante. Si este cae, descansa un rato y se recupera.
    // Cura al compañero (aguas termales...). Uno debilitado (0 PS) no se cura con esto: solo reviviéndolo (objeto o centro pokémon).
    void healCompanion(float fraction) {
        OwnedPokemon* lead = storage.activeMut();
        if (!lead || storage.fainted(*lead)) return;
        m_healAcc += fraction * static_cast<float>(storage.maxHp(*lead));
        if (m_healAcc >= 1.0f) { const int whole = static_cast<int>(m_healAcc); m_healAcc -= static_cast<float>(whole); storage.heal(true, storage.activeIndex(), whole); }
    }
    bool companionDown() const { const OwnedPokemon* lead = storage.active(); return lead && storage.fainted(*lead); }
    float companionHpFraction() const { const OwnedPokemon* lead = storage.active(); return lead ? storage.hpFraction(*lead) : 1.0f; }

    void updateDuel(float dt, const OwnedPokemon* lead, const PokemonSpecies* species) {
        if (!lead) { m_engaged = nullptr; return; }
        OwnedPokemon* mine = storage.activeMut();
        if (storage.fainted(*mine)) { // debilitado: no se cura solo (hace falta revivirlo)
            if (m_engaged) { m_engaged->stopFight(); m_engaged = nullptr; }
            return;
        }
        if (!m_engaged || !species || companion.changing()) {
            m_duelTurn = DuelTurn::COMPANION;
            return;
        }
        CaptureTarget& foe = *m_engaged;
        const PokemonSpecies* attacker = m_data->speciesById(foe.speciesId());
        if (!attacker) return;
        const bool ranged = DamageRules::styleOf(*attacker) == DamageRules::Style::RANGED;
        const float keep = ranged ? CompanionRules::RANGED_RANGE * 0.7f : CompanionRules::ATTACK_RANGE * 0.7f;
        if (m_duelTurn != DuelTurn::WILD) { foe.fightToward(companion.center(), keep); return; } // espera su turno encarándolo
        m_turnClock += dt;
        foe.fightToward(companion.center(), keep);
        const float d2 = Geometry::distance2XZ(foe.body.position, companion.body.position);
        const float reach = ranged ? CompanionRules::RANGED_RANGE : CompanionRules::ATTACK_RANGE;
        const bool inReach = d2 <= reach * reach && (!ranged || !world.blocked(foe.center(), companion.center()));
        if (m_turnClock >= WILD_TURN_DELAY && inReach) {
            const DamageRules::Hit hit = DamageRules::compute(*m_data, *attacker, foe.level(), *species, lead->level, foe.hpFraction());
            if (hit.lands()) {
                strikes.push_back({ foe.center(), companion.center(), hit.typeId, hit.style == DamageRules::Style::RANGED, 0.0f });
                int damage = (std::max)(1, static_cast<int>(hit.fraction * WILD_DAMAGE_SCALE * static_cast<float>(storage.maxHp(*mine))));
                const HeldItem* held = storage.heldOf(*mine);
                if (held && held->effect == HeldItem::Effect::FOCUS_BAND && damage >= storage.hpOf(*mine) && storage.hpOf(*mine) > 1 && chance(held->amount)) {
                    damage = storage.hpOf(*mine) - 1; // Cinta focus: aguanta con 1 PS
                    showNotice(Notice::INFO, species->name + " aguantó con la Cinta focus");
                }
                storage.hurt(*mine, damage);
            }
            m_duelTurn = DuelTurn::COMPANION;
        } else if (m_turnClock >= WILD_TURN_TIMEOUT) {
            m_duelTurn = DuelTurn::COMPANION; // no llega a tiempo: pasa el turno
        }
        if (storage.fainted(*mine)) {
            foe.stopFight();
            m_engaged = nullptr;
            m_duelTurn = DuelTurn::COMPANION;
            showNotice(Notice::INFO, species->name + " está agotado");
        }
    }

    // En modo recolección el acompañante solo recoge un rato cada cierto tiempo; el resto sigue al jugador.
    void tickCollectWindow(float dt) {
        m_collectClock -= dt;
        if (m_collectClock > 0.0f) return;
        m_collecting = !m_collecting;
        m_collectClock = m_collecting ? COLLECT_WINDOW : RandomUtil::range(COLLECT_WAIT_MIN, COLLECT_WAIT_MAX);
    }

    // El salvaje más cercano al jugador (dentro del radio de búsqueda) al que el acompañante debe atacar según su modo: en captura
    // solo mientras le quede más vida que el límite; en combate, cualquiera.
    CaptureTarget* fightTargetFor(CompanionRules::Mode mode) {
        return nearestWild(Companion::SEARCH_RANGE, [&](const CaptureTarget& target) {
            if (mode == CompanionRules::Mode::CAPTURE && target.hpFraction() <= CompanionRules::CAPTURE_STOP_HP) return false;
            if (target.boss) return false; // el legendario invocado solo recibe los ataques del menú
            return hitOn(target).lands(); // inmune a sus tipos: no lo ataca
        });
    }

    // El salvaje cargado más cercano al jugador, dentro de 'range', en su misma capa (suelo o galería), con especie y que no sea el pescado
    // (ese es del jugador), que además cumpla 'accept'.
    template <typename Accept>
    CaptureTarget* nearestWild(float range, Accept accept) const {
        CaptureTarget* best = nullptr;
        float bestDistance = range * range;
        for (CaptureTarget* target : wild.loaded()) {
            if (!target->hittable() || target->speciesIndex() < 0 || wild.isHooked(target) || target->body.underground != player.body.underground || !accept(*target)) continue;
            const float d2 = Geometry::distance2XZ(target->body.position, player.body.position);
            if (d2 < bestDistance) {
                bestDistance = d2;
                best = target;
            }
        }
        return best;
    }

    // ¿Sigue siendo válido el salvaje con el que está peleando el acompañante?
    bool engagedValid(CompanionRules::Mode mode) const {
        for (CaptureTarget* target : wild.loaded()) {
            if (target != m_engaged) continue;
            if (!target->hittable() || wild.isHooked(target) || target->body.underground != player.body.underground) return false;
            if (target->alpha && Geometry::distance2XZ(target->body.position, player.body.position) > ALPHA_CALM * ALPHA_CALM) return false; // nos alejamos del alfa: el compañero deja de pelear y nos sigue; el alfa se queda en su zona
            return !(mode == CompanionRules::Mode::CAPTURE && target->hpFraction() <= CompanionRules::CAPTURE_STOP_HP);
        }
        return false; // descargado o capturado
    }

    // ¿Ve el jugador ese punto? No si hay terreno (montaña, loma, entrada de cueva) o un sólido de por medio.
    bool canSee(float x, float y, float z) const {
        const DirectX::XMFLOAT3 eye = { player.body.position.x, player.body.position.y + 1.5f, player.body.position.z };
        const float dx = x - eye.x, dy = y - eye.y, dz = z - eye.z;
        const int steps = (std::min)(40, (std::max)(2, static_cast<int>(std::sqrt(dx * dx + dz * dz) / 3.0f)));
        for (int i = 1; i < steps; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(steps);
            if (world.terrain.sample(eye.x + dx * t, eye.z + dz * t) > eye.y + dy * t + 0.3f) return false;
        }
        return !world.blocked(eye, { x, y, z });
    }

    // Lo que el líder del equipo le haría a un salvaje de un golpe (DamageRules); sin líder o sin datos, nada.
    DamageRules::Hit hitOn(const CaptureTarget& target) const {
        const OwnedPokemon* lead = storage.active();
        const PokemonSpecies* attacker = lead ? m_data->speciesById(lead->speciesId) : nullptr;
        const PokemonSpecies* defender = m_data->speciesById(target.speciesId());
        if (!attacker || !defender) return {};
        return DamageRules::compute(*m_data, *attacker, lead->level, *defender, target.level());
    }

    static bool chance(int percent) { return RandomUtil::range(0.0f, 100.0f) < static_cast<float>(percent); }
    const HeldItem* leadHeld() const { const OwnedPokemon* lead = storage.active(); return lead ? storage.heldOf(*lead) : nullptr; }

    // Repartir experiencia: los demás del equipo que lo llevan (y no están debilitados) se llevan un % de la experiencia del combate.
    void shareExperience(int xp) {
        for (int i = 0; i < static_cast<int>(storage.team().size()); ++i) {
            if (i == storage.activeIndex()) continue;
            const OwnedPokemon& member = storage.team()[i];
            const HeldItem* held = storage.heldOf(member);
            if (!held || held->effect != HeldItem::Effect::EXP_SHARE || storage.fainted(member)) continue;
            storage.addXp(i, (std::max)(1, xp * held->amount / 100), progress.levelCap());
        }
    }

    // Restos: el equipo que los lleva recupera PS poco a poco, también fuera de combate.
    void updateHeldItems(float dt) {
        if ((m_leftoversTimer -= dt) > 0.0f) return;
        m_leftoversTimer = LEFTOVERS_INTERVAL;
        for (int i = 0; i < static_cast<int>(storage.team().size()); ++i) {
            const OwnedPokemon& member = storage.team()[i];
            const HeldItem* held = storage.heldOf(member);
            if (held && held->effect == HeldItem::Effect::LEFTOVERS && !storage.fainted(member)) storage.heal(true, i, (std::max)(1, storage.maxHp(member) * held->amount / 100));
        }
    }

    void updateStrikes(float dt) {
        for (Strike& strike : strikes) strike.age += dt;
        strikes.erase(std::remove_if(strikes.begin(), strikes.end(), [](const Strike& s) { return s.age >= STRIKE_TIME; }), strikes.end());
    }

    // Un golpe del acompañante. Si derrota al salvaje, este gana experiencia (y puede subir de nivel o evolucionar).
    void strike(CaptureTarget& target) {
        const OwnedPokemon* lead = storage.active();
        const PokemonSpecies* attacker = lead ? m_data->speciesById(lead->speciesId) : nullptr;
        if (!attacker) return;

        const DamageRules::Hit hit = hitOn(target);
        if (!hit.lands()) return;
        strikes.push_back({ companion.center(), target.center(), hit.typeId, hit.style == DamageRules::Style::RANGED, 0.0f });
        const std::string name = attacker->name;
        float fraction = hit.fraction;
        if (const HeldItem* held = leadHeld()) {
            if (held->effect == HeldItem::Effect::RAZOR_CLAW && chance(held->amount)) { fraction *= CRITICAL_MULTIPLIER; showNotice(Notice::INFO, "¡Golpe crítico!"); }
            else if (held->effect == HeldItem::Effect::LIFE_ORB) {
                fraction *= 1.0f + static_cast<float>(held->amount) / 100.0f;
                if (OwnedPokemon* mine = storage.activeMut()) storage.hurt(*mine, (std::max)(1, storage.maxHp(*mine) / LIFE_ORB_RECOIL_DIVISOR)); // la Vidasfera cobra su precio
            }
        }
        target.addAttacker(storage.activeIndex());
        if (!target.damage((std::min)(fraction, DamageRules::MAX_HIT))) return;

        // Derrotado: la experiencia (fórmula única, ExperienceRules) se reparte entre quienes lo golpearon y siguen en pie.
        std::vector<int> winners;
        for (const int index : target.attackers) if (index >= 0 && index < static_cast<int>(storage.team().size()) && !storage.fainted(storage.team()[static_cast<size_t>(index)])) winners.push_back(index);
        if (std::find(winners.begin(), winners.end(), storage.activeIndex()) == winners.end()) winners.push_back(storage.activeIndex());
        float rarity = 1.0f;
        if (const PokemonSpecies* foe = m_data->speciesById(target.speciesId())) rarity = m_data->xpMultiplier(*foe);
        std::string text;
        int activeXp = 0;
        PokemonStorage::XpResult activeResult;
        for (const int index : winners) {
            const int xp = storage.team()[static_cast<size_t>(index)].level >= progress.levelCap() ? 0 : ExperienceRules::pokemonXp(target.level(), storage.team()[static_cast<size_t>(index)].level, static_cast<int>(winners.size()), rarity);
            const PokemonStorage::XpResult result = storage.addXp(index, xp, progress.levelCap());
            if (index == storage.activeIndex()) { activeXp = xp; activeResult = result; }
            if (result.evolved) Sound::emit(Sound::Sfx::EVOLVE, companion.center());
        }
        shareExperience(activeXp);
        if (m_duelTrainer >= 0) { // contra un entrenador, el jugador también gana experiencia
            const int mine = ExperienceRules::playerXp(target.level(), progress.level());
            if (progress.addXp(mine) > 0) text = "¡Nivel " + std::to_string(progress.level()) + "!  ";
        }
        if (activeXp > 0) text += name + "  +" + std::to_string(activeXp) + " PX";
        if (activeResult.levels > 0) text += "   ¡Nivel " + std::to_string(storage.active()->level) + "!";
        showNotice(Notice::REWARD, std::move(text));
    }

    // --- Interacción (cofres y recursos) ---
    // Lo interactuable más cercano de la lista que esté al alcance del jugador: devuelve su índice y deja la distancia² en best.
    template <typename Entity, typename Usable>
    int nearestIn(const std::vector<Entity>& list, Usable usable, float& best) const {
        int index = -1;
        for (size_t i = 0; i < list.size(); ++i) {
            if (!usable(list[i]) || list[i].body.underground != player.body.underground) continue; // bajo tierra y en la superficie no se alcanzan
            const float d2 = Geometry::distance2XZ(list[i].body.position, player.body.position);
            if (d2 <= list[i].reach() * list[i].reach() && d2 < best) {
                best = d2;
                index = static_cast<int>(i);
            }
        }
        return index;
    }

    // ¿Puede el jugador trabajar este nodo ahora? Regar una planta o extraer exigen su herramienta (nivel mínimo);
    // recoger una planta crecida no exige nada.
    // Los árboles solo se tocan en la granja (los del mundo principal no admiten ninguna interacción), y solo los sembrados en sus parcelas; el frutal
    // crecido no se tala (quien no es el jugador tampoco le recoge la fruta).
    // Habilidad con la que se trabaja el nodo ahora: una planta o árbol que aún crece se RIEGA (no se tala), sea lo que sea; después, la suya.
    static bool isTreeNode(const ResourceNode& node) { return ResourceStyle::isTree(ResourceStyle::look(node.typeId()).shape); }
    static bool watering(const ResourceNode& node) { return node.plant() && node.growing(); }
    static int skillFor(const ResourceNode& node, const ResourceNodeType& type) { return watering(node) ? FarmWork::SKILL_WATER : type.skillId; }
    // ¿Se trabaja con herramienta/habilidad? (regar, extraer o talar) o a mano (recoger una planta crecida).
    static bool usesSkill(const ResourceNode& node) { return node.growing() || !node.plant() || isTreeNode(node); }

    static bool treeWorkable(const ResourceNode& node, bool byPlayer) {
        if (!ResourceStyle::isTree(ResourceStyle::look(node.typeId()).shape)) return true;
        return node.plot() && (byPlayer || !node.fruitTree());
    }

    const std::string& treeFruitName(int treeType) const { return treeType == PALM_TYPE ? COCONUT_NAME : treeType == BANANA_TYPE ? BANANA_NAME : treeType == APPLE_TYPE ? APPLE_NAME : CHERRY_NAME; }

    // Recoge la fruta madura directamente del árbol (solo existe en la granja).
    void collectTreeFruit(ResourceNode& tree) {
        if (!tree.takeFruit()) return;
        const int amount = tree.typeId() == PALM_TYPE ? RandomUtil::integer(2, 4) : RandomUtil::integer(4, 8);
        const std::string& name = treeFruitName(tree.typeId());
        for (const Material& material : m_data->materials) {
            if (material.name != name) continue;
            if (const Item* item = m_data->materialItem(material.id)) giveReward(item->id, amount);
            break;
        }
        Sound::emit(Sound::Sfx::PICK, tree.body.position);
        gainXp(Xp::GATHER);
    }

    bool playerCanWork(const ResourceNode& node) const {
        const ResourceNodeType& type = m_data->nodes[node.typeIndex()];
        if (watering(node) && isTreeNode(node)) return true; // regar un brote no exige nivel
        return (node.plant() && !node.growing() && !isTreeNode(node)) || inventory.skillLevel(skillFor(node, type)) >= type.level;
    }

    // El aviso de capturar al debilitado dura WEAK_PROMPT_TIME desde que aparece; con otro debilitado vuelve a empezar.
    void updateWeakTimer(float dt) {
        const CaptureTarget* now = weakenedTarget();
        if (now != m_weakSeen) { m_weakSeen = now; m_weakAge = 0.0f; m_weakExpired = false; }
        else if (now && !now->boss && (m_weakAge += dt) >= CompanionRules::WEAK_PROMPT_TIME) m_weakExpired = true;
    }

    // Los huevos de la incubadora avanzan solos; al terminar nace el pokémon (al equipo o, si no cabe, al PC).
    void updateEggs(float dt) {
        syncIncubator();
        updateConstruction(dt);
        for (const int rarity : incubator.update(dt)) hatchEgg(rarity);
    }
    void hatchEgg(int rarity) {
        const PokemonSpecies* species = EggRules::hatch(*m_data, rarity);
        if (!species) return;
        OwnedPokemon owned;
        owned.speciesId = species->id;
        owned.level = 1;
        owned.ballId = -1;
        owned.shiny = RandomUtil::roll(PokemonRules::STARTER_SHINY_CHANCE);
        owned.ivCaps = IvRules::rollCaps();
        owned.nature = m_data->randomNatureId();
        bool sentToPc = false;
        const bool stored = storage.add(owned, sentToPc);
        storage.dexProgress.captured(species->id, owned.shiny, 1);
        showNotice(Notice::INFO, "¡Ha eclosionado un huevo! " + std::string(owned.shiny ? "* " : "") + species->name + (!stored ? " (sin espacio)" : sentToPc ? " (enviado al PC)" : ""));
    }
    // Mete en la incubadora el huevo elegido (el que lleva el jugador).
    void insertEgg() {
        const std::vector<const Item*> eggs = EggRules::owned(*m_data, inventory);
        if (eggs.empty()) { showNotice(Notice::INFO, "No llevas ningún huevo para meter en la incubadora"); return; }
        if (incubator.freeSlot() < 0) { showNotice(Notice::INFO, "La incubadora está llena: espera a que eclosione algún huevo"); return; }
        const int n = static_cast<int>(eggs.size());
        const Item* egg = eggs[static_cast<size_t>(((incubator.selected % n) + n) % n)];
        if (!inventory.take(egg->id, 1) || !incubator.insert(*egg)) return;
        char text[160];
        std::snprintf(text, sizeof(text), "%s en la incubadora: eclosionará en %.0f s", egg->name.c_str(), incubator.duration(egg->typeId));
        showNotice(Notice::INFO, text);
    }
    // La incubadora existe donde la base tenga construida la estación de tipo INCUBATOR.
    void syncIncubator() {
        incubator.built = false;
        for (const Base::Station& st : home.stations) {
            const StationType* t = st.built ? m_data->station(st.typeId) : nullptr;
            if (t && st.working() && t->role == StationType::Role::INCUBATOR) { incubator.built = true; incubator.position = st.position; incubator.yaw = st.yaw; break; }
        }
    }

    bool nearIncubator() const {
        if (!incubator.built) return false;
        if (inFarm() || battle) return false;
        const float lx = incubator.position.x - player.body.position.x, lz = incubator.position.z - player.body.position.z;
        return lx * lx + lz * lz <= EggIncubator::REACH * EggIncubator::REACH;
    }

    void updateInteraction() {
        float best = 1.0e9f;
        m_interaction = {};
        m_missingSkill = -1;
        m_weak = m_weakExpired ? nullptr : weakenedTarget();
        if (const int i = nearestIn(chests.entities, [](const Chest& c) { return c.closed(); }, best); i >= 0) m_interaction = { Interaction::CHEST, i };
        if (const int i = nearestIn(groundItems.entities, [](const GroundItem& g) { return g.available(); }, best); i >= 0) m_interaction = { Interaction::GROUND, i };
        if (const int i = nearestIn(fruits, [](const Fruit& f) { return f.available(); }, best); i >= 0) m_interaction = { Interaction::FRUIT, i };
        if (needsStarter() && starterMachine.open) { // máquina de iniciales: se usa acercándose a ella (la elección se hace en su pantalla)
            const float cx = StarterMachine::POSITION.x - player.body.position.x, cz = StarterMachine::POSITION.z - player.body.position.z, reachMachine = starterMachine.deckRadius() + 1.3f;
            if (cx * cx + cz * cz <= reachMachine * reachMachine && cx * cx + cz * cz < best) { best = cx * cx + cz * cz; m_interaction = { Interaction::STARTER, -1 }; }
        }
        if (!inFarm() && !battle) { // estatua de los legendarios del inicio
            const float lx = LegendFight::STATUE.x - player.body.position.x, lz = LegendFight::STATUE.z - player.body.position.z, d2 = lx * lx + lz * lz;
            if (d2 <= LegendFight::STATUE_REACH * LegendFight::STATUE_REACH && d2 < best) { best = d2; m_interaction = { Interaction::STATUE, 0 }; }
        }
        if (nearIncubator()) { // incubadora de huevos del inicio
            const float ex = incubator.position.x - player.body.position.x, ez = incubator.position.z - player.body.position.z, d2 = ex * ex + ez * ez;
            if (d2 < best) { best = d2; m_interaction = { Interaction::EGGS, 0 }; }
        }
        const float mx = machine.body.position.x - player.body.position.x, mz = machine.body.position.z - player.body.position.z;
        if (const float d2 = mx * mx + mz * mz; d2 <= machine.reach() * machine.reach() && d2 < best) {
            best = d2;
            m_interaction = { Interaction::MACHINE, 0 };
        }
        if (inFarm()) { // el tablón de encargos
            const float bx = boardPos.x - player.body.position.x, bz = boardPos.z - player.body.position.z;
            if (const float d2 = bx * bx + bz * bz; d2 <= 3.2f * 3.2f && d2 < best) { best = d2; m_interaction = { Interaction::BOARD, 0 }; }
        }
        if (inFarm()) { // el PC de dentro de la base
            const float bx = baseMachine.body.position.x - player.body.position.x, bz = baseMachine.body.position.z - player.body.position.z;
            if (const float d2 = bx * bx + bz * bz; d2 <= baseMachine.reach() * baseMachine.reach() && d2 < best) { best = d2; m_interaction = { Interaction::MACHINE, 1 }; }
        }
        {   // portal: el del inicio fuera de la granja y el de la granja dentro
            const Portal& portal = inFarm() ? farmGate : gate;
            const float gx = portal.body.position.x - player.body.position.x, gz = portal.body.position.z - player.body.position.z;
            if (const float d2 = gx * gx + gz * gz; d2 <= portal.reach() * portal.reach() && d2 < best) {
                best = d2;
                m_interaction = { Interaction::PORTAL, 0 };
            }
        }
        if (inFarm()) { // estación de la base (solo en el hogar)
            const DirectX::XMFLOAT3 st = stationPos();
            const float sx = st.x - player.body.position.x, sz = st.z - player.body.position.z;
            const float stationReach = m_data->setting("base.station_reach", 2.6f);
            if (const float d2 = sx * sx + sz * sz; d2 <= stationReach * stationReach && d2 < best) {
                best = d2;
                m_interaction = { Interaction::STATION, 0 };
            }
        }
        const float ox = oak.body.position.x - player.body.position.x, oz = oak.body.position.z - player.body.position.z;
        if (const float d2 = ox * ox + oz * oz; d2 <= oak.reach() * oak.reach() && d2 < best) {
            best = d2;
            m_interaction = { Interaction::PROFESSOR, 0 };
        }
        for (int i = 0; i < static_cast<int>(trainers.size()); ++i) {
            if (trainers[i].busy || battle) continue;
            const float tx = trainers[i].body.position.x - player.body.position.x, tz = trainers[i].body.position.z - player.body.position.z, d2 = tx * tx + tz * tz;
            if (d2 <= trainers[i].reach() * trainers[i].reach() && d2 < best) { best = d2; m_interaction = { Interaction::TRAINER, i }; }
        }
        // Fuera de la base no se usa ninguna herramienta (hacha, pico, regadera): solo se recoge a mano lo que ya está crecido.
        if (const int i = nearestIn(nodes, [this](const ResourceNode& n) { return n.canWork(true) && treeWorkable(n, true) && (inFarm() || !usesSkill(n)); }, best); i >= 0) {
            const ResourceNode& node = nodes[i];
            if (playerCanWork(node)) m_interaction = { Interaction::NODE, i };
            else {
                const ResourceNodeType& type = m_data->nodes[node.typeIndex()];
                m_missingSkill = skillFor(node, type); // sin herramienta de ese nivel: solo un pokémon que llegue al nivel puede trabajarlo
                m_missingLevel = type.level;
                m_missingPos = nodeAnchor(node);
            }
        }
        std::map<int, bool> hasSeeds; // por tipo de estación: ¿hay semillas que sembrar en ella?
        bool anySeeds = false;
        for (const StationType& type : m_data->stations) if (type.plants()) { hasSeeds[type.id] = !availableSeeds(type.id).empty(); anySeeds = anySeeds || hasSeeds[type.id]; }
        if (!anySeeds) m_seedCrop = -1;
        for (int i = 0; i < static_cast<int>(plots.size()); ++i) { // hueco vacío con semillas de su clase (se siembra lo que se elija) o con planta designada (se puede quitar)
            const Crops::Plot& plot = plots[static_cast<size_t>(i)];
            if (!plot.built || plot.ore || !nodes[static_cast<size_t>(plot.node)].gone() || !(hasSeeds[plot.type] || plot.plan >= 0)) continue;
            const StationType* type = stationOf(plot);
            const float reach = type ? type->reach : 1.9f;
            const float dx = plot.position.x - player.body.position.x, dz = plot.position.z - player.body.position.z, d2 = dx * dx + dz * dz;
            if (d2 <= reach * reach && d2 < best) { best = d2; m_interaction = { Interaction::PLOT, i }; }
        }
        if (inFarm() && m_interaction.kind == Interaction::NONE) { // mesa de trabajo: solo si no hay nada más que hacer a su lado (sembrar, picar, hablar...)
            float nearest = 1.0e9f;
            for (int i = 0; i < static_cast<int>(home.stations.size()); ++i) {
                const Base::Station& st = home.stations[static_cast<size_t>(i)];
                const StationType* type = m_data->station(st.typeId);
                if (!st.built || !type || type->role == StationType::Role::INCUBATOR) continue;
                const float dx = st.position.x - player.body.position.x, dz = st.position.z - player.body.position.z, d2 = dx * dx + dz * dz, reach = type->size * 0.5f + 1.3f;
                if (d2 <= reach * reach && d2 < nearest) { nearest = d2; m_interaction = { Interaction::WORKTABLE, i }; }
            }
        }
        if (m_weak) m_interaction = { Interaction::WEAKENED, 0 }; // capturar al debilitado tiene prioridad
    }

    public:
    // Material de las semillas de una planta (id de nodo, tabla plantable) y esas semillas como objeto del inventario.
    const Material* seedMaterial(int nodeId) const {
        const Plantable* plant = m_data->plantable(nodeId);
        if (!plant) return nullptr;
        int materialId = plant->seedMaterialId;
        if (materialId < 0) for (const ResourceNodeType& type : m_data->nodes) if (type.id == nodeId) materialId = type.materialId; // se siembra el propio producto
        for (const Material& material : m_data->materials) if (material.id == materialId) return &material;
        return nullptr;
    }
    const Item* seedItem(int nodeId) const {
        const Material* material = seedMaterial(nodeId);
        return material ? m_data->materialItem(material->id) : nullptr;
    }

    // Segundos que tarda en crecer una planta: los de la tabla plantable si los tiene; si no, los del nodo.
    static float growSecondsOf(const Plantable& plant, const ResourceNodeType& type) { return plant.growSeconds > 0 ? static_cast<float>(plant.growSeconds) : static_cast<float>(type.growSeconds); }

    // Plantas (ids de nodo) de las que el jugador tiene semillas y que se siembran en ese tipo de estación.
    // Nivel de la estación a la que pertenece un hueco (los árboles que se pueden plantar dependen de él).
    int plotLevel(const Crops::Plot& plot) const { return plot.station >= 0 && plot.station < static_cast<int>(home.stations.size()) ? home.stations[static_cast<size_t>(plot.station)].level : 1; }
    std::vector<int> availableSeeds(int stationTypeId, int stationLevel = 1000) const {
        std::vector<int> crops;
        for (const Plantable& plant : m_data->plantables) {
            if (plant.stationTypeId != stationTypeId || plant.minLevel > stationLevel) continue;
            const Item* seeds = seedItem(plant.nodeId);
            if (seeds && inventory.count(seeds->id) > 0 && Crops::typeIndexOf(*m_data, plant.nodeId) >= 0) crops.push_back(plant.nodeId);
        }
        return crops;
    }

    // Semillas que el jugador puede sembrar (para la pantalla de elección).
    struct SeedChoice { int crop; const Item* item; std::string name; int count; }; // crop = id del nodo (tabla plantable)
    std::vector<SeedChoice> seedChoices() const {
        std::vector<SeedChoice> choices;
        const bool valid = m_pendingPlot >= 0 && m_pendingPlot < static_cast<int>(plots.size());
        if (!valid) return choices;
        for (const int crop : availableSeeds(plots[static_cast<size_t>(m_pendingPlot)].type, plotLevel(plots[static_cast<size_t>(m_pendingPlot)]))) {
            const Item* item = seedItem(crop);
            choices.push_back({ crop, item, item->name, inventory.count(item->id) });
        }
        if (plots[static_cast<size_t>(m_pendingPlot)].plan >= 0) choices.push_back({ -1, nullptr, "Quitar designación", 0 });
        return choices;
    }

    // Siembra en el hueco pendiente las semillas elegidas en la pantalla de elección.
    void plantSeed(int crop) {
        if (m_pendingPlot >= 0 && m_pendingPlot < static_cast<int>(plots.size())) {
            if (crop < 0) plots[static_cast<size_t>(m_pendingPlot)].plan = -1; // "quitar designación"
            else { m_seedCrop = crop; sow(m_pendingPlot); }
        }
        m_pendingPlot = -1;
    }

    private:
    void sow(int plotIndex, bool byPlayer = true) {
        Crops::Plot& plot = plots[static_cast<size_t>(plotIndex)];
        const std::vector<int> seeds = availableSeeds(plot.type, plotLevel(plot));
        if (std::find(seeds.begin(), seeds.end(), m_seedCrop) == seeds.end()) return;
        ResourceNode& node = nodes[static_cast<size_t>(plot.node)];
        const Item* item = seedItem(m_seedCrop);
        if (!node.gone()) return;
        const int typeIndex = Crops::typeIndexOf(*m_data, m_seedCrop);
        const Plantable* plant = m_data->plantable(m_seedCrop);
        if (typeIndex < 0 || !plant) return;
        const ResourceNodeType& type = m_data->nodes[static_cast<size_t>(typeIndex)];
        inventory.add(item->id, -1);
        node.sow(typeIndex, type.id, type.hits, growSecondsOf(*plant, type), RandomUtil::range(0.0f, 6.2831853f), plant->fruit);
        if (byPlayer) { plot.plan = m_seedCrop; player.act(PlayerAction::PICK); } // lo que siembra el jugador queda designado: los recolectores lo vuelven a sembrar
        Sound::emit(Sound::Sfx::PICK, node.body.position);
    }

    // En modo captura, el salvaje más cercano que el acompañante ha dejado debilitado (con la vida en o bajo CAPTURE_STOP_HP) y que se
    // puede capturar ya: aparece la ayuda de interacción "Capturar" sobre él (nunca en los pokémon de un entrenador).
    const CaptureTarget* weakenedTarget() const {
        if (legend.active && legend.surrendered) { // el legendario derrotado se captura con la misma captura rápida, y el aviso no caduca
            const CaptureTarget* boss = wild.foe();
            return boss && boss->boss && wild.foeActive() && Geometry::within(boss->body.position, player.body.position, LegendFight::END_DISTANCE) ? boss : nullptr;
        }
        if (storage.mode != CompanionRules::Mode::CAPTURE || !storage.active() || fishing.active() || m_aiming) return nullptr;
        return nearestWild(CompanionRules::WEAK_REACH, [&](const CaptureTarget& target) { return !isTrainerFoe(&target) && target.hpFraction() <= CompanionRules::CAPTURE_STOP_HP; }); // el pokémon de un entrenador no se captura
    }

    void interact() {
        m_interaction = validInteraction();
        const DirectX::XMFLOAT3 focus = interactionAnchor();
        const bool worked = m_interaction.kind == Interaction::CHEST || m_interaction.kind == Interaction::GROUND || m_interaction.kind == Interaction::FRUIT || m_interaction.kind == Interaction::NODE || m_interaction.kind == Interaction::PLOT;
        struct FaceOnExit { Player& p; float x, z; bool on; ~FaceOnExit() { if (on) p.faceTarget(x, z); } } faceOnExit{ player, focus.x, focus.z, worked };
        if (m_interaction.kind == Interaction::WEAKENED && m_weak) {
            captureDirect(*m_weak);
            return;
        }
        if (m_interaction.kind == Interaction::CHEST) {
            player.act(PlayerAction::OPEN);
            openChest(chests.entities[m_interaction.index]);
        } else if (m_interaction.kind == Interaction::GROUND) {
            player.act(PlayerAction::PICK);
            collect(groundItems.entities[m_interaction.index]);
        } else if (m_interaction.kind == Interaction::FRUIT) {
            player.act(PlayerAction::PICK);
            collectFruit(fruits[m_interaction.index]);
        } else if (m_interaction.kind == Interaction::STARTER) {
            if (!starterMachine.talked) showNotice(Notice::INFO, std::string(Professor::NAME) + ": Antes de usar la máquina, ¡habla conmigo!");
            else if (!starterMachine.balls.empty()) { starterPicking = true; starterRequested = true; } // se abre la pantalla con los iniciales que quedan
            else showNotice(Notice::INFO, "La máquina no tiene iniciales");
        } else if (m_interaction.kind == Interaction::EGGS) {
            insertEgg();
        } else if (m_interaction.kind == Interaction::STATUE) {
            if (legend.active) showNotice(Notice::INFO, "Ya hay un legendario invocado");
            else startLegend();
        } else if (m_interaction.kind == Interaction::MACHINE) researchRequested = true;
        else if (m_interaction.kind == Interaction::BOARD) { m_boardOpen = true; shopRequested = true; if (orders.empty()) refillOrders(); }
        else if (m_interaction.kind == Interaction::STATION) { baseFocus = -1; baseRequested = true; }
        else if (m_interaction.kind == Interaction::WORKTABLE) { baseFocus = m_interaction.index; baseRequested = true; }
        else if (m_interaction.kind == Interaction::PORTAL) startWarp(inFarm() ? WARP_HOME : WARP_FARM);
        else if (m_interaction.kind == Interaction::PROFESSOR) {
            if (needsStarter()) { starterMachine.talkToOak(); starterPicking = false; starterRequested = true; }
            else showNotice(Notice::INFO, std::string(Professor::NAME) + ": ¡Cuida bien de tu compañero, " + playerName + "!");
        }
        else if (m_interaction.kind == Interaction::TRAINER) {
            if (trainers[m_interaction.index].style == Trainer::Style::SHOP || trainers[m_interaction.index].style == Trainer::Style::SEEDS) { m_boardOpen = false; m_shopSeeds = trainers[m_interaction.index].style == Trainer::Style::SEEDS; shopRequested = true; }
            else if (trainers[m_interaction.index].style == Trainer::Style::NURSE) { storage.healAll(); showNotice(Notice::INFO, trainers[m_interaction.index].name + ": ¡Tus pokémon están como nuevos!"); }
            else startDuel(m_interaction.index);
        }
        else if (m_interaction.kind == Interaction::PLOT) {
            const std::vector<int> seeds = availableSeeds(plots[m_interaction.index].type, plotLevel(plots[m_interaction.index]));
            if (plots[m_interaction.index].plan < 0 && seeds.size() == 1) { m_seedCrop = seeds.front(); sow(m_interaction.index); }
            else if (plots[m_interaction.index].plan >= 0 || seeds.size() > 1) { m_pendingPlot = m_interaction.index; seedRequested = true; } // varias semillas: la interfaz deja elegir
        }
        else if (m_interaction.kind == Interaction::NODE) {
            ResourceNode& node = nodes[m_interaction.index];
            if (node.fruitTree() && !node.growing()) { // frutal crecido: se recoge la fruta directamente del árbol
                player.act(PlayerAction::PICK);
                collectTreeFruit(node);
                return;
            }
            const ResourceNodeType& type = m_data->nodes[node.typeIndex()];
            const bool tool = usesSkill(node);
            const Skill* skill = tool ? m_data->skill(skillFor(node, type)) : nullptr;
            player.act(skill ? PlayerActions::parse(skill->animation) : PlayerAction::PICK); // la animación de su herramienta; recoger una planta: agacharse
            workNode(node, true, tool ? inventory.skillSpeed(skillFor(node, type)) : 1.0f);
        }
    }

    // Suma 'quantity' unidades de un objeto al inventario y lo anuncia.
    void giveReward(int itemId, int quantity) {
        if (!inventory.add(itemId, quantity)) return;
        if (m_quiet) { m_summary[itemId] += quantity; return; } // simulando la ausencia: un solo aviso al final
        const Item* item = m_data->item(itemId);
        std::string text = std::to_string(quantity) + "x " + (item ? m_data->itemName(*item) : std::string("?"));
        showNotice(Notice::REWARD, std::move(text));
    }

    // Entrega una entrada de recompensa: unidades de un objeto o material al inventario.
    void giveEntry(const RewardEntry& entry) {
        if (const Item* item = m_data->rewardItem(entry)) giveReward(item->id, RewardRules::quantity(entry));
        else if (entry.kind == RewardEntry::Kind::XP) gainXp(RewardRules::quantity(entry));
    }

    // Abre el cofre: una recompensa al azar de su grupo, directa al inventario.
    void openChest(Chest& chest) {
        const RewardEntry* reward = RewardRules::pick(*m_data, m_data->chests[chest.typeIndex()].rewardId);
        chest.open();
        Sound::emit(Sound::Sfx::CHEST_OPEN, chest.body.position);
        if (reward) giveEntry(*reward);
        gainXp(Xp::CHEST);
    }

    // Un paso de trabajo en el nodo (riego o golpe); al agotarlo da su material.
    // Sonido de trabajar un nodo: depende de lo que es (roca: picar; árbol: talar; planta: recoger), no de quién lo trabaja.
    static void nodeSound(const ResourceNode& node, bool watered = false) {
        using Shape = ResourceStyle::Shape;
        const Shape shape = ResourceStyle::look(node.typeId()).shape;
        const Sound::Sfx sfx = watered ? Sound::Sfx::WATER : shape == Shape::ROCK ? Sound::Sfx::MINE : ResourceStyle::isTree(shape) ? Sound::Sfx::CHOP : Sound::Sfx::PICK;
        Sound::emit(sfx, node.body.position);
    }

    void workNode(ResourceNode& node, bool byPlayer, float speed = 1.0f) {
        const bool watering = node.plant() && node.growing(); // regar suena a agua, no a talar
        if (!node.work(byPlayer, speed)) return;
        nodeSound(node, watering);
        if (!byPlayer && !node.plant() && node.hits() > 0) m_taskNode = static_cast<int>(&node - nodes.data()); // el pokémon ya empezó: lo termina
        if (!node.takeHarvest()) return;
        if (!byPlayer && m_taskNode == static_cast<int>(&node - nodes.data())) { // terminó: descansa antes de ir a por otra cosa
            m_taskNode = -1;
            m_collecting = false;
            m_collectClock = RandomUtil::range(COLLECT_WAIT_MIN, COLLECT_WAIT_MAX);
        }
        const ResourceNodeType& type = m_data->nodes[node.typeIndex()];
        if (const Item* item = m_data->materialItem(type.materialId)) giveReward(item->id, BaseRules::scaled(RandomUtil::integer(type.minYield, type.maxYield), yieldFactor(node))); // la mejora de la estación aumenta la cosecha
        // Las plantas ya no devuelven semillas al cosecharse: se compran en la tienda de semillas de la base.
        gainXp(Xp::GATHER);
    }

    // --- Frutos: cocos de palmera, plátanos del árbol de jungla y cerezas del cerezo ---
    static constexpr int   MAX_FRUITS = 20, MAX_PER_KIND = 5; // como mucho en el suelo a la vez (en total y de cada clase: así los cocos no tapan a los plátanos)
    static constexpr float FRUIT_DROP_MIN = 7.0f, FRUIT_DROP_MAX = 16.0f; // segundos entre caídas
    static constexpr float FRUIT_RANGE = 55.0f;      // solo caen en árboles cercanos al jugador
    static constexpr int   PALM_TYPE = 10, BANANA_TYPE = 29, CHERRY_TYPE = 11, APPLE_TYPE = 28;

    inline static const std::string COCONUT_NAME = "Coco", HALF_COCONUT_NAME = "Mitad de coco", BANANA_NAME = "Plátano", BANANAS_NAME = "Plátanos", BUNCH_NAME = "Racimo de plátanos", CHERRY_NAME = "Cereza", APPLE_NAME = "Manzana";
    static const std::string& fruitName(const Fruit& fruit) {
        if (fruit.half()) return HALF_COCONUT_NAME; // el coco partido es otro objeto (material "Mitad de coco")
        if (fruit.bunch()) return fruit.bananaCount() >= Fruit::BUNCH_SIZE ? BUNCH_NAME : fruit.bananaCount() > 1 ? BANANAS_NAME : BANANA_NAME; // el racimo entero es un objeto; si le faltan, se cogen sueltos
        return fruit.kind() == Fruit::Kind::COCONUT ? COCONUT_NAME : fruit.kind() == Fruit::Kind::CHERRY ? CHERRY_NAME : fruit.kind() == Fruit::Kind::APPLE ? APPLE_NAME : BANANA_NAME;
    }
    static bool fruitKind(int treeType, Fruit::Kind& kind) {
        if (treeType == PALM_TYPE) kind = Fruit::Kind::COCONUT;
        else if (treeType == BANANA_TYPE) kind = Fruit::Kind::BANANA;
        else if (treeType == CHERRY_TYPE) kind = Fruit::Kind::CHERRY;
        else return false;
        return true;
    }

    const Item* fruitItem(const Fruit& fruit) const {
        const std::string& name = fruit.bunch() ? (fruit.bananaCount() >= Fruit::BUNCH_SIZE ? BUNCH_NAME : BANANA_NAME) : fruitName(fruit);
        for (const Material& material : m_data->materials) {
            if (material.name == name) return m_data->materialItem(material.id);
        }
        return nullptr;
    }

    // El jugador o su pokémon cogen un fruto: va al inventario.
    void collectFruit(Fruit& fruit) {
        if (!fruit.available()) return;
        const int amount = fruit.bunch() && fruit.bananaCount() < Fruit::BUNCH_SIZE ? fruit.bananaCount() : 1; // un racimo entero es un objeto; a medias, tantos plátanos como queden
        if (const Item* item = fruitItem(fruit)) giveReward(item->id, amount);
        gainXp(Xp::PICK_UP);
        fruit.take();
        Sound::emit(Sound::Sfx::PICK, fruit.body.position); // el sonido es del fruto: el mismo para quien lo coja
    }

    static constexpr float COCONUT_BREAK_CHANCE = 12.0f; // % de cocos que se parten al caer del árbol

    // El coco entero se parte en sus dos mitades (cada una un cuerpo físico distinto que sale despedido en sentido contrario).
    // 'eaten': un pokémon se las come, así que se encogen despacio, una tras otra.
    void breakCoconut(Fruit& whole, bool eaten) {
        const DirectX::XMFLOAT3 at = whole.body.position, carried = whole.body.velocity; // copias: añadir frutos invalida 'whole'
        const float angle = RandomUtil::range(0.0f, 6.2831853f), push = eaten ? 0.25f : RandomUtil::range(0.9f, 1.6f), lift = eaten ? 0.8f : RandomUtil::range(1.4f, 2.2f);
        whole.consume();
        Sound::emit(Sound::Sfx::COCONUT_BREAK, at);
        for (int i = 0; i < 2; ++i) {
            const float side = i == 0 ? 1.0f : -1.0f;
            fruits.emplace_back(Fruit::Kind::COCONUT, ++m_fruitId, DirectX::XMFLOAT3{ at.x, at.y + 0.04f, at.z },
                                std::sin(angle) * push * side + carried.x * 0.3f, std::cos(angle) * push * side + carried.z * 0.3f,
                                i == 0 ? Fruit::Part::HALF_A : Fruit::Part::HALF_B, lift);
            if (eaten) fruits.back().take(1.4f + 0.6f * static_cast<float>(i), 0.5f + 0.4f * static_cast<float>(i));
        }
    }

    static constexpr float BANANA_DETACH_CHANCE = 30.0f; // % de plátanos que se sueltan del racimo al caer del árbol

    // Un plátano se separa del racimo y queda como pieza física suelta ('eaten': se lo come un pokémon, así que se encoge despacio).
    // OJO: añade frutos al vector, así que 'bunch' no vale después.
    void detachBanana(Fruit& bunch, int variant, bool eaten) {
        const DirectX::XMFLOAT3 at = bunch.body.position, carried = bunch.body.velocity;
        const float angle = RandomUtil::range(0.0f, 6.2831853f), push = eaten ? 0.0f : RandomUtil::range(0.5f, 1.4f), lift = eaten ? 0.5f : RandomUtil::range(1.0f, 2.0f);
        if (bunch.bananaCount() == 0) bunch.take(eaten ? 0.6f : 0.0f);
        fruits.emplace_back(Fruit::Kind::BANANA, ++m_fruitId, DirectX::XMFLOAT3{ at.x, at.y + 0.05f, at.z },
                            std::sin(angle) * push + carried.x * 0.3f, std::cos(angle) * push + carried.z * 0.3f, Fruit::Part::PIECE, lift, variant);
        if (eaten) fruits.back().take(1.4f, 0.2f);
    }

    // Un pokémon come un plátano del racimo: se quita uno solo; cuando no queda ninguno, el racimo desaparece.
    void eatBanana(Fruit& bunch) {
        if (bunch.bananaCount() == 0) { bunch.take(); return; }
        const int variant = bunch.removeBanana(RandomUtil::integer(0, bunch.bananaCount() - 1));
        detachBanana(bunch, variant, true);
    }

    // El racimo acaba de caer del árbol: cada plátano tiene su probabilidad de soltarse (unos racimos pierden más que otros).
    void shedBananas(int bunchId) {
        for (size_t i = 0; i < fruits.size(); ++i) {
            if (fruits[i].id() != bunchId) continue;
            std::vector<int> lost;
            for (int b = 0; b < Fruit::BUNCH_SIZE; ++b) if (fruits[i].hasBanana(b) && RandomUtil::roll(BANANA_DETACH_CHANCE)) lost.push_back(b);
            for (const int b : lost) {
                fruits[i].removeBanana(bananaRank(fruits[i], b));
                detachBanana(fruits[i], b, false); // puede invalidar fruits[i]: se vuelve a tomar en cada vuelta
                for (size_t j = 0; j < fruits.size(); ++j) if (fruits[j].id() == bunchId) { i = j; break; }
            }
            return;
        }
    }
    static int bananaRank(const Fruit& bunch, int variant) { int n = 0; for (int i = 0; i < variant; ++i) n += bunch.hasBanana(i) ? 1 : 0; return n; }

    // Un salvaje se come el fruto: suena como cogerlo y, además, como comerlo (cosas del fruto, no del pokémon).
    // Un coco entero primero se parte; las mitades desaparecen mientras se lo come.
    // OJO: puede añadir frutos al vector, así que 'fruit' no vale tras llamarla.
    void eatFruit(Fruit& fruit) {
        const DirectX::XMFLOAT3 at = fruit.body.position;
        if (fruit.kind() == Fruit::Kind::COCONUT && !fruit.half()) breakCoconut(fruit, true);
        else if (fruit.bunch()) eatBanana(fruit);
        else fruit.take();
        Sound::emit(Sound::Sfx::PICK, at);
        Sound::emit(Sound::Sfx::EAT, at);
    }

    // De vez en cuando cae un fruto de un árbol maduro cercano (si no hay ya demasiados en el suelo) y rueda con su inercia.
    void updateFruits(float dt) {
        std::vector<int> cracking, shedding; // cocos que acaban de caer y se rompen / racimos que pierden plátanos (tras el bucle: añaden frutos)
        for (size_t i = 0; i < fruits.size(); ++i) {
            Fruit& fruit = fruits[i];
            world.step(fruit.body, dt);
            fruit.update(dt);
            if (const float landing = fruit.takeLanding(); landing > 0.0f) {
                if (fruit.breaksOnLanding()) cracking.push_back(fruit.id());
                else if (fruit.shedsOnLanding()) { shedding.push_back(fruit.id()); fruit.landed(); Sound::emit(Sound::Sfx::FRUIT_DROP, fruit.body.position, landing); }
                else Sound::emit(Sound::Sfx::FRUIT_DROP, fruit.body.position, landing);
            }
        }
        for (const int id : cracking) {
            for (size_t i = 0; i < fruits.size(); ++i) {
                if (fruits[i].id() == id) { breakCoconut(fruits[i], false); break; }
            }
        }
        for (const int id : shedding) shedBananas(id);
        fruits.erase(std::remove_if(fruits.begin(), fruits.end(), [](const Fruit& f) { return f.finished(); }), fruits.end());
        if ((m_fruitTimer -= dt) > 0.0f) return;
        m_fruitTimer = RandomUtil::range(FRUIT_DROP_MIN, FRUIT_DROP_MAX);
        if (static_cast<int>(fruits.size()) >= MAX_FRUITS || player.body.underground) return;
        int onGround[3] = { 0, 0, 0 };
        for (const Fruit& fruit : fruits) if (fruit.available() && !fruit.loose()) ++onGround[static_cast<int>(fruit.kind())];
        std::vector<const ResourceNode*> trees[3]; // árboles cercanos por clase de fruto
        for (const ResourceNode& node : nodes) {
            Fruit::Kind treeKind;
            if (!fruitKind(node.typeId(), treeKind) || node.plot() || node.growing() || node.body.underground) continue; // los frutales de la granja no sueltan la fruta: se recoge del árbol
            if (nearPlayer(node.body.position, FRUIT_RANGE)) trees[static_cast<int>(treeKind)].push_back(&node);
        }
        int pick = -1; // la clase con menos frutos en el suelo entre las que tienen árbol cerca
        for (int k = 0; k < 3; ++k) if (!trees[k].empty() && onGround[k] < MAX_PER_KIND && (pick < 0 || onGround[k] < onGround[pick])) pick = k;
        if (pick < 0) return;
        const ResourceNode& tree = *trees[pick][static_cast<size_t>(RandomUtil::integer(0, static_cast<int>(trees[pick].size()) - 1))];
        float half, height;
        ResourceStyle::hitbox(ResourceStyle::look(tree.typeId()), tree.growth(), half, height);
        const float angle = RandomUtil::range(0.0f, 6.2831853f), out = RandomUtil::range(0.8f, 1.8f);
        const DirectX::XMFLOAT3& at = tree.body.position;
        Fruit::Kind kind = Fruit::Kind::BANANA;
        fruitKind(tree.typeId(), kind);
        fruits.emplace_back(kind, ++m_fruitId, DirectX::XMFLOAT3{ at.x + std::sin(angle) * 0.5f, at.y + height * 0.9f, at.z + std::cos(angle) * 0.5f },
                            std::sin(angle) * out, std::cos(angle) * out);
        if (kind == Fruit::Kind::COCONUT && RandomUtil::roll(COCONUT_BREAK_CHANCE)) fruits.back().setBreaksOnLanding(true);
        if (kind == Fruit::Kind::BANANA) fruits.back().setShedsOnLanding(true);
    }

    // Los salvajes cercanos se acercan a comer un fruto caído o una baya madura de un arbusto y se quedan comiendo un momento.
    // El jugador tiene prioridad: si se acerca al objetivo, el pokémon lo deja.
    struct Forager { CaptureTarget* wild; int fruitId; int node; float time; };

    void updateForage(float dt) {
        constexpr float EAT_REACH = 0.9f, SEARCH = 14.0f, PLAYER_PRIORITY = 2.4f, GIVE_UP = 12.0f, EAT_TIME = 2.4f;
        // Los que ya van a por algo.
        for (size_t i = 0; i < m_foragers.size();) {
            Forager& f = m_foragers[i];
            bool keep = f.wild->shown() && f.wild->hittable() && f.wild != m_engaged && !f.wild->eating() && (f.time += dt) < GIVE_UP;
            DirectX::XMFLOAT3 goal{};
            Fruit* fruit = nullptr;
            ResourceNode* bush = nullptr;
            if (keep) {
                if (f.fruitId >= 0) {
                    for (Fruit& candidate : fruits) if (candidate.id() == f.fruitId && candidate.available()) fruit = &candidate;
                    keep = fruit != nullptr;
                    if (fruit) goal = fruit->body.position;
                } else {
                    bush = &nodes[f.node];
                    keep = bush->workable() && !bush->growing();
                    goal = bush->body.position;
                }
            }
            if (keep && nearPlayer(goal, PLAYER_PRIORITY)) keep = false;
            if (!keep) { if (f.wild->foraging() && !f.wild->eating()) f.wild->stopFight(); m_foragers.erase(m_foragers.begin() + static_cast<long>(i)); continue; }
            const float reach = EAT_REACH + (bush ? ResourceStyle::look(bush->typeId()).half : 0.0f);
            if (Geometry::within(goal, f.wild->body.position, reach)) {
                if (fruit) eatFruit(*fruit);
                else if (bush->work(false, 1.0f)) { bush->takeHarvest(); nodeSound(*bush); Sound::emit(Sound::Sfx::EAT, bush->body.position); }
                f.wild->eat(EAT_TIME);
                m_foragers.erase(m_foragers.begin() + static_cast<long>(i));
                continue;
            }
            f.wild->fightToward(goal, 0.2f);
            ++i;
        }
        // Nuevos: cada cierto tiempo, algunos salvajes deciden ir a por algo.
        if ((m_forageTimer -= dt) > 0.0f) return;
        m_forageTimer = 1.5f;
        if (player.body.underground) return;
        const auto claimedFruit = [&](int id) { for (const Forager& f : m_foragers) if (f.fruitId == id) return true; return false; };
        const auto claimedNode = [&](int index) { for (const Forager& f : m_foragers) if (f.fruitId < 0 && f.node == index) return true; return false; };
        for (CaptureTarget* wild : this->wild.loaded()) {
            if (!wild->shown() || !wild->hittable() || wild == m_engaged || wild->eating() || wild->foraging() || wild->body.underground) continue;
            if (!RandomUtil::roll(14.0f)) continue;
            float best = SEARCH * SEARCH;
            int fruitId = -1, node = -1;
            for (const Fruit& fruit : fruits) {
                if (!fruit.available() || !fruit.body.onGround || claimedFruit(fruit.id()) || nearPlayer(fruit.body.position, PLAYER_PRIORITY)) continue;
                const float d2 = Geometry::distance2XZ(fruit.body.position, wild->body.position);
                if (d2 < best) { best = d2; fruitId = fruit.id(); node = -1; }
            }
            if (fruitId < 0) {
                for (size_t n = 0; n < nodes.size(); ++n) {
                    const ResourceNode& bush = nodes[n];
                    if (ResourceStyle::look(bush.typeId()).shape != ResourceStyle::Shape::BUSH || bush.growing() || !bush.workable() || bush.body.underground) continue;
                    if (claimedNode(static_cast<int>(n)) || nearPlayer(bush.body.position, PLAYER_PRIORITY)) continue;
                    const float d2 = Geometry::distance2XZ(bush.body.position, wild->body.position);
                    if (d2 < best) { best = d2; node = static_cast<int>(n); }
                }
            }
            if (fruitId >= 0 || node >= 0) m_foragers.push_back({ wild, fruitId, node, 0.0f });
        }
    }

    // Huellas: botas del jugador, la forma de cada especie para su acompañante y los salvajes, y una marca redonda en lo que rueda.
    bool sandAt(float x, float z) {
        if (m_sandHabitats.empty()) {
            m_sandHabitats.assign(m_data->habitats.size(), 0);
            for (size_t i = 0; i < m_data->habitats.size(); ++i) m_sandHabitats[i] = (m_data->habitats[i].name == "Playa" || m_data->habitats[i].name == "Desierto") ? 1 : 0;
        }
        if (world.waterDepth(x, z) > 0.05f) return false;
        const int h = habitats.dominant(x, z);
        return h >= 0 && h < static_cast<int>(m_sandHabitats.size()) && m_sandHabitats[h];
    }

    void updateFootprints(float dt) {
        const auto sand = [&](float x, float z) { return sandAt(x, z); };
        if (!player.body.underground) {
            const DirectX::XMFLOAT3& p = player.body.position;
            footprints.step(&player, p.x, p.y + 0.01f, p.z, player.facing(), 1.0f, Footprints::Shape::BOOT, player.body.onGround && !player.body.underwater, sand);
            if (companion.active() && !companion.body.underground) {
                const DirectX::XMFLOAT3& c = companion.body.position;
                footprints.step(&companion, c.x, c.y + 0.01f, c.z, companion.yaw(), Companion::SIZE, Footprints::shapeOf(companion.speciesId()), companion.body.onGround && !companion.changing(), sand);
            }
            for (const CaptureTarget* creature : wild.loaded()) {
                if (!creature->shown() || creature->body.underground || creature->body.underwater) continue;
                const DirectX::XMFLOAT3& c = creature->body.position;
                if (!Geometry::within(c, p, FOOTPRINT_RANGE)) continue; // solo las cercanas se dibujan: no vale la pena marcar las lejanas
                footprints.step(creature, c.x, c.y + 0.01f, c.z, creature->yaw(), CaptureTarget::SIZE, Footprints::shapeOf(creature->shownId()), creature->body.onGround, sand);
            }
            for (const Fruit& fruit : fruits) {
                if (std::hypot(fruit.body.velocity.x, fruit.body.velocity.z) < 0.4f) continue; // solo deja marca mientras rueda
                footprints.step(&fruit, fruit.body.position.x, fruit.body.position.y - Fruit::RADIUS + 0.01f, fruit.body.position.z, 0.0f, 0.2f, Footprints::Shape::ROUND, fruit.body.onGround, sand);
            }
            for (const Pokeball& ball : balls) {
                if (std::hypot(ball.body.velocity.x, ball.body.velocity.z) < 0.4f) continue;
                footprints.step(&ball, ball.body.position.x, ball.body.position.y - ball.body.groundOffset + 0.01f, ball.body.position.z, 0.0f, 0.2f, Footprints::Shape::ROUND, ball.body.onGround, sand);
            }
        }
        footprints.update(dt);
    }

    // Recoge un objeto suelto del mundo.
    void collect(GroundItem& item) {
        if (!item.available()) return;
        if (item.reward() >= 0) {
            giveEntry(m_data->rewards[item.reward()]);
            gainXp(Xp::PICK_UP);
        }
        item.take();
        Sound::emit(Sound::Sfx::PICK, item.body.position);
    }

    // Experiencia del jugador por una acción en el mundo. Si sube de nivel lo avisa (salvo que ya haya un aviso de recompensa).
    void gainXp(int amount) {
        if (progress.addXp(amount) <= 0) return;
        const std::string level = "Nivel " + std::to_string(progress.level());
        if (noticeTime > 0.0f && notice == Notice::REWARD) noticeText += "   ¡" + level + "!"; // no tapa el aviso de la recompensa
        else showNotice(Notice::LEVEL_UP, level);
    }

    // --- Fijado de cámara ---
    float distanceXZ(const CaptureTarget& t) const {
        return std::hypot(t.body.position.x - player.body.position.x, t.body.position.z - player.body.position.z);
    }

    // Ángulo horizontal del objetivo respecto a hacia donde mira la cámara (positivo = a la derecha).
    float relativeAngle(const CaptureTarget& t) const {
        const float dx = t.body.position.x - player.body.position.x;
        const float dz = t.body.position.z - player.body.position.z;
        return DirectX::XMScalarModAngle(std::atan2(dx, dz) - camera.yaw());
    }

    // ¿Se ve el pokémon desde el jugador, sin paredes, rocas, árboles ni cofres de por medio?
    bool visible(const CaptureTarget& t) const {
        const DirectX::XMFLOAT3 chest = { player.body.position.x, player.body.position.y + CHEST_HEIGHT, player.body.position.z };
        return !world.blocked(chest, t.center());
    }

    // Objetivos disponibles para fijar (vivos, dentro del alcance y a la vista).
    std::vector<CaptureTarget*> lockCandidates(const CaptureTarget* exclude) const {
        std::vector<CaptureTarget*> result;
        for (CaptureTarget* target : wild.loaded()) {
            if (target != exclude && target->hittable() && distanceXZ(*target) <= RANGE && visible(*target)) result.push_back(target);
        }
        return result;
    }

    CaptureTarget* closestToCenter(const std::vector<CaptureTarget*>& candidates) const {
        return *std::min_element(candidates.begin(), candidates.end(),
            [this](const CaptureTarget* a, const CaptureTarget* b) { return std::fabs(relativeAngle(*a)) < std::fabs(relativeAngle(*b)); });
    }

    // Una pulsación: fija el objetivo más cercano al centro; si ya hay uno, pasa al siguiente (hacia la derecha).
    void cycleLock() {
        std::vector<CaptureTarget*> candidates = lockCandidates(nullptr);
        if (candidates.empty()) return;
        if (!lockedTarget) {
            lockedTarget = closestToCenter(candidates);
            return;
        }

        std::sort(candidates.begin(), candidates.end(),
            [this](const CaptureTarget* a, const CaptureTarget* b) { return relativeAngle(*a) < relativeAngle(*b); });
        const auto it = std::find(candidates.begin(), candidates.end(), lockedTarget);
        if (it == candidates.end()) lockedTarget = closestToCenter(candidates);
        else lockedTarget = (it + 1 == candidates.end()) ? candidates.front() : *(it + 1);
    }

    // Si el objetivo fijado se captura, queda fuera de alcance o lleva un rato tapado, salta a otro visible; si no hay, se suelta.
    void validateLock(float dt) {
        if (!lockedTarget) return;
        const CaptureTarget& t = *lockedTarget;
        if (t.hittable() && distanceXZ(t) <= RANGE + LOCK_RELEASE_MARGIN) {
            m_lockHidden = visible(t) ? 0.0f : m_lockHidden + dt;
            if (m_lockHidden < LOCK_HIDDEN_GRACE) return;
        }
        m_lockHidden = 0.0f;

        const std::vector<CaptureTarget*> candidates = lockCandidates(lockedTarget);
        lockedTarget = candidates.empty() ? nullptr : closestToCenter(candidates);
    }

    // --- Apuntado ---
    // Pokémon más cercano que atraviesa el rayo (nullptr si ninguno) y la distancia al impacto.
    CaptureTarget* nearestHit(const DirectX::XMFLOAT3& eye, const DirectX::XMFLOAT3& dir, float& distance, bool inRangeOnly) const {
        CaptureTarget* best = nullptr;
        distance = 1.0e9f;
        for (CaptureTarget* target : wild.loaded()) {
            float t = 0.0f;
            if (inRangeOnly && distanceXZ(*target) > RANGE) continue;
            if (world.blocked(eye, target->center())) continue; // tapado por un obstáculo
            if (target->raycast(eye, dir, t) && t < distance) {
                distance = t;
                best = target;
            }
        }
        return best;
    }

    // Origen del rayo de apuntado: la cámara tal como se ve (con la pared o el suelo que la acercan), no la teórica: si no, apuntando desde un punto más bajo que el
    // objetivo el rayo nacía bajo el relieve, "chocaba" al instante y la pokéball salía hacia atrás.
    DirectX::XMFLOAT3 aimEye() const { return m_viewEyeValid && !camera.free() ? m_viewEye : camera.eye(player.body.position); }

    // Pokémon al que apunta ahora la cruceta (para mostrar su porcentaje).
    void updateAimInfo() {
        m_aimTarget = nullptr;
        if (!m_aiming) return;
        float distance;
        m_aimTarget = nearestHit(aimEye(), camera.forward(), distance, true);
    }

    // Se apunta al pokémon de otro entrenador: no se puede capturar, así que tampoco se lanza la pokéball contra él.
    bool aimingAtTrainerPokemon() const { return m_aimTarget && isTrainerFoe(m_aimTarget); }
    // El pokémon de un entrenador en un duelo (el legendario de la estatua usa el mismo hueco, pero ese sí se captura).
    // Se apunta al legendario invocado antes de que se rinda: la bola no sirve todavía.
    bool aimingAtUnbeatenLegend() const { return m_aimTarget && m_aimTarget->boss && !legend.surrendered; }
    bool isTrainerFoe(const CaptureTarget* target) const { return target && target == wild.foe() && !target->boss; }

    // Pulsar lanzar: empieza la animación; la bola sale de la mano un instante después (throwBall).
    void startThrow() {
        throwCooldown = THROW_COOLDOWN;
        if (!inventory.canThrow()) {
            return;
        }
        m_throwDelay = THROW_DELAY;
        player.act(PlayerAction::THROW);
    }

    // Distancia a la que el rayo toca el relieve o la superficie del agua (maxDistance si no toca nada).
    float rayToSurface(const DirectX::XMFLOAT3& eye, const DirectX::XMFLOAT3& dir, float maxDistance) const {
        const bool submerged = eye.y < world.waterLevel(eye.x, eye.z, eye.y) && world.waterDepth(eye.x, eye.z, eye.y) > 0.3f; // buceando se apunta al fondo, no a la superficie
        const auto below = [&](float t) {
            const float x = eye.x + dir.x * t, y = eye.y + dir.y * t, z = eye.z + dir.z * t;
            return y <= (submerged ? world.groundHeight(x, z, y) : world.surfaceHeight(x, z, y)) || world.solid(x, y, z);
        };
        float previous = 0.0f;
        for (float t = AIM_STEP; t <= maxDistance; t += AIM_STEP) {
            if (below(t)) {
                float low = previous, high = t;
                for (int i = 0; i < 6; ++i) { // afina el punto de impacto
                    const float mid = (low + high) * 0.5f;
                    (below(mid) ? high : low) = mid;
                }
                return high;
            }
            previous = t;
        }
        return maxDistance;
    }

    // La mano derecha del personaje: de donde sale la pokéball.
    DirectX::XMFLOAT3 handPosition() const {
        float sinYaw, cosYaw;
        DirectX::XMScalarSinCos(&sinYaw, &cosYaw, player.facing());
        const DirectX::XMFLOAT3& p = player.body.position;
        return { p.x + cosYaw * SPAWN_SIDE + sinYaw * SPAWN_FORWARD,
                 p.y + SPAWN_HEIGHT * player.heightScale(),
                 p.z - sinYaw * SPAWN_SIDE + cosYaw * SPAWN_FORWARD };
    }

    // Lanza la pokéball equipada hacia el punto que señala la cruceta (centro de la pantalla).
    void throwBall() {
        m_throwDelay = -1.0f;
        if (!inventory.canThrow()) return;
        const DirectX::XMFLOAT3 eye = aimEye();
        const DirectX::XMFLOAT3 dir = camera.forward();

        // Punto apuntado: primer impacto del rayo de la cámara con el relieve, el agua o un pokémon.
        float distance = rayToSurface(eye, dir, MAX_AIM_DISTANCE);
        float hit = 0.0f;
        if (nearestHit(eye, dir, hit, false)) distance = (std::min)(distance, hit);
        launch({ eye.x + dir.x * distance, eye.y + dir.y * distance, eye.z + dir.z * distance }, dir);
    }

    // Sale una pokéball de la mano del jugador hacia 'aim'.
    void launch(const DirectX::XMFLOAT3& aim, const DirectX::XMFLOAT3& dir, int ballIndex = -1) {
        if (ballIndex < 0) ballIndex = inventory.selectedIndex();
        const PokeballType& type = inventory.ball(ballIndex).type;
        Pokeball ball;
        ball.typeId = type.id;
        ball.captureMultiplier = type.captureMultiplier;
        ball.shinyMultiplier = type.shinyMultiplier;
        ball.body.position = handPosition();
        ball.body.velocity = launchVelocity(ball.body.position, aim, dir);

        if (balls.size() >= MAX_BALLS) {
            returnBall(balls.front());
            balls.erase(balls.begin());
        }
        balls.push_back(ball);
        inventory.consume(ballIndex);
        Sound::emit(Sound::Sfx::THROW, ball.body.position);
    }

    // Velocidad inicial (módulo THROW_SPEED) para que la parábola pase por 'aim' (trayectoria baja).
    // Si el punto está fuera de alcance, se lanza a 45° (máximo alcance). Si está pegado al jugador,
    // se lanza en línea recta según la cámara.
    static DirectX::XMFLOAT3 launchVelocity(const DirectX::XMFLOAT3& from, const DirectX::XMFLOAT3& aim,
                                            const DirectX::XMFLOAT3& cameraDir) {
        // La parábola va en el plano vertical de la cámara: el avance se mide a lo largo de su dirección horizontal. Si el punto apuntado queda más bajo que la mano
        // y pegado al jugador (o por detrás de la mano), el vector mano→punto apuntaría hacia atrás; entonces se lanza recto según la cámara.
        const float dy = aim.y - from.y;
        const float horizontal = std::sqrt(cameraDir.x * cameraDir.x + cameraDir.z * cameraDir.z);
        if (horizontal < 0.05f) return { cameraDir.x * THROW_SPEED, cameraDir.y * THROW_SPEED, cameraDir.z * THROW_SPEED };
        const float hx = cameraDir.x / horizontal, hz = cameraDir.z / horizontal;
        float dirX = hx, dirZ = hz, d = (aim.x - from.x) * hx + (aim.z - from.z) * hz;
        const float toX = aim.x - from.x, toZ = aim.z - from.z, toLen = std::sqrt(toX * toX + toZ * toZ);
        if (toLen >= 1.0f && d / toLen > 0.7f) { dirX = toX / toLen; dirZ = toZ / toLen; d = toLen; } // el punto está delante: se apunta desde la mano (corrige el desvío del hombro)
        if (d < 0.5f) return { cameraDir.x * THROW_SPEED, cameraDir.y * THROW_SPEED, cameraDir.z * THROW_SPEED };

        const float v2 = THROW_SPEED * THROW_SPEED;
        const float g = Physics::World::GRAVITY * Pokeball::GRAVITY_SCALE;
        const float discriminant = v2 * v2 - g * (g * d * d + 2.0f * dy * v2);
        const float tanA = discriminant >= 0.0f ? (v2 - std::sqrt(discriminant)) / (g * d) : 1.0f;

        const float cosA = 1.0f / std::sqrt(1.0f + tanA * tanA);
        const float sinA = tanA * cosA;
        return { dirX * THROW_SPEED * cosA, THROW_SPEED * sinA, dirZ * THROW_SPEED * cosA };
    }

    // Física de las pokéballs en pasos pequeños (así una bola rápida no atraviesa un objetivo).
    void updateBalls(float dt) {
        if (balls.empty()) return;

        const int steps = (std::max)(1, static_cast<int>(std::ceil(dt / MAX_SUBSTEP)));
        const float h = dt / static_cast<float>(steps);
        for (int i = 0; i < steps; ++i) {
            for (Pokeball& ball : balls) {
                if (ball.expired()) continue;

                world.step(ball.body, h);
                noteBallContact(ball);
                ball.roll(h);
                ball.age += h;
                for (CaptureTarget* target : wild.loaded()) {
                    if (!target->hitBy(ball.body.position, Pokeball::RADIUS + Pokeball::CONTACT_MARGIN)) continue;
                    if (isTrainerFoe(target) || (target->boss && !legend.surrendered)) { // el pokémon de un entrenador no se captura, ni el legendario hasta que se rinda: la bola rebota en su cuerpo y se recupera al desaparecer
                        bounceOff(ball, *target);
                        break;
                    }
                    if (target->boss && legend.attempts > 0) --legend.attempts; // cada bola que toca al legendario debilitado cuenta como un intento
                    target->beginCapture(ball, CaptureRules::roll(chancePercent(*target, ball.multiplierFor(target->shiny()))), camera.yaw(), world);
                    ball.spent = true;
                    ball.age = Pokeball::LIFETIME; // la bola pasa a ser la de la animación de captura
                    break;
                }
            }
        }
        for (const Pokeball& ball : balls) if (ball.expired()) returnBall(ball);
        balls.erase(std::remove_if(balls.begin(), balls.end(), [](const Pokeball& b) { return b.expired(); }), balls.end());
    }

    // Rebote de una pokéball contra el cuerpo de un pokémon que no se puede capturar: se refleja la velocidad respecto a la normal (del centro del
    // pokémon a la bola) y se saca la bola de su hitbox para que no lo atraviese.
    void bounceOff(Pokeball& ball, const CaptureTarget& target) {
        const DirectX::XMFLOAT3 c = target.center();
        DirectX::XMFLOAT3& p = ball.body.position;
        DirectX::XMFLOAT3 n = { p.x - c.x, p.y - c.y, p.z - c.z };
        const float length = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
        if (length < 0.01f) n = { -std::sin(camera.yaw()), 0.3f, -std::cos(camera.yaw()) }; // justo en el centro: rebota hacia el jugador
        else n = { n.x / length, n.y / length, n.z / length };
        DirectX::XMFLOAT3& v = ball.body.velocity;
        const float along = v.x * n.x + v.y * n.y + v.z * n.z;
        if (along < 0.0f) { // solo si se acerca (si ya se aleja, no se vuelve a reflejar)
            const float k = (1.0f + BALL_BOUNCE) * along;
            v = { v.x - k * n.x, v.y - k * n.y, v.z - k * n.z };
            Sound::emit(Sound::Sfx::BALL_HIT, p);
        }
        for (int i = 0; i < 16 && target.hitBy(p, Pokeball::RADIUS + Pokeball::CONTACT_MARGIN); ++i) p = { p.x + n.x * 0.1f, p.y + n.y * 0.1f, p.z + n.z * 0.1f };
        if (!ball.bounced) { ball.bounced = true; showNotice(Notice::INFO, target.boss ? "¡Primero hay que derrotar al legendario!" : "¡No puedes capturar a los pokémon de otros entrenadores!"); }
    }

    // Suena al tocar el suelo o caer al agua (una sola vez por contacto).
    void noteBallContact(Pokeball& ball) {
        const DirectX::XMFLOAT3& p = ball.body.position;
        const bool wet = p.y - ball.body.groundOffset < world.waterLevel(p.x, p.z, p.y) && world.waterDepth(p.x, p.z, p.y) > 0.1f;
        if (wet && !ball.wet) Sound::emit(Sound::Sfx::BALL_SPLASH, p);
        else if (!wet && ball.body.onGround && !ball.wasGround) Sound::emit(Sound::Sfx::BALL_HIT, p);
        ball.wet = wet;
        ball.wasGround = ball.body.onGround;
    }

    // Una bola que no tocó a ningún pokémon vuelve al inventario al desaparecer (la que alcanzó a uno se gasta).
    void returnBall(const Pokeball& ball) {
        if (ball.spent) return;
        const Item* item = m_data->item(ball.typeId);
        if (!item || !inventory.add(item->id, 1)) return;
        if (noticeTime <= 0.0f) showNotice(Notice::REWARD, "1x " + m_data->itemName(*item));
    }

    struct Interaction {
        enum Kind { NONE, CHEST, NODE, GROUND, MACHINE, PORTAL, PROFESSOR, WEAKENED, FRUIT, PLOT, TRAINER, STATION, WORKTABLE, STARTER, STATUE, EGGS, BOARD } kind = NONE;
        int index = -1;
    };

    // La interacción vigente con su índice comprobado: la lista a la que apunta pudo cambiar de tamaño (un objeto recogido o borrado) desde que se calculó.
    // Si ya no es válida se descarta y queda en el registro (un índice viejo leyendo fuera de la lista sería un cierre del juego).
    Interaction validInteraction() const {
        const Interaction i = m_interaction;
        size_t count = static_cast<size_t>(-1);
        switch (i.kind) {
            case Interaction::CHEST:   count = chests.entities.size(); break;
            case Interaction::NODE:    count = nodes.size(); break;
            case Interaction::GROUND:  count = groundItems.entities.size(); break;
            case Interaction::FRUIT:   count = fruits.size(); break;
            case Interaction::TRAINER: count = trainers.size(); break;
            case Interaction::PLOT:    count = plots.size(); break;
            case Interaction::WORKTABLE: count = home.stations.size(); break;
            default: break;
        }
        if (count == static_cast<size_t>(-1) || (i.index >= 0 && static_cast<size_t>(i.index) < count)) return i;
        static int reported = 0;
        if (reported++ < 20) Logger::logInfo("WARN_INTERACTION", "Índice de interacción fuera de rango: tipo=" + std::to_string(static_cast<int>(i.kind)) + " índice=" + std::to_string(i.index) + " tamaño=" + std::to_string(count));
        return {};
    }

    // Hay algún pokémon al alcance al que fijar la cámara (o ya hay uno fijado).
    bool anyLockable() const {
        return lockedTarget || !lockCandidates(nullptr).empty();
    }

    static constexpr const char* CHEST_VERB = "Abrir";
    static constexpr const char* PLANT_VERB = "Plantar";
    static constexpr const char* CAPTURE_VERB = "Capturar";
    static constexpr float FOOTPRINT_RANGE = 70.0f; // solo las criaturas cercanas dejan huellas
    static constexpr float RADIO_FADE_IN = 0.18f, RADIO_FADE_OUT = 0.35f, RADIO_PICK_HOLD = 0.25f; // la rueda aparece rápido y se va despacio
    static constexpr const char* PICK_VERB = "Recoger";
    static constexpr const char* USE_VERB = "Usar";
    static constexpr const char* INVOKE_VERB = "Invocar";
    inline static const std::string LEGEND_STATUE_NAME = "estatua de los legendarios";
    static constexpr const char* INSERT_VERB = "Meter un huevo en la";
    inline static const std::string INCUBATOR_NAME = "incubadora";
    static constexpr float STARTER_REACH = 2.3f; // distancia (en horizontal) a la que se puede elegir una starterball de la máquina
    static constexpr const char* CHOOSE_VERB = "Elegir";
    static constexpr const char* EXAMINE_VERB = "Examinar";
    inline static const std::string STARTER_MACHINE_NAME = "máquina de iniciales";
    static constexpr const char* TALK_VERB = "Hablar con";
    static constexpr const char* FIGHT_VERB = "Retar a";
    static constexpr const char* SHOP_VERB = "Comprar a";
    static constexpr const char* NURSE_VERB = "Hablar con";
    inline static const std::string PROFESSOR_NAME = Professor::NAME;
    inline static const std::string PLOT_NAME = "Parcela de cultivo";
    inline static const std::string GROUND_NAME = "objeto brillante";
    inline static const std::string MACHINE_NAME = "máquina de investigación";
    inline static const std::string STATION_NAME = "estación de la base";
    inline static const std::string PORTAL_FARM_NAME = "portal al hogar", PORTAL_HOME_NAME = "portal al inicio";
    static constexpr float CAVE_TEMPERATURE = 12.0f;   // °C dentro de la cueva, la mina y la isla del cielo
    static constexpr float MINE_TEMPERATURE = 14.0f;
    static constexpr float SKY_TEMPERATURE = 8.0f;

    const GameData* m_data;
    static constexpr float FLOWER_CHECK_SECONDS = 2.0f; // cada cuánto se intenta hacer brotar una flor
    float m_flowerTimer = 0.0f;
    std::vector<float> m_flowerWeights;
    bool m_boardOpen = false; // la pantalla abierta es el tablón de encargos y no la tienda
    bool m_shopSeeds = false;  // la tienda abierta es la de semillas de la base
    int m_seedCrop = -1;       // cultivo cuyas semillas se siembran
    int m_pendingPlot = -1;    // parcela a la que se siembra cuando se elige la semilla
    float m_groundTimer = 0.0f; // reloj de aparición de los objetos sueltos del mundo
    float m_clock = 0.0f;       // segundos de partida (marea)
    static constexpr float RESPAWN_TIME = 3.4f; // duración de la pantalla de carga tras desmayarse (s)
    float m_respawn = 0.0f;
    // Cambio de mapa (portales): la pantalla se cubre con un velo, ya cubierta se coloca al jugador en el otro mapa y se descubre cuando ha cargado
    // (el jugador ya pisa suelo y ha pasado el tiempo mínimo). Sin pantalla de carga: solo el velo, y el personaje avanza un poco.
    static constexpr int   WARP_FARM = 1, WARP_HOME = 2;
    static constexpr float PERCH_RADIUS = 10.0f;   // distancia máxima a la que se busca el árbol donde se posa un pokémon
    static constexpr float WARP_COVER = 0.6f;   // lo que tarda en cubrirse la pantalla (s)
    static constexpr float WARP_TIME = 2.0f;    // duración mínima del cambio (s)
    static constexpr float WARP_REVEAL = 0.7f;  // lo que tarda en descubrirse (s)
    static constexpr float WARP_WALK = 0.3f;    // avance del personaje mientras tanto (0..1 de su velocidad)
    int   m_warpTo = 0;                         // 0 = ninguno; WARP_FARM o WARP_HOME
    float m_warp = 0.0f;
    bool  m_warpMoved = false;
    bool  m_quiet = false;                      // simulando el trabajo de la ausencia: las recompensas se acumulan en m_summary
    std::map<int, int> m_summary;
    bool  m_wasFarm = false;                    // el fotograma anterior el jugador estaba en la granja (para entregar el trabajo al llegar)
    std::string m_deathTitle, m_deathDetail; // lo que cuenta la pantalla de carga tras desmayarse
    static constexpr const char* RESPAWN_PLACE = "el punto de inicio"; // pasará a ser el último centro pokémon visitado
    bool m_respawnMoved = false;
    float m_swimLatch = 0.0f;
    float m_swimLogTime = 0.0f;
    mutable float m_viewPull = 1.0f, m_viewEyeY = 0.0f;
    mutable DirectX::XMFLOAT3 m_viewEye = {};
    mutable bool m_viewEyeValid = false;
    float m_cascadeTime = 0.0f; // segundos que lleva el jugador en una cascada con un pokémon que la remonta
    static constexpr float CASCADE_RANGE = 5.0f;     // a esta distancia de la cascada está en ella
    static constexpr float CASCADE_SEEK = 30.0f;     // si pasan por una a menos de esto, va a intentar subirla
    static constexpr float CASCADE_SUCCESS = 0.2f;   // probabilidad de que un intento lo logre
    static constexpr float CASCADE_REST_MIN = 150.0f, CASCADE_REST_MAX = 260.0f; // segundos entre un intento y el siguiente
    static constexpr float CASCADE_TOP_REACH = 16.0f; // hasta dónde busca la cima de la cascada
    DirectX::XMFLOAT3 m_cascadeGoal = { 0.0f, 0.0f, 0.0f };
    float m_cascadeRest = 0.0f;
    static constexpr float CASCADE_TIME = 3.0f;          // segundos que el jugador pasa en la cascada con el pokémon al lado para que evolucione
    static constexpr float CASCADE_PLAYER_RANGE = 3.5f; // a esta distancia de una cascada el jugador está en ella
    static constexpr float CASCADE_TOGETHER = 9.0f;     // el pokémon debe estar así de cerca del jugador
    static constexpr float THROW_BUFFER = 0.35f;      // segundos que se recuerda un clic de lanzar que no pudo salir al instante
    static constexpr float BALL_BOUNCE = 0.55f; // fracción de la velocidad que conserva la bola al rebotar en un pokémon
    float m_throwQueued = 0.0f;
    float m_radioHold = 0.0f; // al elegir emisora, lo que le queda a la rueda antes de irse
    float m_throwDelay = -1.0f; // >= 0: lanzando (la bola sale al llegar a 0)
    int m_fishSkill = -1;       // habilidad de pesca (la de la animación FISH)
    bool m_castHint = false;    // se puede lanzar la caña aquí
    static constexpr float SEEN_RANGE = 30.0f;         // a esta distancia (y a la vista) un pokémon cuenta como visto en la Pokédex
    static constexpr float COLLECT_WINDOW = 8.0f;      // segundos seguidos que recolecta cada vez
    static constexpr float COLLECT_WAIT_MIN = 30.0f;   // segundos que pasa siguiendo al jugador entre una recolección y otra
    static constexpr float COLLECT_WAIT_MAX = 60.0f;
    static constexpr float HOLD_REPEAT = 0.45f;        // segundos entre golpes al mantener pulsado interactuar
    float m_collectClock = 12.0f;
    static constexpr float BALL_SOLID = 0.26f; // semiancho de la caja de la pokéball mientras captura
    enum class DuelTurn { COMPANION, WILD };
    static constexpr float WILD_TURN_DELAY = 0.9f;     // pausa antes de que responda el salvaje
    static constexpr float WILD_TURN_TIMEOUT = 4.0f;   // si no llega a su rival en este tiempo, pasa el turno
    static constexpr float WILD_DAMAGE_SCALE = 0.8f;   // los salvajes pegan algo menos que el compañero
    DuelTurn m_duelTurn = DuelTurn::COMPANION;
    float m_turnClock = 0.0f;
    float m_leftoversTimer = 0.0f;
    static constexpr float CRITICAL_MULTIPLIER = 1.5f, LEFTOVERS_INTERVAL = 6.0f;
    static constexpr int LIFE_ORB_RECOIL_DIVISOR = 20; // la Vidasfera quita 1/20 de los PS máximos en cada golpe
    float m_healAcc = 0.0f;                            // PS fraccionarios acumulados al curarse poco a poco

    public:
    // --- Entrenadores ---
    // Pokémon rival de prueba: una especie al azar del nivel de nuestro líder (o cercano).
    OwnedPokemon rivalPokemon(int level) const {
        OwnedPokemon rival;
        const OwnedPokemon* lead = storage.active();
        const PokemonSpecies* mine = lead ? m_data->speciesById(lead->speciesId) : nullptr;
        const PokemonSpecies* species = nullptr;
        const auto inBand = [&](const PokemonSpecies& s) { return level >= (std::min)(s.minLevel, PokemonRules::bandTop(s)) && level <= PokemonRules::bandTop(s); };
        for (int tries = 0; tries < 400 && (!species || m_data->legendary(*species) || species->itemForm || (tries < 300 && !inBand(*species)) || (mine && tries < 30 && !DamageRules::compute(*m_data, *mine, level, *species, level).lands())); ++tries) { // nunca un legendario, solo especies cuya etapa admite ese nivel, y si se puede una a la que el líder haga daño
            species = &m_data->species[static_cast<size_t>(RandomUtil::integer(0, static_cast<int>(m_data->species.size()) - 1))];
        }
        rival.speciesId = species->id;
        rival.level = (std::clamp)((std::max)(2, level), (std::min)(species->minLevel, PokemonRules::bandTop(*species)), PokemonRules::bandTop(*species)); // siempre dentro de la franja de su etapa
        storage.ensureMoves(rival);
        return rival;
    }
    // Nivel de los entrenadores: cada combate se tira un nivel general entre 10 por debajo y 5 por encima del nivel máximo de nuestros pokémon (el tope
    // que dan las medallas) y cada pokémon del entrenador sale a un nivel más o uno menos que ese (como mucho 2 de diferencia entre ellos).
    void rollTrainerLevel() { m_trainerBase = (std::clamp)(RandomUtil::integer(progress.levelCap() - 10, progress.levelCap() + 5), 2, PlayerProgress::MAX_LEVEL); }
    int rivalLevel() const { return (std::clamp)(RandomUtil::integer(m_trainerBase - 1, m_trainerBase + 1), 2, PlayerProgress::MAX_LEVEL); }
    int leadLevel() const { const OwnedPokemon* lead = storage.active(); return lead ? lead->level : 5; }

    static BattleRules::OwnedLike likeOf(const OwnedPokemon& o, int source) { return { o.speciesId, o.level, o.shiny, o.hp, o.heldItemId, o.moves, o.pp, o.ivs, o.evs, o.nature, source, o.abilityId, o.xp, o.variant, o.friendship }; }

    // Empieza el duelo con un entrenador: en tiempo real (su pokémon sale al mundo y peleamos como contra los salvajes) o por turnos (pantalla propia).
    void startDuel(int index) {
        CRASH_SCOPE();
        Trainer& trainer = trainers[index];
        if (battle || m_duelTrainer >= 0 || trainer.busy) return;
        if (storage.team().empty() || storage.nextUsable() < 0) { showNotice(Notice::INFO, "Tus pokémon no están en condiciones de combatir"); return; }
        trainer.busy = true;
        rollTrainerLevel();
        if (trainer.style == Trainer::Style::REAL_TIME) {
            m_duelTrainer = index;
            m_duelLeft = DUEL_POKEMON;
            showNotice(Notice::INFO, trainer.name + " quiere combatir");
            sendDuelPokemon();
            return;
        }
        std::vector<BattleRules::Fighter> mine, foes;
        for (int i = 0; i < static_cast<int>(storage.team().size()); ++i) mine.push_back(BattleRules::makeFighter(*m_data, likeOf(storage.team()[i], i)));
        const bool doubles = trainer.style == Trainer::Style::DOUBLES;
        for (int i = 0; i < DUEL_POKEMON; ++i) foes.push_back(BattleRules::makeFighter(*m_data, likeOf(rivalPokemon(rivalLevel()), -1)));
        int first = -1; // siempre sale el primero del equipo (que no esté debilitado), sea cual sea el que nos siga en el mundo
        for (int i = 0; i < static_cast<int>(storage.team().size()) && first < 0; ++i) if (!storage.fainted(storage.team()[static_cast<size_t>(i)])) first = i;
        battle = std::make_shared<Battle>(*m_data, std::move(mine), first, std::move(foes), trainer.name, doubles);
        m_battleTrainer = index;
        Logger::logInfo("BATTLE", "Empieza el combate por turnos contra " + trainer.name + " | dobles=" + std::to_string(doubles) + " | equipo propio=" + std::to_string(storage.team().size()) + " | rivales=" + std::to_string(DUEL_POKEMON) + " | nivel del líder=" + std::to_string(leadLevel()));
        m_battleOrigin = player.body.position;     // a donde vuelve el jugador al terminar
        m_trainerHome = trainer.body.position;     // y el entrenador
        m_battleOrbit = BATTLE_START_ORBIT;        // la cámara empieza abajo del todo, detrás de nuestro pokémon y a su derecha
        m_battleTilt = 0.05f; // la más baja
        m_battleSlide = 0.0f;                      // durante la carga ambos se desplazan a los bordes de la zona de combate
        m_battleYaw = std::atan2(arenaDirection().x, arenaDirection().z);
        battleFx = {};
        battleRequested = true;
        player.body.velocity = { 0.0f, 0.0f, 0.0f };
    }

    // Saca el siguiente pokémon del entrenador de tiempo real junto a él.
    void sendDuelPokemon() {
        const Trainer& trainer = trainers[m_duelTrainer];
        const OwnedPokemon rival = rivalPokemon(rivalLevel());
        const int index = m_data->speciesIndex(rival.speciesId);
        const DirectX::XMFLOAT3 toPlayer = { player.body.position.x - trainer.body.position.x, 0.0f, player.body.position.z - trainer.body.position.z };
        const float length = (std::max)(0.01f, std::sqrt(toPlayer.x * toPlayer.x + toPlayer.z * toPlayer.z));
        const float x = trainer.body.position.x + toPlayer.x / length * 3.0f, z = trainer.body.position.z + toPlayer.z / length * 3.0f;
        wild.spawnFoe(x, (std::max)(trainer.body.position.y, world.surfaceHeight(x, z)), z, std::atan2(toPlayer.x, toPlayer.z), index, rival.speciesId, rival.level);
        m_engaged = nullptr;
        // El entrenador lanza su pokéball (la misma animación que el acompañante: vuela, se abre, el rayo saca al pokémon y vuelve).
        m_trainerBall.start(BallTransfer::Mode::RELEASE, std::atan2(toPlayer.x, toPlayer.z), { trainer.body.position.x, trainer.body.position.y + 1.3f, trainer.body.position.z }, rivalBall(rival.speciesId, index));
    }

    // Duelo en tiempo real: cuando cae su pokémon saca otro; sin más, gana el jugador. Si el jugador cae, se termina.
    // Correa del duelo en tiempo real: ningún pokémon se aleja de su entrenador más de DUEL_LEASH (el rival, del suyo; el nuestro, de nosotros).
    static void leash(Physics::Body& body, const DirectX::XMFLOAT3& owner) {
        const float dx = body.position.x - owner.x, dz = body.position.z - owner.z, d2 = dx * dx + dz * dz;
        if (d2 <= DUEL_LEASH * DUEL_LEASH) return;
        const float k = DUEL_LEASH / std::sqrt(d2);
        body.position.x = owner.x + dx * k;
        body.position.z = owner.z + dz * k;
    }
    void updateTrainerDuel(float dt) {
        CRASH_SCOPE();
        if (m_trainerBall.active()) {
            const CaptureTarget* foe = wild.foe();
            const DirectX::XMFLOAT3 hover = foe ? foe->center() : m_trainerBall.pose().position;
            const DirectX::XMFLOAT3 hand = m_duelTrainer >= 0 ? DirectX::XMFLOAT3{ trainers[m_duelTrainer].body.position.x, trainers[m_duelTrainer].body.position.y + 1.3f, trainers[m_duelTrainer].body.position.z } : hover;
            m_trainerBall.update(dt, hover, hand);
        }
        if (m_duelTrainer < 0) return;
        if (CaptureTarget* foe = wild.foe()) leash(foe->body, trainers[m_duelTrainer].body.position);
        if (storage.active()) leash(companion.body, player.body.position);
        if (m_respawn > 0.0f || storage.teamWiped()) { endDuel(false); return; }
        if (!wild.foeActive()) { // su pokémon ha caído
            if (!m_duelNext) {
                if (--m_duelLeft <= 0) { endDuel(true); return; }
                m_duelNext = true;
                m_duelPause = DUEL_PAUSE;
                return;
            }
            if ((m_duelPause -= dt) <= 0.0f) { m_duelNext = false; sendDuelPokemon(); }
        }
    }

    // ---------------------------------------------------------------- Manadas y alfas
    static constexpr float ALPHA_AGGRO = 16.0f;       // a esta distancia del jugador, el alfa ataca a nuestro pokémon y arrastra a su manada
    static constexpr float ALPHA_CALM = 55.0f;        // más lejos que esto, la manada se calma
    static constexpr float PACK_STRIKE_DELAY = 1.9f;  // segundos entre golpes de cada miembro de la manada (el alfa en pelea responde por turnos, como cualquier salvaje)
    static constexpr float PACK_DAMAGE_SCALE = 0.7f;  // cada miembro pega menos: atacan varios a la vez

    static constexpr float CLASH_HIT = 0.07f;         // vida que se quitan dos alfas en cada golpe de su pelea de territorio
    static constexpr float CLASH_MEMBER_HIT = 0.015f; // y la que quita cada miembro de la manada al alfa rival
    static constexpr float CLASH_LOSE_HP = 0.2f;      // el alfa que baja de esta vida huye
    std::vector<int> m_alphaWatch;                    // manadas cuyo alfa ya pelea con el jugador: cuando cae, el resto de la manada ataca

    void calmPacks() {
        for (CaptureTarget* target : wild.loaded()) target->hostile = false;
        m_alphaWatch.clear();
    }

    // Un alfa se acerca demasiado al jugador: ataca a nuestro pokémon, que se defiende. El resto de la manada solo atacará cuando el alfa caiga.
    void rallyAlpha(CaptureTarget& alpha) {
        alpha.hostile = true;
        alpha.strikeClock = 0.0f;
        if (std::find(m_alphaWatch.begin(), m_alphaWatch.end(), alpha.packId) == m_alphaWatch.end()) m_alphaWatch.push_back(alpha.packId);
        const PokemonSpecies* species = m_data->speciesById(alpha.speciesId());
        showNotice(Notice::INFO, std::string("¡El alfa ") + (species ? species->name : std::string("salvaje")) + " te ataca!");
        if (!m_engaged) { m_engaged = &alpha; m_captureRest = 0.0f; }
    }

    // Derrotado o capturado el alfa, su manada se lanza contra nosotros.
    void avengePack(int packId) {
        int count = 0;
        for (CaptureTarget* member : wild.loaded()) {
            if (member->packId != packId || member->alpha || !member->hittable()) continue;
            member->hostile = true;
            member->strikeClock = RandomUtil::range(0.0f, PACK_STRIKE_DELAY);
            ++count;
        }
        if (count > 0) showNotice(Notice::INFO, "¡La manada ataca para vengar a su alfa!");
    }

    // Golpe de un miembro de la manada (o del legendario) a nuestro pokémon: el mismo cálculo que el de un salvaje en pelea.
    void strikeCompanion(CaptureTarget& foe, float scale) {
        OwnedPokemon* mine = storage.activeMut();
        const PokemonSpecies* attacker = m_data->speciesById(foe.speciesId());
        const PokemonSpecies* species = mine ? m_data->speciesById(mine->speciesId) : nullptr;
        if (!mine || !attacker || !species || storage.fainted(*mine) || legend.shield > 0.0f) return;
        const DamageRules::Hit hit = DamageRules::compute(*m_data, *attacker, foe.level(), *species, mine->level, foe.hpFraction());
        if (!hit.lands()) return;
        strikes.push_back({ foe.center(), companion.center(), hit.typeId, hit.style == DamageRules::Style::RANGED, 0.0f });
        storage.hurt(*mine, (std::max)(1, static_cast<int>(hit.fraction * WILD_DAMAGE_SCALE * scale * static_cast<float>(storage.maxHp(*mine)))));
        if (storage.fainted(*mine)) {
            calmPacks();
            if (m_engaged) { m_engaged->stopFight(); m_engaged = nullptr; }
            m_duelTurn = DuelTurn::COMPANION;
            showNotice(Notice::INFO, species->name + " está agotado");
        }
    }

    CaptureTarget* alphaOf(int packId) {
        for (CaptureTarget* target : wild.loaded()) if (target->alpha && target->packId == packId && target->hittable()) return target;
        return nullptr;
    }

    // Territorio de los alfas: si un alfa entra en el territorio de otro, pelean, y sus manadas se unen a la pelea. El que baja de CLASH_LOSE_HP huye.
    void updateClashes(float dt) {
        const float reach = WildField::TERRITORY_RADIUS * WildField::TERRITORY_RADIUS;
        for (CaptureTarget* a : wild.loaded()) {
            if (!a->alpha || !a->hittable() || a->clash || a->hostile) continue;
            for (CaptureTarget* b : wild.loaded()) {
                if (b == a || !b->alpha || !b->hittable() || b->clash || b->hostile || a->packId == b->packId || a->body.underground != b->body.underground) continue;
                const float ax = a->body.position.x - b->homeX(), az = a->body.position.z - b->homeZ(), bx = b->body.position.x - a->homeX(), bz = b->body.position.z - a->homeZ();
                if (ax * ax + az * az > reach && bx * bx + bz * bz > reach) continue;
                a->clash = b->packId; b->clash = a->packId;
                a->clashClock = b->clashClock = RandomUtil::range(0.6f, 1.4f);
                break;
            }
        }
        for (CaptureTarget* a : wild.loaded()) {
            if (!a->alpha || !a->clash) continue;
            CaptureTarget* rival = alphaOf(a->clash);
            if (!rival || rival->clash != a->packId) { a->clash = 0; a->stopFight(); continue; }
            a->fightToward(rival->center(), 1.6f);
            a->clashClock -= dt;
            if (a->clashClock <= 0.0f) {
                a->clashClock = RandomUtil::range(1.2f, 2.0f);
                const PokemonSpecies* species = m_data->speciesById(a->speciesId());
                strikes.push_back({ a->center(), rival->center(), species && !species->types.empty() ? species->types.front() : 1, false, 0.0f });
                rival->damage(CLASH_HIT * RandomUtil::range(0.7f, 1.3f));
                if (rival->hpFraction() <= CLASH_LOSE_HP && rival->hittable()) { // pierde: huye de su rival
                    rival->clash = 0; a->clash = 0;
                    rival->stopFight(); a->stopFight();
                    rival->leave(a->body.position.x, a->body.position.z);
                }
            }
        }
        for (CaptureTarget* member : wild.loaded()) {
            if (member->alpha || member->packId == 0 || !member->hittable()) continue;
            CaptureTarget* leader = alphaOf(member->packId);
            CaptureTarget* rival = leader && leader->clash ? alphaOf(leader->clash) : nullptr;
            if (!rival) { member->clash = 0; continue; }
            member->clash = rival->packId;
            member->fightToward(rival->center(), 1.6f);
            member->clashClock -= dt;
            if (member->clashClock <= 0.0f) {
                member->clashClock = RandomUtil::range(1.8f, 3.0f);
                const float dx = member->body.position.x - rival->body.position.x, dz = member->body.position.z - rival->body.position.z;
                if (dx * dx + dz * dz <= 9.0f) rival->damage(CLASH_MEMBER_HIT);
            }
        }
    }

    void updatePacks(float dt) {
        updateClashes(dt);
        const OwnedPokemon* lead = storage.active();
        const PokemonSpecies* mine = lead ? m_data->speciesById(lead->speciesId) : nullptr;
        const bool ready = lead && mine && !storage.fainted(*lead) && !companion.changing() && !battle && m_duelTrainer < 0 && !inFarm() && !legend.active;
        if (!ready) { calmPacks(); return; }
        for (CaptureTarget* target : wild.loaded()) { // el alfa que se encuentra al jugador cerca le ataca
            if (!target->alpha || target->hostile || target->clash || !target->hittable() || target->speciesIndex() < 0 || target->body.underground != player.body.underground) continue;
            if (Geometry::distance2XZ(target->body.position, player.body.position) <= ALPHA_AGGRO * ALPHA_AGGRO) { rallyAlpha(*target); break; }
        }
        for (size_t i = 0; i < m_alphaWatch.size();) { // vigila a los alfas que pelean con nosotros
            const int pack = m_alphaWatch[i];
            bool present = false, calm = false;
            for (CaptureTarget* target : wild.loaded()) {
                if (target->packId != pack || !target->alpha || !(target->hittable() || target->capturing())) continue;
                present = true;
                if (Geometry::distance2XZ(target->body.position, player.body.position) > ALPHA_CALM * ALPHA_CALM) { calm = true; target->hostile = false; target->stopFight(); }
            }
            if (calm) { m_alphaWatch.erase(m_alphaWatch.begin() + static_cast<std::ptrdiff_t>(i)); continue; }
            if (!present) { avengePack(pack); m_alphaWatch.erase(m_alphaWatch.begin() + static_cast<std::ptrdiff_t>(i)); continue; }
            ++i;
        }
        for (CaptureTarget* target : wild.loaded()) {
            if (!target->hostile || !target->hittable() || target == m_engaged) continue; // el que pelea con el acompañante ya responde en updateDuel
            const PokemonSpecies* attacker = m_data->speciesById(target->speciesId());
            if (!attacker) continue;
            const bool ranged = DamageRules::styleOf(*attacker) == DamageRules::Style::RANGED;
            const float keep = ranged ? CompanionRules::RANGED_RANGE * 0.7f : CompanionRules::ATTACK_RANGE * 0.7f, reach = ranged ? CompanionRules::RANGED_RANGE : CompanionRules::ATTACK_RANGE;
            target->fightToward(companion.center(), keep);
            target->strikeClock += dt;
            const float d2 = Geometry::distance2XZ(target->body.position, companion.body.position);
            if (target->strikeClock >= PACK_STRIKE_DELAY && d2 <= reach * reach && (!ranged || !world.blocked(target->center(), companion.center()))) {
                target->strikeClock = 0.0f;
                strikeCompanion(*target, PACK_DAMAGE_SCALE);
            }
        }
    }

    // ---------------------------------------------------------------- Combate contra un legendario (estatua del inicio)
    static constexpr float LEGEND_HIT = 0.11f;        // fracción de vida del legendario que quita un movimiento de potencia 100 sin ventajas
    static constexpr float LEGEND_ZONE_SCALE = 1.5f;  // lo que pegan sus zonas respecto a un salvaje normal
    bool m_legendCaught = false;                      // el legendario acaba de ser capturado: no se muestra el aviso de que se marcha
    std::vector<int> m_legendList;                    // índices (en data().species) de los legendarios que se pueden invocar

    public:
    std::vector<std::string> storeIncubator() const {
        std::vector<std::string> out;
        for (const EggIncubator::Slot& s : incubator.slots) if (s.busy()) out.push_back(std::to_string(s.itemId) + ":" + std::to_string(s.elapsed));
        return out;
    }
    void restoreIncubator(const std::vector<std::string>& saved) {
        incubator.setup(*m_data);
        for (const std::string& entry : saved) {
            const size_t colon = entry.find(':');
            if (colon == std::string::npos) continue;
            const int id = std::atoi(entry.substr(0, colon).c_str());
            const float elapsed = static_cast<float>(std::atof(entry.substr(colon + 1).c_str()));
            if (const Item* egg = m_data->item(id); egg && egg->category == ItemCategory::EGG) incubator.restore(*egg, elapsed);
        }
    }
    bool nearStatue() const {
        if (inFarm() || battle) return false;
        const float lx = LegendFight::STATUE.x - player.body.position.x, lz = LegendFight::STATUE.z - player.body.position.z;
        return lx * lx + lz * lz <= LegendFight::STATUE_REACH * LegendFight::STATUE_REACH;
    }
    const std::vector<int>& legendList() const { return m_legendList; }
    const PokemonSpecies* legendChoice() const {
        if (m_legendList.empty()) return nullptr;
        return &m_data->species[static_cast<size_t>(m_legendList[static_cast<size_t>(legend.selected) % m_legendList.size()])];
    }
    void legendCycle(int direction) {
        if (m_legendList.empty()) return;
        const int n = static_cast<int>(m_legendList.size());
        legend.selected = ((legend.selected + direction) % n + n) % n;
    }
    // El legendario del combate (nullptr si no hay).
    const CaptureTarget* legendBoss() const { return legend.active ? wild.foe() : nullptr; }

    void startLegend() {
        if (legend.active || battle || m_duelTrainer >= 0 || wild.foeActive()) return;
        const OwnedPokemon* lead = storage.active();
        if (!lead || storage.fainted(*lead)) { showNotice(Notice::INFO, "Tu pokémon no está en condiciones de combatir"); return; }
        const PokemonSpecies* species = legendChoice();
        if (!species) { showNotice(Notice::INFO, "No hay legendarios que invocar"); return; }
        float dx = LegendFight::STATUE.x - player.body.position.x, dz = LegendFight::STATUE.z - player.body.position.z;
        const float length = (std::max)(0.01f, std::sqrt(dx * dx + dz * dz));
        dx /= length; dz /= length;
        const float x = LegendFight::STATUE.x + dx * LegendFight::ARENA_DISTANCE, z = LegendFight::STATUE.z + dz * LegendFight::ARENA_DISTANCE;
        const float y = (std::max)(Physics::World::START_HEIGHT, world.surfaceHeight(x, z));
        const int level = (std::clamp)(lead->level + 8, 40, PlayerProgress::MAX_LEVEL);
        wild.spawnFoe(x, y, z, std::atan2(-dx, -dz), m_data->speciesIndex(species->id), species->id, level);
        if (CaptureTarget* boss = wild.foe()) boss->boss = true;
        legend.begin(m_data->speciesIndex(species->id), level, { x, y, z });
        m_engaged = nullptr;
        showNotice(Notice::INFO, "¡Has invocado a " + species->name + "! Esquiva sus ataques y elige los movimientos de tu pokémon");
        Logger::logInfo("LEGEND", "Invocado " + species->name + " nivel " + std::to_string(level));
    }
    void endLegend(const std::string& text) {
        if (!legend.active) return;
        legend.end();
        wild.dismissFoe();
        if (!text.empty()) showNotice(Notice::INFO, text);
    }

    // El movimiento 'slot' (0..3) del acompañante contra el legendario. Devuelve true si se usó.
    bool legendMove(int slot) {
        CaptureTarget* boss = legend.active ? wild.foe() : nullptr;
        OwnedPokemon* mine = storage.activeMut();
        if (!boss || !mine || storage.fainted(*mine) || slot < 0 || slot >= 4 || legend.cooldown[static_cast<size_t>(slot)] > 0.0f || legend.busy > 0.0f || legend.surrendered) return false; // un solo movimiento a la vez (con una pausa mínima entre ellos)
        const Move* move = m_data->move(mine->moves[static_cast<size_t>(slot)]);
        const PokemonSpecies* me = m_data->speciesById(mine->speciesId);
        const PokemonSpecies* foe = m_data->speciesById(boss->speciesId());
        if (!move || !me || !foe) return false;
        legend.busy = LegendFight::MOVE_LOCK;
        if (!move->damaging()) { // movimiento de estado: se protege un momento
            legend.shield = LegendFight::SHIELD_SECONDS;
            legend.cooldown[static_cast<size_t>(slot)] = 7.0f;
            showNotice(Notice::INFO, me->name + " usa " + move->name + ": se protege");
            return true;
        }
        const float effectiveness = m_data->typeChart.multiplier(move->typeId, foe->types);
        legend.cooldown[static_cast<size_t>(slot)] = (std::min)(4.5f, 1.2f + static_cast<float>(move->power) / 70.0f);
        strikes.push_back({ companion.center(), boss->center(), move->typeId, true, 0.0f });
        if (effectiveness <= TypeChart::IMMUNE) { showNotice(Notice::INFO, "No afecta a " + foe->name); return true; }
        const bool stab = std::find(me->types.begin(), me->types.end(), move->typeId) != me->types.end();
        const float levelFactor = (std::clamp)(std::sqrt(static_cast<float>(mine->level) / static_cast<float>((std::max)(1, boss->level()))), 0.6f, 1.6f);
        float fraction = static_cast<float>(move->power) / 100.0f * LEGEND_HIT * effectiveness * (stab ? 1.5f : 1.0f) * levelFactor;
        fraction = (std::max)(0.0f, (std::min)(fraction, boss->hpFraction() - LegendFight::SURRENDER_HP)); // nunca lo derrota: se rinde y se captura
        if (fraction > 0.0f) boss->damage(fraction);
        boss->addAttacker(storage.activeIndex());
        return true; // el resaltado se queda donde está: el jugador decide cuándo cambiar de movimiento
    }
    public:

    void updateLegend(float dt) {
        if (!legend.active) return;
        CaptureTarget* boss = wild.foe();
        if (!boss || !wild.foeActive()) { endLegend(wild.foeActive() || m_legendCaught ? std::string() : std::string("El legendario ya no está")); m_legendCaught = false; return; }
        const float cx = boss->body.position.x - legend.origin.x, cz = boss->body.position.z - legend.origin.z;
        const float px = player.body.position.x - legend.origin.x, pz = player.body.position.z - legend.origin.z;
        if (m_respawn > 0.0f || storage.teamWiped() || inFarm() || battle || px * px + pz * pz > LegendFight::END_DISTANCE * LegendFight::END_DISTANCE) { endLegend("El legendario se marcha"); return; }
        (void)cx; (void)cz;
        boss->face(companion.center().x, companion.center().z);
        const PokemonSpecies* species = m_data->speciesById(boss->speciesId());
        if (!legend.surrendered && boss->hpFraction() <= LegendFight::SURRENDER_HP + 0.001f) {
            legend.surrendered = true;
            if (inventory.add(LegendFight::HONOR_BALL_ITEM, 10)) { showNotice(Notice::INFO, "Has derrotado a " + (species ? species->name : std::string("el legendario")) + ": recibes 10 Honor Ball"); }
        }
        const int typeId = species && !species->types.empty() ? species->types.front() : -1;
        legend.update(dt, boss->hpFraction(), typeId, companion.center(), boss->center(), [&](const LegendFight::Zone& zone) {
            const DirectX::XMFLOAT3 at = { zone.center.x, boss->center().y, zone.center.y };
            if (zone.shape == LegendFight::Zone::Shape::CIRCLE) strikes.push_back({ boss->center(), at, zone.typeId, true, 0.0f });
            const DirectX::XMFLOAT3 mine = companion.center();
            if (storage.active() && zone.contains(mine.x, mine.z)) strikeCompanion(*boss, LEGEND_ZONE_SCALE);
        });
    }

    void endDuel(bool won) {
        if (m_duelTrainer < 0) return;
        Trainer& trainer = trainers[m_duelTrainer];
        trainer.busy = false;
        m_duelTrainer = -1;
        m_duelNext = false;
        wild.dismissFoe();
        m_engaged = nullptr;
        if (won) showNotice(Notice::INFO, "¡Has derrotado a " + trainer.name + "!");
    }

    // Termina el combate por turnos: PS y PP vuelven a los pokémon del jugador y los que combatieron ganan experiencia si ganó.
    void finishBattle() {
        CRASH_SCOPE();
        if (!battle) return;
        Logger::logInfo("BATTLE", std::string("Termina el combate: ") + (battle->outcome() == Battle::Outcome::WON ? "victoria" : battle->outcome() == Battle::Outcome::LOST ? "derrota" : "sin resultado") + " | rivales derrotados=" + std::to_string(battle->defeatedLevels().size()));
        battle->restoreForms();
        for (const BattleRules::Fighter& f : battle->playerTeam()) {
            OwnedPokemon* owned = storage.mutableAt(true, f.source);
            if (!owned) continue;
            owned->hp = f.hp;
            owned->pp = f.pp;
        }
        // Sin dinero ni premios: cada pokémon cobra lo que ganó al derrotar rivales (ya repartido entre los que seguían en pie) y el jugador, la suya.
        std::string text;
        for (const BattleRules::Fighter& f : battle->playerTeam()) {
            if (f.xpGain <= 0 || storage.team()[static_cast<size_t>(f.source)].level >= progress.levelCap()) continue; // al nivel máximo no gana experiencia
            const PokemonStorage::XpResult result = storage.addXp(f.source, f.xpGain, progress.levelCap());
            text += (text.empty() ? "" : "  ") + f.name + " +" + std::to_string(f.xpGain) + " PX";
            if (result.levels > 0) text += " (Nv. " + std::to_string(storage.team()[static_cast<size_t>(f.source)].level) + ")";
        }
        int playerGain = 0;
        for (const int foeLevel : battle->defeatedLevels()) playerGain += ExperienceRules::playerXp(foeLevel, progress.level());
        if (playerGain > 0) {
            text += (text.empty() ? "" : "  ") + std::string("Tú +") + std::to_string(playerGain) + " PX";
            if (progress.addXp(playerGain) > 0) text += " (Nv. " + std::to_string(progress.level()) + ")";
        }
        if (m_battleTrainer >= 0 && battle->outcome() == Battle::Outcome::WON && trainers[m_battleTrainer].gym && progress.addNextBadge()) { // cada victoria sobre un líder da una medalla más
            Logger::logInfo("BATTLE", "Medalla de gimnasio de " + trainers[m_battleTrainer].name + " | medallas=" + std::to_string(progress.badges()) + " | nivel máximo=" + std::to_string(progress.levelCap()));
            text += (text.empty() ? "" : "  ") + std::string("¡Medalla de gimnasio! Nivel máximo ") + std::to_string(progress.levelCap());
        }
        if (!text.empty()) showNotice(Notice::REWARD, text);
        if (m_battleTrainer >= 0) {
            trainers[m_battleTrainer].busy = false;
            trainers[m_battleTrainer].body.position = m_trainerHome;
        }
        player.body.position = m_battleOrigin;
        player.body.velocity = { 0.0f, 0.0f, 0.0f };
        m_battleTrainer = -1;
        battle.reset();
    }

    // Movimientos nuevos: cada uno que un pokémon desbloquea se avisa ("puede aprender"); el jugador lo pone desde la edición de movimientos (nunca durante un combate).
    void updateLearning() {
        if (battle) return;
        for (const auto& entry : storage.m_learnedNow) {
            const PokemonSpecies* species = m_data->speciesById(entry.first);
            const Move* move = m_data->move(entry.second);
            if (species && move) showNotice(Notice::INFO, species->name + " puede aprender " + move->name);
        }
        storage.m_learnedNow.clear();
    }

    // --- Tienda: vende todo lo relacionado con los pokémon (apartado "Pokémon" de la mochila) que tenga precio de compra. Un precio de compra 0 lo
    // deja fuera (Honor Ball, Shiny Ball...): se decide en la base de datos, no aquí. ---
    std::vector<const Item*> shopStock() const {
        std::vector<const Item*> stock;
        for (const Item& item : m_data->items) {
            if (item.buyPrice <= 0) continue;
            for (const ItemCategoryInfo& category : m_data->categories) {
                if (category.id != item.categoryId) continue;
                if (m_shopSeeds ? category.name == "Semillas" : category.section == "Pokémon") stock.push_back(&item); // la tienda de la base solo vende semillas
                break;
            }
        }
        return stock;
    }
    // Qué admite cada tienda al vender: la de la base solo los productos de sus mesas (madera, minerales y cultivos); la del tendero, todo lo demás.
    // --- Tablón de encargos de la base: pedidos al azar (según el nivel de la base) que se entregan con materiales de la mochila ---
    struct Order { int itemId = -1; int quantity = 0; int reward = 0; };
    static constexpr int ORDER_SLOTS = 3;
    std::vector<Order> orders;
    bool boardRequested = false;

    void refillOrders() {
        std::vector<const BaseOrderType*> pool;
        for (const BaseOrderType& type : m_data->baseOrders) if (type.minBaseLevel <= home.level && m_data->materialItem(type.materialId)) pool.push_back(&type);
        for (int guard = 0; guard < 40 && static_cast<int>(orders.size()) < ORDER_SLOTS && !pool.empty(); ++guard) {
            const BaseOrderType& type = *pool[static_cast<size_t>(RandomUtil::integer(0, static_cast<int>(pool.size()) - 1))];
            const Item* item = m_data->materialItem(type.materialId);
            bool taken = false;
            for (const Order& o : orders) taken = taken || o.itemId == item->id;
            if (taken && pool.size() > orders.size()) continue; // no repite material mientras haya otros
            Order order;
            order.itemId = item->id;
            order.quantity = RandomUtil::integer(type.minQty, type.maxQty);
            order.reward = (std::max)(20, static_cast<int>(std::lround(static_cast<float>(order.quantity * (std::max)(item->sellPrice, 4)) * m_data->setting("order.reward_factor", 1.8f))));
            orders.push_back(order);
        }
    }
    bool orderReady(int index) const { return index >= 0 && index < static_cast<int>(orders.size()) && inventory.count(orders[static_cast<size_t>(index)].itemId) >= orders[static_cast<size_t>(index)].quantity; }
    bool completeOrder(int index) {
        if (!orderReady(index)) return false;
        const Order order = orders[static_cast<size_t>(index)];
        inventory.take(order.itemId, order.quantity);
        inventory.addMoney(order.reward);
        orders.erase(orders.begin() + index);
        refillOrders();
        showNotice(Notice::REWARD, "Encargo entregado: +" + std::to_string(order.reward) + " pokémonedas");
        return true;
    }
    bool shopIsBoard() const { return m_boardOpen; }

    bool shopIsBase() const { return m_shopSeeds; }
    bool shopCanSell(const Item& item) const {
        std::string category;
        for (const ItemCategoryInfo& c : m_data->categories) if (c.id == item.categoryId) { category = c.name; break; }
        const bool farmGoods = category == "Madera" || category == "Minerales" || category == "Cultivos";
        return m_shopSeeds ? farmGoods : !(farmGoods || category == "Semillas");
    }
    // Compra 'quantity' unidades (o las que alcance el dinero). Devuelve el texto del resultado ("" si no pudo comprar nada).
    std::string shopBuy(int itemId, int quantity) {
        const Item* item = m_data->item(itemId);
        if (!item || item->buyPrice <= 0 || quantity <= 0) return {};
        const int units = (std::min)(quantity, inventory.money() / item->buyPrice);
        if (units <= 0) return {};
        inventory.add(itemId, units);
        inventory.addMoney(-units * item->buyPrice);
        std::string text = std::to_string(units) + "x " + m_data->itemName(*item) + " comprado";
        const ShopRules::Gift gift = ShopRules::giftFor(*m_data, *item, units, m_shopBought[itemId]);
        if (gift.reward && gift.count > 0) {
            const Item* prize = m_data->rewardItem(*gift.reward);
            if (prize) giveReward(prize->id, gift.count * RewardRules::quantity(*gift.reward)); // un solo aviso con el total regalado
            else for (int i = 0; i < gift.count; ++i) giveEntry(*gift.reward);
            text += " (¡y " + std::to_string(gift.count * RewardRules::quantity(*gift.reward)) + "x " + (prize ? m_data->itemName(*prize) : std::string("regalo")) + " de regalo!)";
        }
        return text;
    }
    // Lo que regala la tienda por esta compra, para avisar antes de comprar: "1x Honor Ball de regalo por cada 10 (llevas 3)". Vacío si el objeto no regala nada.
    std::string shopGiftText(int itemId, int quantity) const {
        const Item* item = m_data->item(itemId);
        if (!item || item->giftEvery <= 0 || item->giftRewardId < 0) return {};
        const RewardEntry* reward = nullptr;
        for (const RewardEntry& entry : m_data->rewards) if (entry.groupId == item->giftRewardId) { reward = &entry; break; }
        const Item* prize = reward ? m_data->rewardItem(*reward) : nullptr;
        if (!prize) return {};
        const auto have = m_shopBought.find(itemId);
        const int carried = have == m_shopBought.end() ? 0 : have->second;
        const int count = (carried + (std::max)(0, quantity)) / item->giftEvery;
        return "Regalo: 1x " + m_data->itemName(*prize) + " por cada " + std::to_string(item->giftEvery) + " compradas  (con esta compra: " + std::to_string(count) + ")";
    }

    // --- Zona de combate por turnos: un círculo en el suelo junto al inicio. El entrenador está en un punto del borde (por fuera) y el jugador
    // en el opuesto, uno frente al otro; los pokémon pelean en medio. ---
    static constexpr float ARENA_RADIUS = 10.0f;      // radio de la zona (m)
    static constexpr float DOUBLES_SPREAD = 2.0f;     // en dobles, cada pokémon de un lado se separa así del eje central
    static constexpr float BATTLE_START_ORBIT = -0.45f; // giro inicial de la cámara (rad): detrás de nuestro pokémon, desplazada hacia su derecha
    static constexpr float ARENA_EDGE_GAP = 0.9f;     // el jugador y el entrenador rival están así de lejos del borde, por fuera del círculo y en lados opuestos
    static constexpr float ARENA_POKEMON = 4.0f;      // cada pokémon, así de lejos del centro
    DirectX::XMFLOAT3 arenaCenter() const {
        const float x = ARENA_X, z = ARENA_Z;
        return { x, (std::max)(Physics::World::START_HEIGHT, world.surfaceHeight(x, z)), z };
    }
    // Del jugador hacia el entrenador (unitario, en el plano).
    static DirectX::XMFLOAT3 arenaDirection() { return { 1.0f, 0.0f, 0.0f }; }
    // Dónde está cada entrenador (lado 0 = jugador, 1 = rival) cuando ya han tomado sitio.
    DirectX::XMFLOAT3 arenaStand(int side) const {
        const DirectX::XMFLOAT3 c = arenaCenter(), d = arenaDirection();
        const float r = ARENA_RADIUS + ARENA_EDGE_GAP, k = side == 1 ? r : -r;
        const float x = c.x + d.x * k, z = c.z + d.z * k;
        return { x, (std::max)(c.y, world.surfaceHeight(x, z)), z };
    }

    // Vista del combate por turnos: detrás de nuestro pokémon, mirando hacia el rival.
    // 'slot' = hueco del campo (Battle::slotOf): lado * 2 + posición. En dobles los dos de un lado se reparten a izquierda y derecha.
    DirectX::XMFLOAT3 battleSpot(int slot) const {
        const DirectX::XMFLOAT3 c = arenaCenter(), d = arenaDirection();
        const int side = Battle::sideOf(slot);
        const float k = side == 1 ? ARENA_POKEMON : -ARENA_POKEMON;
        const float lateral = battle && battle->doubles() ? (Battle::posOf(slot) == 0 ? DOUBLES_SPREAD : -DOUBLES_SPREAD) : 0.0f;
        return { c.x + d.x * k - d.z * lateral, c.y, c.z + d.z * k + d.x * lateral };
    }
    // Tiempo y desplazamiento de la embestida del que ataca y el temblor del que recibe (en metros hacia delante y a un lado).
    DirectX::XMFLOAT3 battleOffset(int slot) const {
        const float t = battleFx.time;
        const float dx = std::sin(m_battleYaw), dz = std::cos(m_battleYaw);
        float forward = 0.0f, lateral = 0.0f;
        if (battleFx.attacker == slot) forward = (Battle::sideOf(slot) == 0 ? 1.0f : -1.0f) * 1.4f * std::sin((std::min)(t / 0.35f, 1.0f) * 3.14159265f);
        else if (battleFx.hit && battleFx.target == slot && t > 0.25f && t < 0.75f) lateral = 0.18f * std::sin((t - 0.25f) * 60.0f);
        return { dx * forward + dz * lateral, 0.0f, dz * forward - dx * lateral };
    }
    // Cámara del combate por turnos: de lado a la línea de los pokémon (el nuestro a la izquierda, el rival a la derecha) y se puede girar
    // alrededor de la zona de combate (battleOrbit) y subir o bajar.
    void battleOrbit(float yawDelta, float tiltDelta) {
        m_battleOrbit += yawDelta;
        m_battleTilt = (std::clamp)(m_battleTilt + tiltDelta, 0.05f, 1.0f);
    }
    DirectX::XMMATRIX battleView() const {
        const DirectX::XMFLOAT3 c = arenaCenter(), d = arenaDirection();
        const float yaw = std::atan2(d.x, d.z) + m_battleOrbit; // 0 = mirando desde detrás de nuestro lado hacia el rival
        const float dx = std::sin(yaw), dz = std::cos(yaw);
        const float dist = ARENA_RADIUS - 0.5f, height = 1.6f + 6.5f * m_battleTilt; // siempre desde el borde del círculo; la inclinación solo la sube o baja
        const DirectX::XMFLOAT3 eye = { c.x - dx * dist, c.y + height, c.z - dz * dist };
        const DirectX::XMFLOAT3 at = { c.x, c.y + 0.7f, c.z };
        return DirectX::XMMatrixLookAtLH(DirectX::XMLoadFloat3(&eye), DirectX::XMLoadFloat3(&at), DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
    }
    // En dobles: ¿el pokémon del hueco 0 de cada lado se ve a la izquierda de la pantalla? (depende de cómo se haya girado la cámara)
    bool battleFirstOnLeft() const {
        const DirectX::XMFLOAT3 d = arenaDirection();
        const float yaw = std::atan2(d.x, d.z) + m_battleOrbit;
        return (-d.z * std::cos(yaw) - d.x * std::sin(yaw)) <= 0.01f; // el hueco 0 está a la izquierda (visto desde nuestro lado) y la cámara puede girarse
    }
    float battleYaw() const { return m_battleYaw; }
    int battleTrainer() const { return m_battleTrainer; }
    DirectX::XMFLOAT3 battleHand(int side) const { const DirectX::XMFLOAT3 stand = arenaStand(side); return { stand.x, stand.y + 1.3f, stand.z }; }
    void advanceBattleFx(float dt) {
        CRASH_SCOPE();
        battleFx.time += dt;
        if (battle) for (int slot = 0; slot < Battle::SLOTS; ++slot) {
            if (!m_battleBalls[slot].active()) continue;
            const DirectX::XMFLOAT3 spot = battleSpot(slot);
            m_battleBalls[slot].update(dt, { spot.x, spot.y + 1.6f, spot.z }, battleHand(Battle::sideOf(slot)));
        }
        if (battle) player.face(std::atan2(arenaStand(1).x - arenaStand(0).x, arenaStand(1).z - arenaStand(0).z)); // el jugador mira al rival
        if (!battle || m_battleSlide >= 1.0f) return;
        // Durante la pantalla de carga el entrenador y el jugador caminan hasta sus sitios del borde (con suavizado).
        m_battleSlide = (std::min)(1.0f, m_battleSlide + dt / BATTLE_SLIDE_TIME);
        const float e = m_battleSlide * m_battleSlide * (3.0f - 2.0f * m_battleSlide);
        const DirectX::XMFLOAT3 mine = arenaStand(0), theirs = arenaStand(1);
        player.body.position = { m_battleOrigin.x + (mine.x - m_battleOrigin.x) * e, m_battleOrigin.y + (mine.y - m_battleOrigin.y) * e, m_battleOrigin.z + (mine.z - m_battleOrigin.z) * e };
        if (m_battleTrainer >= 0) trainers[m_battleTrainer].body.position = { m_trainerHome.x + (theirs.x - m_trainerHome.x) * e, m_trainerHome.y + (theirs.y - m_trainerHome.y) * e, m_trainerHome.z + (theirs.z - m_trainerHome.z) * e };
    }
    // Empieza la animación de un mensaje del combate (quién ataca y si llega el golpe).
    void playBattleFx(const Battle::Message& m) {
        CRASH_SCOPE();
        battleFx = { m.attacker, m.target, m.hit, 0.0f };
        if (!battle || (m.animKind != 1 && m.animKind != 2) || m.animSide < 0) return;
        const int slot = m.animSide, side = Battle::sideOf(slot);
        const DirectX::XMFLOAT3 hand = battleHand(side);
        int ball = battle->occupied(slot) ? rivalBall(battle->fighter(slot).speciesId, slot) : 1; // los del jugador, con la pokéball de cada uno; los del rival, la que encaja con su pokémon
        if (side == 0 && battle->occupied(slot)) if (const OwnedPokemon* owned = storage.mutableAt(true, battle->fighter(slot).source)) ball = owned->ballId;
        const bool release = m.animKind == 2;
        m_battleBalls[slot].start(release ? BallTransfer::Mode::RELEASE : BallTransfer::Mode::ABSORB, m_battleYaw + (side == 0 ? 0.0f : 3.14159265f), hand, ball);
        Sound::emit(release ? Sound::Sfx::BALL_RELEASE : Sound::Sfx::BALL_RECALL, hand);
    }
    // Pokéball de un pokémon de entrenador: la que tendría sentido llevar según lo difícil que es de capturar (ratio de la especie). Un pokémon sin variocolor
    // nunca lleva Shiny Ball; los fáciles van en Poké Ball, los difíciles en Ultra o Honor Ball. Es estable para una especie y un hueco (ids de pokeball.hpp).
    int rivalBall(int speciesId, int salt, bool shiny = false) const {
        if (shiny) return 5;
        const PokemonSpecies* species = m_data->speciesById(speciesId);
        const int rate = species ? species->catchRate : 45;
        const unsigned pick = static_cast<unsigned>(speciesId * 31 + salt * 17) % 4u; // variedad sin azar entre fotogramas
        if (rate >= 150) return pick == 0 ? 2 : 1;       // fáciles: casi siempre Poké Ball
        if (rate >= 75) return pick < 2 ? 2 : 1;         // normales: Super o Poké Ball
        if (rate >= 25) return pick == 0 ? 2 : 3;        // difíciles: Ultra (o Super)
        return pick == 0 ? 3 : 6;                        // legendarios y similares: Honor Ball (o Ultra)
    }
    const BallTransfer* trainerBall() const { return m_trainerBall.active() ? &m_trainerBall : nullptr; }
    const BallTransfer* battleBall(int slot) const { return m_battleBalls[slot].active() ? &m_battleBalls[slot] : nullptr; }

    private:

    static constexpr int DUEL_POKEMON = 2;
    static constexpr float DUEL_PAUSE = 0.35f;
    static constexpr float BATTLE_SLIDE_TIME = 1.8f; // lo que tardan en colocarse (menos que la pantalla de carga)
    static constexpr float ARENA_X = -3.0f, ARENA_Z = 17.5f; // centro de la zona: al sur de los entrenadores
    DirectX::XMFLOAT3 m_trainerHome = {};
    std::map<int, int> m_shopBought; // unidades compradas de cada objeto que aún no han dado regalo
    float m_battleSlide = 1.0f;
    BallTransfer m_battleBalls[Battle::SLOTS]; // pokéballs de los pokémon que salen o vuelven en el combate por turnos
    float m_battleOrbit = 0.0f, m_battleTilt = 0.35f; // giro y altura de la cámara del combate
    static constexpr float DUEL_LEASH = 9.0f; // metros máximos entre un pokémon del duelo en tiempo real y su entrenador
    BallTransfer m_trainerBall; // pokéball del entrenador al sacar a su pokémon en un duelo en tiempo real
    int m_trainerBase = 10; // nivel general de los pokémon del entrenador al que se reta (rollTrainerLevel)
    int m_duelTrainer = -1;
    int m_duelLeft = 0;
    float m_duelPause = 0.0f;
    bool m_duelNext = false;
    int m_battleTrainer = -1;
    DirectX::XMFLOAT3 m_battleOrigin = {};
    float m_battleYaw = 0.0f;
    CaptureTarget* m_engaged = nullptr; // salvaje al que el acompañante está atacando ahora
    float m_captureRest = 0.0f; // descanso del acompañante entre ataques en modo captura
    bool m_collecting = false;
    int m_taskNode = -1; // índice del nodo que el acompañante ha empezado a extraer (-1 = ninguno)
    float m_holdClock = 0.0f;
    struct PendingPotion { const TrainingItem* type = nullptr; int uid = 0; float wait = 0.0f; } m_pendingPotion; // poción o revivir a la espera de que el pokémon salga
    int m_itemEvolveUid = 0;   // pokémon que evoluciona por un objeto y aún no ha hecho el efecto (0 = ninguno)
    int m_shownUid = 0;        // pokémon (uid y especie) que está fuera o saliendo
    int m_shownSpecies = -1;
    int m_missingSkill = -1;   // habilidad que falta para el recurso cercano (-1 = ninguna)
    DirectX::XMFLOAT3 m_missingPos = {};
    int m_missingLevel = 0;    // nivel que exige ese recurso
    Interaction m_interaction; // lo que el jugador puede usar ahora mismo (cofre o recurso cercano)
    DirectX::XMFLOAT3 m_home = {};         // dónde reaparece el jugador al quedarse sin vida
    int m_pool = -1;         // charca termal en la que está (-1 = ninguna)
    float m_poolTime = 0.0f;   // segundos en esa charca
    bool m_concealed = false;              // el jugador está oculto entre matorrales: los pokémon no lo han detectado (sigilo)
    const CaptureTarget* m_weakSeen = nullptr;
    float m_weakAge = 0.0f;
    bool m_weakExpired = false;
    float m_fruitTimer = 6.0f;
    int m_fruitId = 0;
    float m_forageTimer = 2.0f;
    std::vector<Forager> m_foragers;
    std::vector<char> m_sandHabitats;
    const CaptureTarget* m_weak = nullptr; // salvaje debilitado por el acompañante que se puede capturar ahora (Interaction::WEAKENED)
    bool m_glows = false;  // algún pokémon del equipo tiene Bioluminiscencia: el jugador brilla en la oscuridad
    bool m_aiming = false; // modo lanzamiento (clic derecho) o L2 mantenido
    bool m_wasAiming = false; // el fotograma anterior estaba en modo captura (para elegir la primera pokéball al entrar)
    float m_lockHidden = 0.0f; // segundos que lleva tapado el pokémon fijado
    CaptureTarget* m_aimTarget = nullptr;  // pokémon al que apunta la cruceta dentro del alcance
};
