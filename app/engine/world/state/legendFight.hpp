#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include <DirectXMath.h>
#include "../../physics/physicsWorld.hpp"
#include "../../../utils/core/randomUtil.hpp"

// Combate contra un legendario invocado en la estatua del inicio: mezcla de combate integrado y combate en el mundo.
// El legendario está anclado en su zona de combate (un círculo alrededor del punto donde aparece) y no se mueve de ella. Ataca con ZONAS en el suelo que avisan un momento
// antes de golpear (círculo sobre donde está nuestro pokémon, onda alrededor de él o rayo hacia nosotros); el jugador se mueve y su pokémon lo sigue para esquivarlas. Los
// ataques de nuestro pokémon se eligen en un menú (cada movimiento tiene su tiempo de recarga). Cuando se debilita (se queda sin vida) deja de atacar y puede capturarse con un máximo de CAPTURE_ATTEMPTS pokéballs; si escapa de todas, se marcha.
// Lógica pura (sin dibujo ni interfaz): la escena la actualiza, el renderizador dibuja las zonas y la interfaz muestra el menú.
class LegendFight {
    public:
    static constexpr DirectX::XMFLOAT3 STATUE = { -3.0f, Physics::World::START_HEIGHT, -4.0f }; // la estatua, junto al punto de aparición
    static constexpr float STATUE_REACH = 3.0f;      // a esta distancia (en horizontal) se puede usar
    static constexpr float STATUE_HALF = 0.9f;       // medio lado del pedestal (sólido)
    static constexpr float ARENA_DISTANCE = 9.0f;    // el legendario aparece a esta distancia de la estatua, hacia el lado contrario al jugador
    static constexpr float ARENA_RADIUS = 20.0f;     // su zona de combate
    static constexpr float END_DISTANCE = 75.0f;     // más lejos que esto del centro de la zona, el combate se da por abandonado
    static constexpr int HONOR_BALL_ITEM = 6;    // objeto Honor Ball (tabla item): premio por derrotarlo y pokéball que se elige sola al capturarlo
    static constexpr float SURRENDER_HP = 0.005f;    // vida que le queda al debilitarse (la barra aparece vacía): ya no ataca y se puede capturar
    static constexpr int CAPTURE_ATTEMPTS = 10;      // pokéballs que se pueden gastar con el legendario debilitado
    static constexpr float FIRST_ATTACK = 3.0f;      // segundos hasta el primer ataque
    static constexpr float SHIELD_SECONDS = 2.5f;    // lo que dura la protección de un movimiento de estado

    // Una zona de ataque: avisa durante 'total' segundos y al terminar golpea a lo que haya dentro.
    struct Zone {
        enum class Shape { CIRCLE, NOVA, BEAM } shape = Shape::CIRCLE;
        DirectX::XMFLOAT2 center = {};  // CIRCLE y NOVA: centro; BEAM: origen
        DirectX::XMFLOAT2 dir = { 0.0f, 1.0f }; // BEAM: dirección (unitaria)
        float radius = 3.0f;            // CIRCLE y NOVA: radio; BEAM: semiancho
        float length = 0.0f;            // BEAM: largo
        float age = 0.0f, total = 1.8f;
        int typeId = -1;                // tipo del legendario (color y efectividad)
        float progress() const { return (std::min)(1.0f, age / (std::max)(total, 0.01f)); }
        bool contains(float x, float z) const {
            if (shape != Shape::BEAM) {
                const float dx = x - center.x, dz = z - center.y;
                return dx * dx + dz * dz <= radius * radius;
            }
            const float dx = x - center.x, dz = z - center.y;
            const float along = dx * dir.x + dz * dir.y, across = dx * dir.y - dz * dir.x;
            return along >= 0.0f && along <= length && std::abs(across) <= radius;
        }
    };

