#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <vector>
#include <DirectXMath.h>
#include "../../physics/physicsWorld.hpp"
#include "../../../models/gameData.hpp"
#include "../../../utils/core/randomUtil.hpp"

// La máquina de iniciales del punto de partida: una plataforma redonda con una cúpula de cristal y una starterball por cada inicial (especies con starter en la base
// de datos), colocadas sin tocarse (la disposición se calcula sola según cuántas haya). Entrenadores distintos van llegando, cogen una al azar, se marchan y desaparecen,
// hasta que el jugador habla con el Profesor Oak: entonces dejan de venir y Oak deja elegir entre las que quedan. Si ya no queda ninguna, el jugador llega tarde: Oak
// cuenta que dejó tres pokéballs de emergencia (tabla starter_fallback: Pichu, Eevee y Riolu) en un compartimento secreto, que se abre en el centro de la máquina.
// La máquina muestra solo SHOWN starterballs representativas (habrá muchos iniciales y no cabrían); el resto sigue en 'balls' y se ofrece al hablar con Oak.
// Los entrenadores (varios a la vez si hace falta) existen en el mundo como cualquier pokémon salvaje: se cargan al entrar en el rango del jugador (LOAD_RANGE) y se descargan al salir de él
// (UNLOAD_RANGE). Entran por el borde del rango, CAMINAN hasta la máquina, cogen una y se marchan caminando, girando y rodeando el terreno, intentando salir del rango del jugador. El contador de
// llegadas es independiente de lo que se vea: si la máquina queda fuera del rango, la starterball se la lleva alguien sin que se cargue nadie.
// Los tiempos son ajustes (tabla game_setting). Lógica pura (sin dibujo ni interfaz): la escena la actualiza, el renderizador la dibuja y la interfaz de Oak la consulta.
class StarterMachine {
    public:
    static constexpr float WALK_SPEED = 5.0f;       // la misma velocidad que el jugador al andar (Player::WALK_SPEED; la escena lo comprueba)
    static constexpr float EMERGE_SECONDS = 2.6f;   // lo que tarda en abrirse el compartimento y subir las pokéballs de reserva
    static constexpr float BALL_RADIUS = 0.15f;     // radio nativo de la starterball (Pokeball::RADIUS): se dibuja a escala 1
    static constexpr int SHOWN = 3;                 // starterballs representativas que se ven en la máquina
    static constexpr float LOAD_RANGE = 85.0f;      // un entrenador entra en el mundo al cruzar este radio alrededor del jugador (el mismo que los pokémon salvajes)
    static constexpr float UNLOAD_RANGE = 95.0f;    // y desaparece al salir de este (el margen evita parpadeos)
    static constexpr float TAKE_SECONDS = 1.3f;     // lo que tarda en coger la starterball
    static constexpr float PITCH = BALL_RADIUS * 2.0f * 1.4f; // distancia mínima entre los centros de dos pokéballs (no se tocan)
    static constexpr float DECK_HEIGHT = 1.12f;     // altura de la plataforma donde se apoyan las pokéballs
    static constexpr float NPC_WIDTH = 0.5f, NPC_HEIGHT = 1.9f;
    static constexpr DirectX::XMFLOAT3 POSITION = { 5.6f, Physics::World::START_HEIGHT, 4.6f };

    // Un entrenador cargado en el mundo.
    struct Visitor {
        enum class State { WALK_IN, TAKE, LEAVE } state = State::WALK_IN;
        DirectX::XMFLOAT3 pos = POSITION;
        Physics::Body body;        // el cuerpo físico: se mueve con el mismo motor que el resto de personajes (terreno, agua, rocas, árboles y demás sólidos)
        float age = 0.0f;          // tiempo desde que llegó (si se atasca demasiado, coge la pokéball y se va)
        DirectX::XMFLOAT3 outfit = { 0.2f, 0.6f, 0.35f };
        float yaw = 0.0f;
        float phase = 0.0f;        // fase del paso (rad): avanza con la distancia recorrida
        float reach = 0.0f;        // 0..1: brazo extendido hacia la máquina al coger la pokéball
        float timer = 0.0f;
        float wander = 0.0f;       // giro extra (rad) con el que se desvía de la línea recta al marcharse; cambia cada pocos segundos
        float wanderClock = 0.0f;
        bool took = false;
        int pet = -1;              // la especie del inicial que cogió: lo sigue (como al jugador) sin hacer nada
        DirectX::XMFLOAT3 petPos = { 0.0f, 0.0f, 0.0f };
        float petYaw = 0.0f;
        float petPhase = 0.0f;     // fase del bamboleo al andar
        bool petOut = false;       // ya salió de su bola
        float walking() const { return state == State::TAKE ? 0.0f : 1.0f; }
    };

