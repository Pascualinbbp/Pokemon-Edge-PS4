#pragma once
#include <algorithm>
#include <vector>
#include <cmath>
#include <utility>
#include <DirectXMath.h>
#include "../../physics/physicsWorld.hpp"
#include "../../physics/steering.hpp"
#include "../../../utils/core/randomUtil.hpp"
#include "../rules/captureRules.hpp"
#include "../state/captureSequence.hpp"

// Pokémon salvaje (un cubo): vaga libremente cerca de su punto de aparición; el cubito amarillo marca hacia dónde mira.
// Una pokéball que lo toca lo captura: el resultado se decide al instante y CaptureSequence lo anima.
// Vive en un chunk (WildField): conserva su sitio y su especie aunque el jugador se aleje; solo se muestra y se simula
// mientras está cerca, y aparece/desaparece encogiéndose y creciendo. Si se captura o se derrota, el chunk lo renueva más tarde.
class CaptureTarget {
    public:
    static constexpr float SIZE          = 1.2f;  // arista del cubo
    static constexpr float HALF          = SIZE * 0.5f;
    static constexpr float ALPHA_SCALE   = 1.4f;  // el alfa de una manada es más grande
    static constexpr float BOSS_SCALE    = 2.6f;  // y un legendario invocado, mucho más
    static constexpr float REFILL_DELAY  = 90.0f; // segundos fuera de juego antes de que el chunk lo renueve
    static constexpr float LEAVE_TIME    = 7.0f;  // segundos que tarda en desaparecer al agotársele el tiempo en el mundo (se aleja mientras tanto)
    static constexpr float LEAVE_REFILL  = 20.0f; // segundos tras desaparecer hasta que su sitio puede recibir otro
    static constexpr float LIFETIME_MIN  = 480.0f; // tiempo en el mundo (a la vista) antes de marcharse
    static constexpr float LIFETIME_MAX  = 840.0f;
    static constexpr float APPEAR_TIME   = 1.4f;  // segundos que tarda en aparecer o desaparecer al entrar/salir del alcance
    static constexpr float SOLID_APPEAR  = 0.6f;  // a partir de este avance de aparición ya se puede golpear y es sólido
    static constexpr float FIGHT_SPEED   = 3.6f;  // m/s al pelear
    static constexpr float FIGHT_HOLD    = 0.6f;  // segundos que sigue peleando tras la última orden
    static constexpr float WALK_SPEED    = 1.8f;  // m/s al vagar
    static constexpr float TURN_SPEED    = 6.0f;  // rad/s al girar hacia donde camina
    static constexpr float WATER_EDGE    = 0.3f;  // profundidad que separa "tierra" de "agua" para vagar
    static constexpr float LEASH         = 6.0f;  // distancia máxima a su punto de aparición
    static constexpr float DIVE_MIN_DEPTH = 1.2f; // con menos agua que esto no se sumerge
    static constexpr float DIVE_SPEED    = 1.5f;  // m/s al subir o bajar
    static constexpr float FLOAT_HEIGHT  = 0.9f;  // los que levitan van siempre a esta altura sobre el terreno (solo cambia con el relieve)
    static constexpr float FLY_HEIGHT    = 3.6f;  // altura de crucero de los que vuelan
    static constexpr float FLY_SPEED     = 3.0f;  // m/s en vuelo
    static constexpr float GLIDE_FALL    = 1.4f;  // m/s máximos de caída de un planeador
    static constexpr float GLIDE_DRIFT   = 4.0f;  // m/s² con los que avanza mientras planea

    enum class Event { NONE, CAPTURED, ESCAPED }; // se emite en el instante en que la animación revela el resultado

    std::vector<int> attackers; // posiciones del equipo de los pokémon que le han golpeado (reparten la experiencia al derrotarlo)
    void addAttacker(int teamIndex) { if (std::find(attackers.begin(), attackers.end(), teamIndex) == attackers.end()) attackers.push_back(teamIndex); }

    Physics::Body body; // pasa por la misma física que el resto (suelo, paredes)

