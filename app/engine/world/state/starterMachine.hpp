#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include <DirectXMath.h>
#include "../../physics/physicsWorld.hpp"
#include "../../../models/gameData.hpp"
#include "../../../utils/core/randomUtil.hpp"

// La máquina de iniciales del punto de partida: una plataforma redonda con una cúpula de cristal y una starterball por cada inicial (especies con starter en la base
// de datos), colocadas sin tocarse (la disposición se calcula sola según cuántas haya). Entrenadores distintos van llegando, cogen una al azar, se marchan y desaparecen,
// hasta que el jugador habla con el Profesor Oak: entonces dejan de venir y Oak deja elegir entre las que quedan. Si ya no queda ninguna, el jugador llega tarde: Oak
// cuenta que dejó dos pokéballs de emergencia (tabla starter_fallback: Pichu y Eevee) en un compartimento secreto, que se abre en el centro de la máquina.
// La máquina muestra solo SHOWN starterballs representativas (habrá muchos iniciales y no cabrían); el resto sigue en 'balls' y se ofrece al hablar con Oak.
// Los entrenadores aparecen lejos y fuera de la vista del jugador, CAMINAN hasta la máquina, cogen una, CAMINAN de vuelta y solo desaparecen cuando el jugador ya no los ve.
// Los tiempos son ajustes (tabla game_setting). Lógica pura (sin dibujo ni interfaz): la escena la actualiza, el renderizador la dibuja y la interfaz de Oak la consulta.
class StarterMachine {
    public:
    static constexpr float WALK_SPEED = 2.4f;
    static constexpr float EMERGE_SECONDS = 2.6f;   // lo que tarda en abrirse el compartimento y subir las pokéballs de reserva
    static constexpr float BALL_RADIUS = 0.15f;     // radio nativo de la starterball (Pokeball::RADIUS): se dibuja a escala 1
    static constexpr int SHOWN = 3;                 // starterballs representativas que se ven en la máquina
    static constexpr float SIGHT = 70.0f;           // más allá de esta distancia el jugador no ve a nadie
    static constexpr float SIGHT_HALF_ANGLE = 1.05f; // medio ángulo (rad) del cono de visión que se considera "a la vista" (algo más ancho que la cámara)
    static constexpr float NEAR_VIEW = 7.0f;        // a menos de esto se ve en cualquier dirección (la cámara orbita)
    static constexpr float TAKE_SECONDS = 1.3f;     // lo que tarda en coger la starterball
    static constexpr float PITCH = BALL_RADIUS * 2.0f * 1.4f; // distancia mínima entre los centros de dos pokéballs (no se tocan)
    static constexpr float DECK_HEIGHT = 1.12f;     // altura de la plataforma donde se apoyan las pokéballs
    static constexpr float NPC_WIDTH = 0.5f, NPC_HEIGHT = 1.9f;
    static constexpr DirectX::XMFLOAT3 POSITION = { 5.6f, Physics::World::START_HEIGHT, 4.6f };

    enum class Npc { AWAY, WALK_IN, TAKE, WALK_OUT, GONE }; // AWAY: no hay entrenador a la vista; GONE: ya no vienen más (el jugador habló con Oak o terminó la elección)

    std::vector<int> balls;        // especies cuyas pokéballs siguen en la máquina
    std::vector<int> taken;        // las que se han llevado los entrenadores
    DirectX::XMFLOAT3 npc = POSITION;
    DirectX::XMFLOAT3 npcOutfit = { 0.2f, 0.6f, 0.35f };
    float npcYaw = 0.0f;
    float npcPhase = 0.0f;         // fase del paso (rad): avanza con la distancia recorrida
    float npcReach = 0.0f;         // 0..1: brazo extendido hacia la máquina al coger la pokéball
    Npc npcState = Npc::AWAY;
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
        m_first = data.setting("starter.npc_first_pick_seconds", 14.0f);
        m_interval = data.setting("starter.npc_pick_interval_seconds", 9.0f);
        m_clock = m_first;
        npcState = Npc::AWAY;
        talked = late = refilled = false;
        emerge = 0.0f;
        open = !balls.empty() || !m_fallback.empty();