    bool active = false;
    int bossSpecies = -1;                 // índice de la especie del legendario invocado
    int bossLevel = 1;
    DirectX::XMFLOAT3 origin = STATUE;    // centro de su zona de combate
    std::vector<Zone> zones;
    std::array<float, 4> cooldown = { 0.0f, 0.0f, 0.0f, 0.0f }; // segundos que faltan para poder repetir cada movimiento del acompañante
    float busy = 0.0f;                    // mientras dura, el compañero no puede lanzar otro movimiento: solo uno a la vez
    static constexpr float MOVE_LOCK = 0.7f;
    float shield = 0.0f;                  // protección activa (movimiento de estado): las zonas no le hacen daño
    bool surrendered = false;             // el legendario está debilitado: ya se puede capturar
    int attempts = CAPTURE_ATTEMPTS;      // pokéballs que quedan para capturarlo
    int selected = 0;                     // legendario que se invocará (posición en la lista de la escena)
    int selectedMove = 0;                 // movimiento resaltado en el menú

    void begin(int species, int level, const DirectX::XMFLOAT3& at) {
        active = true;
        bossSpecies = species;
        bossLevel = level;
        origin = at;
        zones.clear();
        cooldown = { 0.0f, 0.0f, 0.0f, 0.0f };
        busy = 0.0f;
        shield = 0.0f;
        surrendered = false;
        attempts = CAPTURE_ATTEMPTS;
        m_clock = FIRST_ATTACK;
    }
    void end() { active = false; zones.clear(); surrendered = false; bossSpecies = -1; }

    // Avanza las zonas y los tiempos. Llama a 'resolve(zone)' por cada zona que termina de avisar (la escena decide a quién golpea).
    // 'hpFraction' = vida del legendario (cuanto menos le queda, más seguido ataca); 'target' = donde está nuestro pokémon; 'boss' = donde está el legendario.
    template <typename Resolve>
    void update(float dt, float hpFraction, int typeId, const DirectX::XMFLOAT3& target, const DirectX::XMFLOAT3& boss, Resolve resolve) {
        if (!active) return;
        for (float& c : cooldown) c = (std::max)(0.0f, c - dt);
        shield = (std::max)(0.0f, shield - dt);
        busy = (std::max)(0.0f, busy - dt);
        for (size_t i = 0; i < zones.size();) {
            zones[i].age += dt;
            if (zones[i].age >= zones[i].total) {
                if (!surrendered) resolve(zones[i]);
                zones.erase(zones.begin() + static_cast<std::ptrdiff_t>(i));
            } else ++i;
        }
        if (surrendered) { zones.clear(); return; }
        m_clock -= dt;
        if (m_clock > 0.0f || zones.size() >= MAX_ZONES) return;
        const float interval = 1.6f + 1.9f * (std::clamp)(hpFraction, 0.0f, 1.0f); // más rápido cuanto más herido
        m_clock = interval * RandomUtil::range(0.8f, 1.2f);
        spawnZone(typeId, target, boss);
    }

    private:
    static constexpr size_t MAX_ZONES = 3;
    float m_clock = FIRST_ATTACK;

    void spawnZone(int typeId, const DirectX::XMFLOAT3& target, const DirectX::XMFLOAT3& boss) {
        Zone z;
        z.typeId = typeId;
        const int pick = RandomUtil::integer(0, 5);
        if (pick <= 2) { // círculo sobre nuestro pokémon: hay que moverse antes de que caiga
            z.shape = Zone::Shape::CIRCLE;
            z.center = { target.x, target.z };
            z.radius = RandomUtil::range(3.0f, 4.2f);
            z.total = RandomUtil::range(1.6f, 2.0f);
        } else if (pick == 3) { // onda alrededor del legendario: a salvo lejos de él
            z.shape = Zone::Shape::NOVA;
            z.center = { boss.x, boss.z };
            z.radius = RandomUtil::range(7.0f, 9.0f);
            z.total = RandomUtil::range(2.0f, 2.4f);
        } else { // rayo hacia nosotros: a salvo a los lados
            z.shape = Zone::Shape::BEAM;
            z.center = { boss.x, boss.z };
            float dx = target.x - boss.x, dz = target.z - boss.z;
            const float length = (std::max)(0.01f, std::sqrt(dx * dx + dz * dz));
            z.dir = { dx / length, dz / length };
            z.radius = RandomUtil::range(1.8f, 2.6f);
            z.length = ARENA_RADIUS * 1.6f;
            z.total = RandomUtil::range(1.8f, 2.2f);
        }
        zones.push_back(z);
    }
};