    // Manadas: los pokémon de una manada comparten 'packId' (0 = suelto). El alfa es el líder: más grande, de nivel alto y agresivo. 'hostile' = ya ataca al compañero del jugador.
    int packId = 0;
    bool alpha = false;
    bool hostile = false;
    float strikeClock = 0.0f; // tiempo desde su último golpe (ataca por turnos propios)
    bool boss = false;        // legendario invocado en la estatua: anclado en su zona de combate
    int clash = 0;            // alfa o miembro en pelea de territorio: packId de la manada rival (0 = no)
    float clashClock = 0.0f;  // tiempo hasta su siguiente golpe en esa pelea
    float homeX() const { return m_home.x; }
    float homeZ() const { return m_home.y; }
    bool swimsNow() const { return m_swims; }
    void face(float x, float z) { m_yaw = std::atan2(x - body.position.x, z - body.position.z); m_heading = m_yaw; }

    CaptureTarget() {
        body.collisionRadius = HALF;
        body.collisionHeight = SIZE;
    }

    // Lo coloca (o recoloca) en un punto del mundo, vivo, con la vida entera y sin especie asignada.
    // 'y' = altura de los pies (de ella depende si está bajo tierra o en la superficie); 'deep' = sale de una galería al renovarse.
    void place(float x, float y, float z, float yaw, bool deep = false) {
        attackers.clear();
        packId = 0; alpha = false; hostile = false; boss = false; strikeClock = 0.0f; clash = 0; clashClock = 0.0f;
        body.position = { x, y, z };
        body.underground = deep;
        m_deepSlot = deep;
        body.velocity = { 0.0f, 0.0f, 0.0f };
        m_home = { x, z };
        m_yaw = m_heading = yaw;
        m_walking = false;
        m_wanderTimer = RandomUtil::range(0.5f, 3.0f);
        m_state = State::IDLE;
        m_perched = false;
        m_timer = 0.0f;
        m_appear = 0.0f;
        m_speciesIndex = m_speciesId = -1;
        m_shiny = false;
        m_hp = 1.0f;
        m_eatClock = 0.0f;
        m_leaving = false;
        m_leash = LEASH;
        m_surface = false;
        m_diveFraction = RandomUtil::range(0.0f, 1.0f);
        body.underwater = false;
        m_age = 0.0f;
        m_lifetime = RandomUtil::range(LIFETIME_MIN, LIFETIME_MAX);
    }

    // Descarta el sitio (no vive nada ahí): queda fuera de juego hasta que el chunk lo renueve.
    bool deepSlot() const { return m_deepSlot; }
    void discard() {
        m_state = State::HIDDEN;
        m_timer = 0.0f;
    }
    void setSwims(bool swims) { m_swims = swims; }
    // Reglas de movimiento del motor (columnas floats / flies de la tabla pokemon): levitar = altura fija sobre el suelo; volar = recorre el mundo por el aire y se posa de vez en cuando.
    void setMotion(bool floats, bool flies, bool skates = false, bool glides = false) {
        m_floats = floats && !m_swims; m_flies = flies && !m_swims; m_skates = skates && !m_swims; m_glides = glides && !m_swims;
        m_airborne = false;
        m_flightClock = RandomUtil::range(1.0f, 6.0f);
    }
    // Los que nadan se sumergen a una profundidad propia (0 = justo bajo la superficie, 1 = en el fondo); 'surface' los deja flotando.
    void setDive(float fraction, bool surface = false) { m_diveFraction = fraction; m_surface = surface; }
    void setLeash(float meters) { m_leash = meters; }
    bool underwater() const { return body.underwater; }

    // Pelea: el salvaje se coloca frente a su rival (se acerca si ataca de cerca; mantiene la distancia 'keep' si ataca de lejos).
    // Comiendo (tras coger un fruto o una baya): se queda quieto agachando la cabeza.
    void eat(float seconds) { m_eatClock = m_eatTotal = seconds; m_fightClock = 0.0f; }
    bool eating() const { return m_eatClock > 0.0f; }
    float eatPhase() const { return m_eatClock > 0.0f ? 1.0f - m_eatClock / (std::max)(m_eatTotal, 0.01f) : 0.0f; } // 0..1 durante la comida
    bool foraging() const { return m_fightClock > 0.0f; }
    void fightToward(const DirectX::XMFLOAT3& foe, float keep) { m_foe = { foe.x, foe.z }; m_keep = keep; m_fightClock = FIGHT_HOLD; }
    void stopFight() { m_fightClock = 0.0f; }
    bool fighting() const { return m_fightClock > 0.0f; }

    bool hittable() const { return m_state == State::IDLE && m_appear >= SOLID_APPEAR; }
    bool gone() const { return m_state == State::HIDDEN; }       // capturado o derrotado: espera a que el chunk lo renueve
    bool capturing() const { return m_state == State::CAPTURING; }
    bool shown() const { return m_state == State::CAPTURING || (m_state == State::IDLE && m_appear > 0.0f); } // cargado en el mundo (se simula y se dibuja)