    std::vector<int> balls;        // especies cuyas pokéballs siguen en la máquina
    std::vector<int> taken;        // las que se han llevado los entrenadores
    std::vector<Visitor> visitors; // los entrenadores cargados ahora mismo
    std::function<bool(float, float)> walkable; // ¿se puede andar por (x, z)? (la escena pone el mapa jugable)
    bool talked = false;           // el jugador ya habló con Oak
    bool late = false;             // al hablar con Oak no quedaba ninguna
    bool refilled = false;         // ya se abrió el compartimento de reserva
    float emerge = 0.0f;           // 0..1: progreso de la apertura y de la subida de las pokéballs de reserva
    bool open = false;             // la máquina está en juego (hay una partida sin pokémon inicial)

    // Carga las pokéballs de la base de datos, los tiempos de los ajustes y calcula la disposición.
    void setup(const GameData& data) {
        m_fallback = data.starterFallbacks;
        balls.clear();
        taken.clear();
        for (const PokemonSpecies& species : data.species) if (species.starter) balls.push_back(species.id);
        m_shown = { -1, -1, -1 };
        refreshShown();
        m_minWait = data.setting("starter.npc_pick_min_seconds", 5.0f);   // entre un entrenador y el siguiente pasa un tiempo al azar entre estos dos
        m_maxWait = (std::max)(m_minWait, data.setting("starter.npc_pick_max_seconds", 35.0f));
        m_clock = nextWait();
        visitors.clear();
        talked = late = refilled = false;
        emerge = 0.0f;
        open = !balls.empty() || !m_fallback.empty();

        // Compartimento secreto en el centro: cabe la reserva. Las starterballs visibles se colocan en triángulo a su alrededor, fuera del recorrido de las tapas.
        m_reserve = ringSlots(static_cast<int>(m_fallback.size()), 0.0f);
        float reserveReach = 0.0f;
        for (const DirectX::XMFLOAT2& r : m_reserve) reserveReach = (std::max)(reserveReach, (std::max)(std::abs(r.x), std::abs(r.y)));
        m_hatchRadius = reserveReach + BALL_RADIUS + 0.08f;                    // la compuerta es circular y cabe toda la reserva
        const float ring = (std::max)(PITCH / (2.0f * std::sin(3.14159265f / 3.0f)), m_hatchRadius + BALL_RADIUS + 0.06f); // las visibles quedan fuera de la compuerta
        m_slots.clear();
        for (int i = 0; i < SHOWN; ++i) {
            const float angle = 1.57079633f + 2.0943951f * static_cast<float>(i);
            m_slots.push_back({ std::cos(angle) * ring, std::sin(angle) * ring });
        }
        float reach = m_hatchRadius;
        for (const DirectX::XMFLOAT2& r : m_slots) reach = (std::max)(reach, std::sqrt(r.x * r.x + r.y * r.y) + BALL_RADIUS);
        m_domeRadius = reach + 0.20f;
        m_deckRadius = m_domeRadius + 0.16f;
    }