        // Compartimento secreto en el centro: cabe la reserva. Las starterballs visibles se colocan en triángulo a su alrededor, fuera del recorrido de las tapas.
        m_reserve = ringSlots(static_cast<int>(m_fallback.size()), 0.0f);
        float reserveReach = 0.0f;
        for (const DirectX::XMFLOAT2& r : m_reserve) reserveReach = (std::max)(reserveReach, (std::max)(std::abs(r.x), std::abs(r.y)));
        m_hatchHalf = { reserveReach + BALL_RADIUS + 0.06f, (m_fallback.size() > 2 ? reserveReach : 0.0f) + BALL_RADIUS + 0.05f };
        const float clearZ = m_hatchHalf.y + BALL_RADIUS + 0.05f;              // las dos de atrás quedan a z = -radio/2
        const float ring = (std::max)(PITCH / (2.0f * std::sin(3.14159265f / 3.0f)), 2.0f * clearZ);
        m_slots.clear();
        for (int i = 0; i < SHOWN; ++i) {
            const float angle = 1.57079633f + 2.0943951f * static_cast<float>(i);
            m_slots.push_back({ std::cos(angle) * ring, std::sin(angle) * ring });
        }
        float reach = std::sqrt(m_hatchHalf.x * m_hatchHalf.x + m_hatchHalf.y * m_hatchHalf.y);
        for (const DirectX::XMFLOAT2& r : m_slots) reach = (std::max)(reach, std::sqrt(r.x * r.x + r.y * r.y) + BALL_RADIUS);
        m_domeRadius = reach + 0.20f;
        m_deckRadius = m_domeRadius + 0.16f;
    }

    // --- Geometría de la máquina (la usa el dibujo y las colisiones) ---
    float domeRadius() const { return m_domeRadius; }
    float deckRadius() const { return m_deckRadius; }
    const DirectX::XMFLOAT2& hatchHalf() const { return m_hatchHalf; }
    // Las starterballs que se ven ahora en la máquina (con la reserva abierta, las de reserva).
    std::vector<int> shown() const {
        if (refilled) return balls;
        std::vector<int> out;
        for (const int id : m_shown) if (id >= 0) out.push_back(id);
        return out;
    }
    // El jugador y su cámara: de ahí sale qué se considera "a la vista" y la altura del suelo por donde caminan los entrenadores. La escena lo llama cada fotograma.
    void observe(const Physics::World& world, float x, float z, float cameraYaw) { m_world = &world; m_viewX = x; m_viewZ = z; m_viewYaw = cameraYaw; m_hasView = true; }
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
        if (npcVisible()) boxes.push_back({ { npc.x, npc.y + NPC_HEIGHT * 0.5f, npc.z }, { NPC_WIDTH * 0.5f, NPC_HEIGHT * 0.5f, NPC_WIDTH * 0.5f } });
        return boxes;
    }
    bool npcVisible() const { return npcState == Npc::WALK_IN || npcState == Npc::TAKE || npcState == Npc::WALK_OUT; }
    float npcWalking() const { return npcState == Npc::WALK_IN || npcState == Npc::WALK_OUT ? 1.0f : 0.0f; }

    void update(float dt) {
        if (!open) return;
        if (refilled && emerge < 1.0f) emerge = (std::min)(1.0f, emerge + dt / EMERGE_SECONDS);
        if (npcState == Npc::GONE) return;
        if (talked) { // Oak ya habló: el entrenador que quedaba se va y no vienen más
            if (npcState == Npc::WALK_IN || npcState == Npc::TAKE) beginExit();
            if (npcState == Npc::AWAY) { npcState = Npc::GONE; return; }
        }
        if (npcState == Npc::AWAY) {
            if (balls.empty()) return;
            m_clock -= dt;
            if (m_clock <= 0.0f && !newTrainer()) m_clock = 0.0f; // si ahora lo verían aparecer, espera a que miren hacia otro lado
        } else if (npcState == Npc::WALK_IN) {
            if (walkTo(m_stand, dt)) { npcState = Npc::TAKE; m_timer = TAKE_SECONDS; npcYaw = std::atan2(POSITION.x - npc.x, POSITION.z - npc.z); }
        } else if (npcState == Npc::TAKE) {
            m_timer -= dt;
            npcReach = (std::min)(1.0f, (std::min)((TAKE_SECONDS - m_timer) * 4.0f, m_timer * 4.0f + 0.4f));
            if (m_timer <= TAKE_SECONDS * 0.5f && !m_took) takeOne();
            if (m_timer <= 0.0f) beginExit();
        } else if (npcState == Npc::WALK_OUT) {
            walkTo(m_exit, dt); // sigue andando por el mismo camino: desaparece solo cuando ya no se ve
            const float dx = npc.x - POSITION.x, dz = npc.z - POSITION.z, d = std::sqrt(dx * dx + dz * dz);
            if ((d > 14.0f && !seen(npc.x, npc.z)) || d > SIGHT) { npcState = Npc::AWAY; m_clock = m_interval; npcReach = 0.0f; }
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
        npcState = Npc::GONE;
    }

    bool offers(int speciesId) const { return talked && std::find(balls.begin(), balls.end(), speciesId) != balls.end(); }
    // Cierra la máquina (la partida ya tiene pokémon inicial: se cargó una guardada).
    void close() { if (open) { open = false; balls.clear(); npcState = Npc::GONE; } }

    private:
    std::vector<int> m_fallback;
    std::array<int, SHOWN> m_shown = { -1, -1, -1 };
    const Physics::World* m_world = nullptr;
    float m_viewX = 0.0f, m_viewZ = 0.0f, m_viewYaw = 0.0f, m_timer = 0.0f;
    bool m_hasView = false, m_took = false;
    std::vector<DirectX::XMFLOAT2> m_slots, m_reserve;
    DirectX::XMFLOAT2 m_hatchHalf = { 0.7f, 0.4f };
    float m_domeRadius = 1.6f, m_deckRadius = 1.9f;
    float m_first = 14.0f, m_interval = 9.0f, m_clock = 14.0f;
    DirectX::XMFLOAT3 m_stand = POSITION, m_exit = POSITION;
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

    // ¿Lo vería el jugador en (x, z)? Cerca, siempre; lejos, solo dentro del cono de la cámara y de la distancia de visión.
    bool seen(float x, float z) const {
        if (!m_hasView) return false;
        const float dx = x - m_viewX, dz = z - m_viewZ, d = std::sqrt(dx * dx + dz * dz);
        if (d < NEAR_VIEW) return true;
        if (d > SIGHT) return false;
        float diff = std::atan2(dx, dz) - m_viewYaw;
        while (diff > 3.14159265f) diff -= 6.28318531f;
        while (diff < -3.14159265f) diff += 6.28318531f;
        return std::abs(diff) < SIGHT_HALF_ANGLE;
    }

    // Un entrenador nuevo: aspecto distinto cada vez. Aparece en un punto lejano que el jugador no ve (primero por el sureste, por donde está el camino) y camina hasta la máquina.
    // Devuelve false si todos los puntos candidatos están ahora a la vista.
    bool newTrainer() {
        float angle = 0.0f, dist = 0.0f;
        bool found = false;
        for (int attempt = 0; attempt < 40 && !found; ++attempt) {
            angle = attempt < 20 ? RandomUtil::range(0.15f, 1.45f) : RandomUtil::range(0.0f, 6.2831853f);
            dist = RandomUtil::range(24.0f, 32.0f);
            const float x = POSITION.x + std::sin(angle) * dist, z = POSITION.z + std::cos(angle) * dist;
            if (seen(x, z)) continue;
            if (m_world && m_world->waterLevel(x, z) > m_world->groundHeight(x, z) + 0.3f) continue; // sin agua
            found = true;
        }
        if (!found) return false;
        static const DirectX::XMFLOAT3 OUTFITS[] = { { 0.85f, 0.25f, 0.25f }, { 0.25f, 0.45f, 0.90f }, { 0.25f, 0.70f, 0.35f }, { 0.90f, 0.70f, 0.20f }, { 0.60f, 0.30f, 0.80f },
                                                      { 0.95f, 0.50f, 0.20f }, { 0.20f, 0.75f, 0.75f }, { 0.90f, 0.40f, 0.65f }, { 0.35f, 0.35f, 0.40f }, { 0.55f, 0.80f, 0.25f } };
        constexpr int COUNT = static_cast<int>(sizeof(OUTFITS) / sizeof(OUTFITS[0]));
        int pick = RandomUtil::integer(0, COUNT - 1);
        if (pick == m_lastOutfit) pick = (pick + 1 + RandomUtil::integer(0, COUNT - 2)) % COUNT;
        m_lastOutfit = pick;
        npcOutfit = OUTFITS[pick];
        const float sx = POSITION.x + std::sin(angle) * dist, sz = POSITION.z + std::cos(angle) * dist;
        npc = { sx, groundAt(sx, sz), sz };
        const float stand = m_deckRadius + 0.7f;
        m_stand = { POSITION.x + std::sin(angle) * stand, POSITION.y, POSITION.z + std::cos(angle) * stand };
        npcYaw = std::atan2(m_stand.x - npc.x, m_stand.z - npc.z);
        npcPhase = 0.0f;
        npcReach = 0.0f;
        m_took = false;
        npcState = Npc::WALK_IN;
        return true;
    }

    // Coge una starterball (de las que se ven, si hay) y la máquina se rellena con otra representante.
    void takeOne() {
        m_took = true;
        if (balls.empty()) return;
        int pick = -1;
        for (const int id : m_shown) if (id >= 0 && RandomUtil::integer(0, 1) == 0) { pick = id; break; }
        if (pick < 0) pick = balls[static_cast<size_t>(RandomUtil::integer(0, static_cast<int>(balls.size()) - 1))];
        taken.push_back(pick);
        balls.erase(std::remove(balls.begin(), balls.end(), pick), balls.end());
        refreshShown();
    }

    // Se marcha por donde le dé la gana, hacia lejos, andando.
    void beginExit() {
        if (!m_took) takeOne();
        npcReach = 0.0f;
        const float angle = RandomUtil::range(0.0f, 6.2831853f);
        m_exit = { POSITION.x + std::sin(angle) * (SIGHT + 20.0f), POSITION.y, POSITION.z + std::cos(angle) * (SIGHT + 20.0f) };
        // por el lado del que vino si se puede: lo normal es volver por donde llegó
        const float dx = npc.x - POSITION.x, dz = npc.z - POSITION.z, d = (std::max)(0.001f, std::sqrt(dx * dx + dz * dz));
        if (RandomUtil::integer(0, 2) > 0) m_exit = { POSITION.x + dx / d * (SIGHT + 20.0f), POSITION.y, POSITION.z + dz / d * (SIGHT + 20.0f) };
        npcState = Npc::WALK_OUT;
    }

    // Camina hacia 'to' girando poco a poco; la altura sigue al terreno. Devuelve true al llegar.
    bool walkTo(const DirectX::XMFLOAT3& to, float dt) {
        const float dx = to.x - npc.x, dz = to.z - npc.z, d = std::sqrt(dx * dx + dz * dz);
        if (d < 0.08f) return true;
        float diff = std::atan2(dx, dz) - npcYaw;
        while (diff > 3.14159265f) diff -= 6.28318531f;
        while (diff < -3.14159265f) diff += 6.28318531f;
        npcYaw += diff * (std::min)(1.0f, 8.0f * dt);
        const float step = (std::min)(d, WALK_SPEED * dt);
        npc.x += std::sin(npcYaw) * step;
        npc.z += std::cos(npcYaw) * step;
        npc.y = groundAt(npc.x, npc.z);
        npcPhase += step * 3.2f; // un paso cada ~1 m
        const float rx = to.x - npc.x, rz = to.z - npc.z;
        return std::sqrt(rx * rx + rz * rz) < 0.12f;
    }
};