    // Hace aparecer (show) o desaparecer el modelo poco a poco.
    void fade(float dt, bool show) {
        m_appear = std::clamp(m_appear + (show ? dt / APPEAR_TIME : -dt / (m_leaving ? LEAVE_TIME : APPEAR_TIME)), 0.0f, 1.0f);
        if (m_leaving && m_appear <= 0.0f && m_state == State::IDLE) { // se ha ido del todo: su sitio queda libre para otro
            m_state = State::HIDDEN;
            m_timer = REFILL_DELAY - LEAVE_REFILL;
            m_leaving = false;
        }
    }

    // Cuenta el tiempo que lleva en el mundo a la vista; true cuando ya le toca marcharse.
    bool lifetimeOver(float dt) {
        m_age += dt;
        return !m_leaving && m_age >= m_lifetime;
    }

    // Se marcha andando en sentido contrario al jugador mientras se desvanece poco a poco.
    void leave(float fromX, float fromZ) {
        m_leaving = true;
        m_heading = std::atan2(body.position.x - fromX, body.position.z - fromZ);
    }
    bool leaving() const { return m_leaving; }

    // Cuenta el tiempo fuera de juego; true cuando el chunk ya puede renovarlo.
    bool refillDue(float dt) {
        m_timer += dt;
        return m_timer >= REFILL_DELAY;
    }

    // Vida restante (1 = entera). La reducen los golpes del acompañante; al llegar a 0 queda derrotado y reaparece más tarde.
    float hpFraction() const { return m_hp; }
    // Quita una fracción de vida. Devuelve true si lo deja derrotado.
    bool damage(float fraction) {
        if (!hittable()) return false;
        m_hp = (std::max)(0.0f, m_hp - fraction);
        if (m_hp > 0.0f) return false;
        m_state = State::HIDDEN;
        m_timer = 0.0f;
        return true;
    }
    float yaw() const { return m_yaw; }

    // Especie de este pokémon salvaje (índice en GameData::species y su id). -1 = aún sin asignar: la escena la
    // asigna al aparecer, para que toda la lógica de elección esté en un solo sitio.
    int speciesIndex() const { return m_speciesIndex; }
    int speciesId() const { return m_speciesId; }
    // Disfraz (Zorua, Zoroark, Ditto): mientras nadie le haga daño ni lo capture, se ve (modelo, nombre, Pokédex) como otra especie; la real es speciesId().
    int shownId() const { return (m_disguiseId > 0 && m_state == State::IDLE && m_hp >= 0.999f) ? m_disguiseId : m_speciesId; }
    bool disguised() const { return m_disguiseId > 0; }
    void setDisguise(int id) { m_disguiseId = id; }
    int level() const { return m_level; }
    bool shiny() const { return m_shiny; }
    int ballId() const { return m_ballId; } // pokéball con la que se está capturando
    void setSpecies(int index, int id, int level, bool shiny) {
        m_speciesIndex = index;
        m_speciesId = id;
        m_disguiseId = 0;
        m_level = level;
        m_shiny = shiny;
    }
    CaptureRules::Throw throwKind() const { return m_sequence.kind(); }

    // Arista actual del cubo dibujado (se encoge al entrar en la bola).
    float scale() const {
        switch (m_state) {
            case State::IDLE:      return SIZE * (alpha ? ALPHA_SCALE : boss ? BOSS_SCALE : 1.0f) * m_appear * m_appear * (3.0f - 2.0f * m_appear); // suavizado
            case State::CAPTURING: return SIZE * m_sequence.pokemonScale();
            default:               return 0.0f;
        }
    }

    // Centro físico: donde está el pokémon (la animación de captura lo reduce o lo convierte en silueta, pero no lo mueve).
    DirectX::XMFLOAT3 center() const { return { body.position.x, body.position.y + HALF, body.position.z }; }
    DirectX::XMFLOAT3 drawCenter() const { return center(); }

    // Animación de captura en curso (nullptr si no hay).
    const CaptureSequence* sequence() const { return m_state == State::CAPTURING ? &m_sequence : nullptr; }

    // Hitbox sólida (la que ve el jugador al caminar); desaparece en cuanto empieza la captura.
    Physics::World::Box solid() const { return { center(), { HALF, HALF, HALF }, false }; } // se salta por encima, pero no se puede estar encima