    // --- Geometría de la máquina (la usa el dibujo y las colisiones) ---
    float domeRadius() const { return m_domeRadius; }
    float deckRadius() const { return m_deckRadius; }
    float hatchRadius() const { return m_hatchRadius; } // radio de la compuerta circular del compartimento secreto
    // Las starterballs que se ven ahora en la máquina (con la reserva abierta, las de reserva).
    std::vector<int> shown() const {
        if (refilled) return balls;
        std::vector<int> out;
        for (const int id : m_shown) if (id >= 0) out.push_back(id);
        return out;
    }
    // La posición del jugador (de ella salen el rango de carga de los entrenadores) y el mundo (altura del suelo por donde caminan). La escena lo llama cada fotograma.
    void observe(const Physics::World& world, float x, float z) { m_world = &world; m_viewX = x; m_viewZ = z; m_hasView = true; }
    // Posición (x, z) de una pokéball respecto al centro de la máquina: las de reserva en el compartimento, las demás en su hueco fijo.
    DirectX::XMFLOAT2 slotOf(int speciesId) const {
        if (refilled) for (size_t i = 0; i < m_fallback.size() && i < m_reserve.size(); ++i) if (m_fallback[i] == speciesId) return m_reserve[i];
        for (size_t i = 0; i < m_shown.size() && i < m_slots.size(); ++i) if (m_shown[i] == speciesId) return m_slots[i];
        return { 0.0f, 0.0f };
    }

    // Sólidos: la máquina es redonda, así que se aproxima con franjas (cada una tan ancha como la cuerda del círculo a su altura) y, si hay, el entrenador que pasa.
    std::vector<Physics::World::Box> solids() const {
        std::vector<Physics::World::Box> boxes;
        if (!open && balls.empty()) return boxes;
        constexpr int STRIPS = 7;
        const float r = m_deckRadius + 0.05f, h = DECK_HEIGHT * 0.5f + 0.9f, stripHalf = r / STRIPS;
        for (int i = 0; i < STRIPS; ++i) {
            const float z = -r + stripHalf * (2.0f * static_cast<float>(i) + 1.0f);
            const float farthest = (std::max)(std::abs(z) - stripHalf, 0.0f); // el borde de la franja más lejos del centro marca el ancho
            const float chord = std::sqrt((std::max)(r * r - farthest * farthest, 0.0f));
            boxes.push_back({ { POSITION.x, POSITION.y + h, POSITION.z + z }, { chord, h, stripHalf } });
        }
        return boxes;
    }
    // Los entrenadores que pasan son sólidos como cualquier pokémon o personaje: la escena los añade a la lista de criaturas del mundo.
    std::vector<Physics::World::Box> creatureBoxes() const {
        std::vector<Physics::World::Box> boxes;
        for (const Visitor& v : visitors) boxes.push_back({ { v.pos.x, v.pos.y + NPC_HEIGHT * 0.5f, v.pos.z }, { NPC_WIDTH * 0.5f, NPC_HEIGHT * 0.5f, NPC_WIDTH * 0.5f } });
        return boxes;
    }
    // Posición de una pokéball en el mundo (para elegirla acercándose a ella) y si de verdad está en la máquina ahora.
    DirectX::XMFLOAT3 ballPosition(int speciesId) const {
        const DirectX::XMFLOAT2 slot = slotOf(speciesId);
        return { POSITION.x + slot.x, POSITION.y + DECK_HEIGHT + 0.05f + BALL_RADIUS, POSITION.z + slot.y };
    }

    void update(float dt) {
        if (!open) return;
        if (refilled && emerge < 1.0f) emerge = (std::min)(1.0f, emerge + dt / EMERGE_SECONDS);
        // El contador de llegadas corre siempre (esté el jugador cerca o lejos) hasta que habla con Oak: cada vez que se cumple, un entrenador coge UNA starterball.
        if (!talked && !balls.empty()) {
            m_clock -= dt;
            if (m_clock <= 0.0f) { m_clock = nextWait(); arrival(); }
        }
        for (size_t i = 0; i < visitors.size();) {
            if (updateVisitor(visitors[i], dt)) ++i;
            else visitors.erase(visitors.begin() + static_cast<std::ptrdiff_t>(i));
        }
    }

    // El jugador habla con Oak: los entrenadores dejan de venir. Devuelve true si llega tarde (no queda ninguno).
    bool talkToOak() {
        talked = true;
        late = balls.empty() && !refilled;
        return late;
    }

    // Tras explicar Oak que llega tarde: se abre el compartimento secreto y suben las pokéballs de reserva.
    void refill() {
        if (refilled || !late) return;
        balls = m_fallback;
        refilled = true;
        emerge = 0.0f;
    }