    // ¿Toca una esfera (centro, radio) al cubo?
    bool hitBy(const DirectX::XMFLOAT3& c, float radius) const {
        if (!hittable()) return false;
        const DirectX::XMFLOAT3 m = center();
        const float dx = c.x - (std::clamp)(c.x, m.x - HALF, m.x + HALF);
        const float dy = c.y - (std::clamp)(c.y, m.y - HALF, m.y + HALF);
        const float dz = c.z - (std::clamp)(c.z, m.z - HALF, m.z + HALF);
        return dx * dx + dy * dy + dz * dz <= radius * radius;
    }

    // Rayo contra el cubo (método de las losas). Devuelve la distancia al impacto.
    bool raycast(const DirectX::XMFLOAT3& origin, const DirectX::XMFLOAT3& dir, float& hitDistance) const {
        if (!hittable()) return false;
        const DirectX::XMFLOAT3 m = center();
        const float lo[3] = { m.x - HALF, m.y - HALF, m.z - HALF };
        const float hi[3] = { m.x + HALF, m.y + HALF, m.z + HALF };
        const float o[3] = { origin.x, origin.y, origin.z };
        const float d[3] = { dir.x, dir.y, dir.z };

        float tMin = 0.0f, tMax = 1.0e9f;
        for (int i = 0; i < 3; ++i) {
            if (std::fabs(d[i]) < 1.0e-6f) {
                if (o[i] < lo[i] || o[i] > hi[i]) return false;
                continue;
            }
            float t0 = (lo[i] - o[i]) / d[i];
            float t1 = (hi[i] - o[i]) / d[i];
            if (t0 > t1) std::swap(t0, t1);
            tMin = (std::max)(tMin, t0);
            tMax = (std::min)(tMax, t1);
            if (tMin > tMax) return false;
        }
        hitDistance = tMin;
        return true;
    }

    // La bola ha tocado al pokémon: empieza la animación del resultado ya decidido.
    void beginCapture(const Pokeball& ball, const CaptureRules::Result& result, float cameraYaw, const Physics::World& world) {
        m_state = State::CAPTURING;
        m_ballId = ball.typeId;
        m_sequence.start(ball, result, { center(), SIZE }, cameraYaw, world);
    }
    // Lo deja posado en un punto del aire (rama o tronco de un árbol): ahí se queda quieto y no le afecta la gravedad.
    void perch(float x, float y, float z) { body.position = { x, y, z }; m_home = { x, z }; m_perched = true; }
    void moveTo(float x, float y, float z) { body.position = { x, y, z }; m_home = { x, z }; }
    bool perched() const { return m_perched; }

    // La cámara del jugador (la bola acaba de cara a ella).
    void watch(float cameraYaw) { if (m_state == State::CAPTURING) m_sequence.watch(cameraYaw); }

    Event update(float dt, const Physics::World& world) {
        Event event = Event::NONE;
        switch (m_state) {
            case State::IDLE:
                if (m_eatClock > 0.0f) {
                    m_eatClock -= dt;
                    body.velocity.x = body.velocity.z = 0.0f;
                } else wander(dt, world);
                break;
            case State::CAPTURING:
                body.velocity.x = body.velocity.z = 0.0f;
                if (m_sequence.update(dt, world)) event = m_sequence.captured() ? Event::CAPTURED : Event::ESCAPED;
                if (m_sequence.finished()) {
                    if (m_sequence.captured()) {
                        m_state = State::HIDDEN;
                        m_timer = 0.0f;
                    } else {
                        m_state = State::IDLE; // escapó: ya está de nuevo en su sitio
                    }
                }
                break;
            case State::HIDDEN:
                return event;
        }
        if (m_perched && m_state == State::IDLE) { body.velocity = { 0.0f, 0.0f, 0.0f }; return event; } // posado: no camina ni cae
        dive(world);
        hover(world, dt);
        world.step(body, dt);
        return event;
    }

    private:
    enum class State { IDLE, CAPTURING, HIDDEN };
    bool m_deepSlot = false; // su sitio está en una galería

    // Los que nadan, donde hay fondo suficiente, se sumergen a su profundidad: sin gravedad, subiendo o bajando hasta ella.
    void dive(const Physics::World& world) {
        const float depth = world.waterDepth(body.position.x, body.position.z, body.feet());
        const bool deep = m_swims && !m_surface && m_state == State::IDLE && depth > DIVE_MIN_DEPTH;
        body.underwater = deep;
        if (!deep) return;
        const float level = world.waterLevel(body.position.x, body.position.z, body.feet());
        const float lowest = level - depth + 0.1f, highest = level - SIZE - 0.1f; // el cubo siempre bajo la superficie
        const float target = lowest + (std::max)(highest - lowest, 0.0f) * (1.0f - m_diveFraction);
        body.velocity.y = (std::clamp)((target - body.position.y) * 1.5f, -DIVE_SPEED, DIVE_SPEED);
    }

    // Levitar: sin gravedad, la altura sigue suavemente al terreno. Volar: sube a su altura de crucero, y cada cierto tiempo baja, se posa un rato y vuelve a despegar.
    void hover(const Physics::World& world, float dt) {
        const bool idle = m_state == State::IDLE && !m_leaving && m_fightClock <= 0.0f && m_eatClock <= 0.0f;
        if (m_state != State::IDLE || (!m_floats && !m_flies && !m_skates && !m_glides)) { if (m_state != State::IDLE) body.gravityScale = 1.0f; return; }
        if (body.underwater) return;
        if (m_glides) { // planea: no despega, pero al caer (o tirarse desde lo alto) baja despacio y avanza hacia delante
            if (!body.onGround && body.velocity.y < -GLIDE_FALL) {
                body.velocity.y = -GLIDE_FALL;
                body.velocity.x += std::sin(m_yaw) * GLIDE_DRIFT * dt;
                body.velocity.z += std::cos(m_yaw) * GLIDE_DRIFT * dt;
            }
            return;
        }
        if (m_skates) { // patina sobre el agua: se queda en la superficie, sin hundirse
            const float depth = world.waterDepth(body.position.x, body.position.z, body.feet());
            if (depth > WATER_EDGE) {
                const float level = world.waterLevel(body.position.x, body.position.z, body.feet());
                body.gravityScale = 0.0f;
                body.velocity.y = (std::clamp)((level + (body.position.y - body.feet()) + 0.02f - body.position.y) * 6.0f, -4.0f, 4.0f);
            } else body.gravityScale = 1.0f;
            return;
        }
        const float ground = world.surfaceHeight(body.position.x, body.position.z, body.position.y + 2.0f);
        if (m_floats) {
            body.gravityScale = 0.0f;
            body.velocity.y = (std::clamp)((ground + FLOAT_HEIGHT - body.position.y) * 4.0f, -3.0f, 3.0f);
            return;
        }
        if (idle || m_airborne) m_flightClock -= dt;
        if (m_airborne) {
            if (m_flightClock <= 0.0f) { // toca posarse: baja hasta el suelo
                body.velocity.y = (std::clamp)((ground - body.position.y) * 2.0f - 0.4f, -2.5f, 0.0f);
                if (body.position.y - ground < 0.2f) { m_airborne = false; body.gravityScale = 1.0f; m_flightClock = RandomUtil::range(5.0f, 11.0f); }
            } else {
                body.gravityScale = 0.0f;
                const float bob = 0.35f * std::sin(m_age * 1.7f);
                body.velocity.y = (std::clamp)((ground + FLY_HEIGHT + bob - body.position.y) * 1.6f, -2.5f, 2.5f);
            }
        } else {
            body.gravityScale = 1.0f;
            if (m_flightClock <= 0.0f && idle) { m_airborne = true; m_flightClock = RandomUtil::range(14.0f, 30.0f); } // despega
        }
    }