    // El jugador eligió: la máquina se cierra (lo no elegido queda en ella solo como decorado hasta la próxima sesión).
    void choose(int speciesId) {
        balls.erase(std::remove(balls.begin(), balls.end(), speciesId), balls.end());
        refreshShown();
        open = false;
        visitors.clear();
    }

    bool offers(int speciesId) const { return talked && std::find(balls.begin(), balls.end(), speciesId) != balls.end(); }
    // Cierra la máquina (la partida ya tiene pokémon inicial: se cargó una guardada).
    void close() { if (open) { open = false; balls.clear(); visitors.clear(); } }

    private:
    std::vector<int> m_fallback;
    std::array<int, SHOWN> m_shown = { -1, -1, -1 };
    const Physics::World* m_world = nullptr;
    float m_viewX = 0.0f, m_viewZ = 0.0f;
    bool m_hasView = false;
    std::vector<DirectX::XMFLOAT2> m_slots, m_reserve;
    float m_hatchRadius = 0.6f;
    float m_domeRadius = 1.6f, m_deckRadius = 1.9f;
    float m_minWait = 5.0f, m_maxWait = 35.0f, m_clock = 10.0f;
    float nextWait() const { return RandomUtil::range(m_minWait, m_maxWait); }
    int m_lastOutfit = -1;

    // Hueco de cada pokéball: anillos concéntricos alrededor del centro (o en el propio centro si solo hay una). 'inner' = radio mínimo del primer anillo.
    // La distancia entre dos vecinas, en el mismo anillo o en anillos contiguos, nunca baja de PITCH.
    static std::vector<DirectX::XMFLOAT2> ringSlots(int count, float inner) {
        std::vector<DirectX::XMFLOAT2> slots;
        if (count <= 0) return slots;
        if (count == 1 && inner <= 0.0f) return { { 0.0f, 0.0f } };
        constexpr float PI = 3.14159265359f, TWO_PI = 6.28318530718f;
        float radius = 0.0f;
        int ring = 0, remaining = count;
        while (remaining > 0) {
            if (ring == 0) { // primer anillo: el radio justo para que quepan (hasta 7) sin tocarse
                const int first = (std::min)(remaining, 7);
                radius = first <= 1 ? 0.0f : PITCH / (2.0f * std::sin(PI / static_cast<float>(first)));
                radius = (std::max)(radius, inner);
            } else radius += PITCH * 0.92f;
            const int capacity = radius <= 0.0f ? 1 : (std::max)(1, static_cast<int>(std::floor(PI / std::asin((std::min)(1.0f, PITCH / (2.0f * radius))))));
            const int here = (std::min)(remaining, capacity);
            for (int i = 0; i < here; ++i) {
                const float angle = TWO_PI * static_cast<float>(i) / static_cast<float>(here) + ((ring & 1) ? PI / static_cast<float>(here) : 0.0f);
                slots.push_back({ std::cos(angle) * radius, std::sin(angle) * radius });
            }
            remaining -= here;
            ++ring;
        }
        return slots;
    }

    // Rellena los huecos vacíos de la máquina con las que quedan en 'balls' (y vacía los de las que ya no están).
    void refreshShown() {
        for (int& id : m_shown) if (id >= 0 && std::find(balls.begin(), balls.end(), id) == balls.end()) id = -1;
        for (int& id : m_shown) {
            if (id >= 0) continue;
            for (const int candidate : balls) if (std::find(m_shown.begin(), m_shown.end(), candidate) == m_shown.end()) { id = candidate; break; }
        }
    }

    float groundAt(float x, float z) const { return m_world ? m_world->groundHeight(x, z) : POSITION.y; }

    float distanceToPlayer(float x, float z) const { return m_hasView ? std::sqrt((x - m_viewX) * (x - m_viewX) + (z - m_viewZ) * (z - m_viewZ)) : 1.0e9f; }
    bool canWalk(float x, float z) const {
        if (walkable && !walkable(x, z)) return false;
        return !(m_world && m_world->waterLevel(x, z) > m_world->groundHeight(x, z) + 0.3f);
    }
    static float turnToward(float yaw, float goal, float rate) {
        float diff = goal - yaw;
        while (diff > 3.14159265f) diff -= 6.28318531f;
        while (diff < -3.14159265f) diff += 6.28318531f;
        return yaw + diff * (std::min)(1.0f, rate);
    }