    // Alterna paradas y paseos en una dirección al azar; si se aleja demasiado de su punto, vuelve hacia él.
    // Los que no nadan evitan el agua y los que nadan evitan la tierra: al acercarse al límite dan media vuelta hacia su punto.
    void wander(float dt, const Physics::World& world) {
        if (boss) { body.velocity.x = body.velocity.z = 0.0f; return; } // el legendario no sale de su zona de combate
        if (m_fightClock > 0.0f && !m_leaving) { // peleando: encara a su rival y se acerca o se mantiene a distancia
            m_fightClock -= dt;
            const float fx = m_foe.x - body.position.x, fz = m_foe.y - body.position.z, dist = std::sqrt(fx * fx + fz * fz);
            m_heading = std::atan2(fx, fz);
            if (dist > m_keep + 0.4f) m_heading = Steering::avoid(world, { body.position.x, body.position.y + HALF, body.position.z }, HALF, m_heading, m_avoidSide, dist); // rodea lo que haya de por medio
            m_yaw += (std::clamp)(DirectX::XMScalarModAngle(m_heading - m_yaw), -TURN_SPEED * 2.0f * dt, TURN_SPEED * 2.0f * dt);
            float move = 0.0f;
            if (dist > m_keep + 0.4f) move = 1.0f;
            else if (dist < m_keep - 1.5f) move = -0.8f; // el que ataca de lejos se aparta si le encima
            const float vx = std::sin(m_yaw) * FIGHT_SPEED * move, vz = std::cos(m_yaw) * FIGHT_SPEED * move;
            const float ax = body.position.x + vx * 0.4f, az = body.position.z + vz * 0.4f;
            const bool water = world.waterDepth(ax, az, body.feet()) >= WATER_EDGE;
            const bool blocked = m_skates ? false : m_swims ? !water : water; // no se mete donde no puede estar
            body.velocity.x = blocked ? 0.0f : vx;
            body.velocity.z = blocked ? 0.0f : vz;
            return;
        }
        if (m_leaving) { // se aleja sin pararse
            m_walking = true;
            m_wanderTimer = 1.0f;
        }
        m_wanderTimer -= dt;
        if (m_wanderTimer <= 0.0f) {
            const float homeDx = m_home.x - body.position.x, homeDz = m_home.y - body.position.z;
            const bool tooFar = homeDx * homeDx + homeDz * homeDz > m_leash * m_leash;
            m_walking = tooFar || RandomUtil::roll(m_airborne ? 90.0f : 65.0f);
            m_wanderTimer = m_walking ? RandomUtil::range(1.5f, 3.5f) : RandomUtil::range(1.5f, 4.0f);
            if (m_walking) m_heading = tooFar ? std::atan2(homeDx, homeDz) : RandomUtil::range(-3.14159265f, 3.14159265f);
        }

        const float delta = DirectX::XMScalarModAngle(m_heading - m_yaw);
        if (m_walking) m_yaw += (std::clamp)(delta, -TURN_SPEED * dt, TURN_SPEED * dt);
        if (m_walking && !m_leaving) {
            const float ax = body.position.x + std::sin(m_yaw) * 1.5f, az = body.position.z + std::cos(m_yaw) * 1.5f;
            const float here = world.waterDepth(body.position.x, body.position.z, body.feet()), ahead = world.waterDepth(ax, az, body.feet());
            const bool bad = (m_airborne || m_skates) ? false : m_swims ? (ahead < WATER_EDGE && here >= WATER_EDGE) : (ahead > WATER_EDGE && ahead > here);
            if (bad) {
                m_heading = std::atan2(m_home.x - body.position.x, m_home.y - body.position.z);
                m_wanderTimer = RandomUtil::range(0.5f, 1.5f);
            }
        }
        const bool go = m_walking && std::fabs(delta) < 0.5f;
        const float speed = m_leaving ? WALK_SPEED * 1.3f : m_airborne ? FLY_SPEED : WALK_SPEED;
        body.velocity.x = go ? std::sin(m_yaw) * speed : 0.0f;
        body.velocity.z = go ? std::cos(m_yaw) * speed : 0.0f;
    }

    State m_state = State::IDLE;
    bool m_perched = false;
    CaptureSequence m_sequence;
    float m_timer = 0.0f;
    DirectX::XMFLOAT2 m_home = {};  // punto de aparición (x, z)
    bool m_leaving = false;
    float m_age = 0.0f;
    float m_lifetime = LIFETIME_MIN;
    float m_appear = 0.0f;          // 0 = no se ve, 1 = del todo presente
    float m_yaw = 0.0f;
    float m_heading = 0.0f;   // hacia dónde quiere caminar
    float m_wanderTimer = 0.0f;
    bool m_walking = false;
    float m_hp = 1.0f;
    DirectX::XMFLOAT2 m_foe = {};   // dónde está su rival (x, z)
    float m_keep = 1.5f;            // distancia a la que pelea
    int m_avoidSide = 0;            // lado por el que rodea un obstáculo al ir hacia su rival
    float m_fightClock = 0.0f;
    float m_eatClock = 0.0f, m_eatTotal = 1.0f;
    int m_speciesIndex = -1;
    int m_speciesId = -1;
    int m_disguiseId = 0;
    int m_level = 1;
    bool m_shiny = false;
    bool m_swims = false;
    bool m_floats = false, m_flies = false, m_skates = false, m_glides = false, m_airborne = false;
    float m_flightClock = 0.0f;
    bool m_surface = false;     // flota en la superficie (el pescado)
    float m_diveFraction = 0.5f;
    float m_leash = LEASH;
    int m_ballId = -1;
};