    // Llega el momento de que un entrenador coja su inicial. Si la máquina está dentro del rango del jugador, se carga uno que entra por el borde del rango y camina hasta ella
    // (puede haber varios a la vez, según salgan los tiempos al azar); si está lejos, nadie se carga y la starterball se la lleva alguien fuera de la vista.
    int pendingTakers() const { int n = 0; for (const Visitor& v : visitors) if (!v.took) ++n; return n; }
    void arrival() {
        if (distanceToPlayer(POSITION.x, POSITION.z) > LOAD_RANGE) { takeOne(-1, 0.0f, 0.0f); return; } // la máquina está descargada: nadie la ve, se la lleva alguien fuera de la vista
        if (pendingTakers() >= static_cast<int>(balls.size())) { m_clock = 2.0f; return; } // ya vienen tantos como starterballs quedan: no desaparece nada sin que alguien la coja
        for (int attempt = 0; attempt < 40; ++attempt) {
            const float angle = RandomUtil::range(0.0f, 6.2831853f);
            const float x = m_viewX + std::sin(angle) * (LOAD_RANGE - 0.5f), z = m_viewZ + std::cos(angle) * (LOAD_RANGE - 0.5f);
            if (!canWalk(x, z)) continue;
            static const DirectX::XMFLOAT3 OUTFITS[] = { { 0.85f, 0.25f, 0.25f }, { 0.25f, 0.45f, 0.90f }, { 0.25f, 0.70f, 0.35f }, { 0.90f, 0.70f, 0.20f }, { 0.60f, 0.30f, 0.80f },
                                                          { 0.95f, 0.50f, 0.20f }, { 0.20f, 0.75f, 0.75f }, { 0.90f, 0.40f, 0.65f }, { 0.35f, 0.35f, 0.40f }, { 0.55f, 0.80f, 0.25f } };
            constexpr int COUNT = static_cast<int>(sizeof(OUTFITS) / sizeof(OUTFITS[0]));
            int pick = RandomUtil::integer(0, COUNT - 1);
            if (pick == m_lastOutfit) pick = (pick + 1 + RandomUtil::integer(0, COUNT - 2)) % COUNT;
            m_lastOutfit = pick;
            Visitor v;
            v.outfit = OUTFITS[pick];
            v.pos = { x, groundAt(x, z), z };
            v.body.position = v.pos;
            v.body.stickToGround = true;
            v.body.collisionRadius = NPC_WIDTH * 0.5f;
            v.body.collisionHeight = NPC_HEIGHT;
            v.yaw = std::atan2(POSITION.x - x, POSITION.z - z);
            visitors.push_back(v);
            return;
        }
        m_clock = 2.0f; // no se encontró dónde entrar por el borde: se reintenta enseguida (nada desaparece sin entrenador)
    }

    // Un entrenador coge UNA starterball. Mientras quedan más de las que caben en la máquina (SHOWN), se lleva una de las que no se ven (la máquina no cambia);
    // cuando quedan SHOWN o menos, se lleva una de las que se ven (la más cercana a él si está presente) y el hueco queda vacío: solo desaparece lo que alguien coge.
    int takeOne(int, float fromX, float fromZ, bool present = false) {
        if (balls.empty()) return -1;
        std::vector<int> hidden;
        for (const int id : balls) if (std::find(m_shown.begin(), m_shown.end(), id) == m_shown.end()) hidden.push_back(id);
        int pick;
        if (!hidden.empty()) pick = hidden[static_cast<size_t>(RandomUtil::integer(0, static_cast<int>(hidden.size()) - 1))];
        else if (present) {
            float best = 1.0e9f;
            pick = balls.front();
            for (const int id : balls) {
                const DirectX::XMFLOAT2 slot = slotOf(id);
                const float dx = POSITION.x + slot.x - fromX, dz = POSITION.z + slot.y - fromZ, d2 = dx * dx + dz * dz;
                if (d2 < best) { best = d2; pick = id; }
            }
        } else pick = balls[static_cast<size_t>(RandomUtil::integer(0, static_cast<int>(balls.size()) - 1))];
        taken.push_back(pick);
        balls.erase(std::remove(balls.begin(), balls.end(), pick), balls.end());
        refreshShown();
        return pick;
    }

    // Un paso de un entrenador. Devuelve false cuando se descarga (sale del rango del jugador).
    bool updateVisitor(Visitor& v, float dt) {
        v.age += dt;
        const float dPlayer = distanceToPlayer(v.pos.x, v.pos.z);
        if (dPlayer > UNLOAD_RANGE) { // sale del mundo (el jugador se alejó): su starterball se la lleva igualmente, fuera de la vista
            if (!v.took && !talked) takeOne(-1, v.pos.x, v.pos.z);
            return false;
        }
        if (talked && v.state != Visitor::State::LEAVE) { v.state = Visitor::State::LEAVE; v.took = true; v.reach = 0.0f; } // Oak ya habló: se marcha sin coger nada
        const float mx = v.pos.x - POSITION.x, mz = v.pos.z - POSITION.z, dMachine = (std::max)(0.001f, std::sqrt(mx * mx + mz * mz));
        if (v.state == Visitor::State::WALK_IN && v.age > 90.0f) { v.state = Visitor::State::LEAVE; v.reach = 0.0f; v.took = true; } // atascado: se rinde y se marcha sin coger nada
        if (v.state == Visitor::State::WALK_IN) {
            const float stand = m_deckRadius + 0.7f;
            const float tx = POSITION.x + mx / dMachine * stand, tz = POSITION.z + mz / dMachine * stand;
            if (walkStep(v, tx, tz, dt, 0.1f)) { v.state = Visitor::State::TAKE; v.timer = TAKE_SECONDS; v.yaw = std::atan2(-mx, -mz); }
        } else if (v.state == Visitor::State::TAKE) {
            v.timer -= dt;
            v.reach = (std::min)(1.0f, (std::min)((TAKE_SECONDS - v.timer) * 4.0f, v.timer * 4.0f + 0.4f));
            if (v.timer <= TAKE_SECONDS * 0.5f && !v.took) { v.took = true; v.pet = takeOne(-1, v.pos.x, v.pos.z, true); v.petOut = false; }
            if (v.timer <= 0.0f) { v.state = Visitor::State::LEAVE; v.reach = 0.0f; v.wanderClock = 0.0f; }
        } else { // LEAVE: se aleja del jugador (para salir de su rango) girando y esquivando lo que no se puede pisar, no en línea recta
            v.wanderClock -= dt;
            if (v.wanderClock <= 0.0f) { v.wanderClock = RandomUtil::range(2.0f, 5.0f); v.wander = RandomUtil::range(-0.9f, 0.9f); }
            const float px = v.pos.x - m_viewX, pz = v.pos.z - m_viewZ;
            float heading = (std::abs(px) + std::abs(pz) < 0.01f ? v.yaw : std::atan2(px, pz)) + v.wander;
            bool found = false;
            for (int k = 0; k < 9 && !found; ++k) { // si delante no se puede andar, prueba hacia los lados y, al final, hacia el centro del mapa
                const float side = k == 0 ? 0.0f : (k % 2 ? 1.0f : -1.0f) * 0.5f * static_cast<float>((k + 1) / 2);
                const float h = heading + side;
                const float probeX = v.pos.x + std::sin(h) * 3.0f, probeZ = v.pos.z + std::cos(h) * 3.0f;
                if (canWalk(probeX, probeZ) && std::sqrt((probeX - POSITION.x) * (probeX - POSITION.x) + (probeZ - POSITION.z) * (probeZ - POSITION.z)) > m_deckRadius + 0.6f) { heading = h; found = true; }
            }
            if (!found) heading = std::atan2(POSITION.x - v.pos.x, POSITION.z - v.pos.z);
            v.yaw = turnToward(v.yaw, heading, 4.0f * dt);
            const float nx = v.pos.x + std::sin(v.yaw) * WALK_SPEED * dt * 2.0f, nz = v.pos.z + std::cos(v.yaw) * WALK_SPEED * dt * 2.0f;
            if (canWalk(nx, nz)) move(v, std::sin(v.yaw) * WALK_SPEED, std::cos(v.yaw) * WALK_SPEED, dt);
            else v.wander = RandomUtil::range(-1.4f, 1.4f);
        }
        if (v.pet >= 0 && v.state == Visitor::State::LEAVE) { // el inicial que eligió sale de su bola y lo sigue, igual que al jugador: sin hacer nada más
            if (!v.petOut) { v.petOut = true; v.petPos = { v.pos.x - std::sin(v.yaw) * 0.8f, v.pos.y, v.pos.z - std::cos(v.yaw) * 0.8f }; v.petYaw = v.yaw; }
            const float keep = 1.5f;
            const float gx = v.pos.x - std::sin(v.yaw) * keep, gz = v.pos.z - std::cos(v.yaw) * keep;
            const float dx = gx - v.petPos.x, dz = gz - v.petPos.z, d = std::sqrt(dx * dx + dz * dz);
            if (d > 0.05f) {
                const float step = (std::min)(d, (WALK_SPEED * 1.3f * 2.0f * (std::min)(1.0f, d / 1.2f) + 0.3f) * dt);
                v.petPos.x += dx / d * step; v.petPos.z += dz / d * step;
                v.petYaw = turnToward(v.petYaw, std::atan2(dx, dz), 8.0f * dt);
                v.petPhase += step * 6.0f;
            }
            v.petPos.y += (v.pos.y - v.petPos.y) * (std::min)(1.0f, 10.0f * dt);
        }
        // no atraviesa la máquina
        const float ax = v.pos.x - POSITION.x, az = v.pos.z - POSITION.z, ad = std::sqrt(ax * ax + az * az), minD = m_deckRadius + 0.35f;
        if (ad < minD && ad > 0.001f && v.state != Visitor::State::TAKE) { v.pos.x = POSITION.x + ax / ad * minD; v.pos.z = POSITION.z + az / ad * minD; }
        return true;
    }

    // Mueve al entrenador con la física general del mundo (terreno, agua, sólidos) y lo separa de los otros entrenadores (ninguno atraviesa a otro).
    void move(Visitor& v, float vx, float vz, float dt) {
        const float fromX = v.pos.x, fromZ = v.pos.z;
        if (m_world) {
            v.body.position = v.pos;
            v.body.velocity.x = vx;
            v.body.velocity.z = vz;
            m_world->step(v.body, dt);
            v.pos = v.body.position;
        } else { v.pos.x += vx * dt; v.pos.z += vz * dt; }
        constexpr float MIN_GAP = NPC_WIDTH * 1.1f;
        for (const Visitor& other : visitors) {
            if (&other == &v) continue;
            const float ox = v.pos.x - other.pos.x, oz = v.pos.z - other.pos.z, od = std::sqrt(ox * ox + oz * oz);
            if (od < MIN_GAP && od > 0.0001f) { v.pos.x = other.pos.x + ox / od * MIN_GAP; v.pos.z = other.pos.z + oz / od * MIN_GAP; }
        }
        v.body.position = v.pos;
        v.phase += std::sqrt((v.pos.x - fromX) * (v.pos.x - fromX) + (v.pos.z - fromZ) * (v.pos.z - fromZ)) * 3.2f; // un paso cada ~1 m
    }

    // Camina hacia (tx, tz) girando poco a poco; la altura sigue al terreno. Devuelve true al llegar.
    bool walkStep(Visitor& v, float tx, float tz, float dt, float arrive) {
        const float dx = tx - v.pos.x, dz = tz - v.pos.z, d = std::sqrt(dx * dx + dz * dz);
        if (d < arrive) return true;
        v.yaw = turnToward(v.yaw, std::atan2(dx, dz), 8.0f * dt);
        const float speed = (std::min)(WALK_SPEED, d / (std::max)(dt, 0.001f));
        move(v, std::sin(v.yaw) * speed, std::cos(v.yaw) * speed, dt);
        return false;
    }
};
