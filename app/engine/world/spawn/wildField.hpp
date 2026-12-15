#pragma once
#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>
#include <vector>
#include "../entities/captureTarget.hpp"
#include "../rules/pokemonRules.hpp"
#include "../habitat/habitatMap.hpp"
#include "../../physics/physicsWorld.hpp"
#include "../../../models/gameData.hpp"
#include "../../../utils/core/randomUtil.hpp"

// Pokémon salvajes del mundo, repartidos en chunks cuadrados. Un chunk se puebla la primera vez que el jugador se acerca
// (antes de que pueda verlo, para que nada aparezca de golpe) y sus pokémon se guardan donde nacieron: al alejarse el jugador
// dejan de dibujarse y simularse, y al volver a acercarse reaparecen creciendo poco a poco. Los capturados o derrotados los
// renueva el chunk pasado un tiempo, siempre fuera de la vista. Cuántos hay en un chunk lo decide su hábitat (tabla habitat).
class WildField {
    public:
    static constexpr float CHUNK = 16.0f;
    static constexpr int CHUNKS = static_cast<int>(2.0f * Physics::World::HALF_SIZE / CHUNK);
    static constexpr int MAX_SURFACE = 12;          // pokémon de la superficie por chunk
    static constexpr int MAX_DEEP = 9;              // pokémon de las galerías por chunk
    static constexpr int MAX_PER_CHUNK = MAX_SURFACE + MAX_DEEP; // capacidad fija de cada chunk (las direcciones de sus pokémon no cambian)
    static constexpr int DEEP_GRID = 5;             // puntos por lado con los que se mide cuánta galería hay en un chunk
    static constexpr float SPAWN_RADIUS = 100.0f;   // zona de aparición, centrada en el jugador (invisible)
    static constexpr float DEEP_EXCLUSION_RADIUS = 8.0f; // ídem en las galerías, que son más pequeñas
    static constexpr float EXCLUSION_RADIUS = 20.0f; // zona pegada al jugador donde nunca nace nada
    static constexpr float DEEP_SPACING = 5.0f;     // ídem en las galerías (más estrechas)
    static constexpr float SPACING = 10.0f;         // distancia mínima entre dos pokémon al nacer (menor que CHUNK)
    static constexpr int MAX_IN_ZONE = 70;          // máximo de pokémon vivos dentro de la zona de aparición
    static constexpr float LOAD_RADIUS = 85.0f;     // dentro de este radio un pokémon aparece
    static constexpr float UNLOAD_RADIUS = 95.0f;   // fuera de este, desaparece (el margen evita parpadeos)
    static constexpr float EDGE = 1.5f;             // separación de los pokémon al borde de su chunk
    static constexpr int POINT_TRIES = 10;
    static constexpr float PACK_CHANCE = 0.26f;     // probabilidad de que un pokémon que nace sea el primero de una manada
    static constexpr int PACK_MIN = 3, PACK_MAX = 5; // tamaño de una manada (el líder incluido)
    static constexpr float ALPHA_CHANCE = 0.45f;    // probabilidad de que una manada tenga alfa (su líder)
    static constexpr float SOLO_ALPHA_CHANCE = 0.04f; // probabilidad de que un pokémon que nace suelto sea un alfa sin manada
    static constexpr float EVOLVED_ALPHA_CHANCE = 0.5f; // probabilidad de que el alfa sea la forma evolucionada de su especie
    static constexpr float TERRITORY_RADIUS = 30.0f; // territorio de un alfa: dentro de este radio de su punto no nace otro alfa
    static constexpr float PACK_RADIUS_MIN = 2.0f, PACK_RADIUS_MAX = 4.5f; // a qué distancia del líder nacen los demás
    static constexpr int DEEP_TRIES = 80;           // las galerías ocupan poco del chunk: se prueban más puntos (y bajo tierra no hay semicírculo)

    // Los pokémon solo nacen en el semicírculo que el jugador tiene delante (hacia donde mira la cámara, yaw).
    // assign elige especie, nivel y brillo del recién colocado; devuelve false si ahí no puede vivir ninguno.
    // Solo se cargan los que el jugador puede ver: los de la superficie, si no hay roca de por medio ('visible') y no está bajo tierra; los de las
    // galerías, si está dentro o muy cerca de ellas. Lo que no se puede cargar se queda guardado hasta que se pueda hacerlo de golpe.
    template <typename Assign, typename Visible>
    void update(float dt, float playerX, float playerZ, float yaw, bool playerUnder, const GameData& data, const HabitatMap& habitats, Assign assign, Visible visible) {
        if (m_chunks.empty()) m_chunks.resize(CHUNKS * CHUNKS);
        m_loaded.clear();
        m_playerUnder = playerUnder;
        m_visible = [&visible](float x, float y, float z) { return visible(x, y, z); };
        m_view = { std::sin(yaw), std::cos(yaw) };

        // Vivos dentro de la zona de aparición y chunks por poblar (los más cercanos primero).
        int alive = 0;
        m_pending.clear();
        for (int row = 0; row < CHUNKS; ++row) {
            for (int col = 0; col < CHUNKS; ++col) {
                Chunk& chunk = m_chunks[row * CHUNKS + col];
                const float distance = distanceTo(col, row, playerX, playerZ);
                chunk.distance = distance;
                if (distance > SPAWN_RADIUS) continue;
                if (!chunk.populated || (!chunk.deepDone && deepAllowed(distance))) m_pending.push_back({ distance, row * CHUNKS + col });
                for (const CaptureTarget& wild : chunk.wilds) if (!wild.gone() && !wild.leaving()) ++alive;
            }
        }
        std::sort(m_pending.begin(), m_pending.end());
        for (const auto& entry : m_pending) {
            const int col = entry.second % CHUNKS, row = entry.second / CHUNKS;
            Chunk& pendingChunk = m_chunks[entry.second];
            const bool doSurface = !pendingChunk.populated, doDeep = !pendingChunk.deepDone && deepAllowed(pendingChunk.distance);
            const int count = doSurface ? countFor(col, row, data, habitats) : 0, deep = doDeep ? deepCountFor(col, row, data, habitats) : 0;
            if (alive + count + deep > MAX_IN_ZONE) break;
            alive += populate(col, row, count, deep, doSurface, doDeep, playerX, playerZ, data, habitats, assign);
            if (alive >= MAX_IN_ZONE) break;
        }

        for (int row = 0; row < CHUNKS; ++row) {
            for (int col = 0; col < CHUNKS; ++col) {
                Chunk& chunk = m_chunks[row * CHUNKS + col];
                if (chunk.dormant && chunk.distance > UNLOAD_RADIUS) continue;

                bool awake = false;
                for (CaptureTarget& wild : chunk.wilds) {
                    if (wild.gone()) {
                        if (wild.refillDue(dt) && chunk.distance <= SPAWN_RADIUS && alive < MAX_IN_ZONE) {
                            DirectX::XMFLOAT2 at;
                            float y = 0.0f;
                            if (pointIn(col, row, playerX, playerZ, habitats, wild.deepSlot(), at, y, &wild)) {
                                wild.place(at.x, y, at.y, RandomUtil::range(-3.14159265f, 3.14159265f), wild.deepSlot());
                                if (assign(wild)) ++alive;
                                else wild.discard();
                            }
                        }
                        awake = true;
                        continue;
                    }
                    const float dx = wild.body.position.x - playerX, dz = wild.body.position.z - playerZ;
                    const float radius = wild.shown() ? UNLOAD_RADIUS : LOAD_RADIUS;
                    const bool inside = dx * dx + dz * dz <= radius * radius;
                    if (wild.shown() && wild.lifetimeOver(dt)) { wild.leave(playerX, playerZ); --alive; }
                    const bool layerOk = wild.deepSlot() ? deepAllowed(chunk.distance) : !m_playerUnder; // nadie ve lo de otra capa
                    const bool want = wild.speciesIndex() >= 0 && !wild.leaving() && (wild.capturing() || (inside && layerOk));
                    wild.fade(dt, want);
                    if (wild.shown()) {
                        m_loaded.push_back(&wild);
                        awake = true;
                    } else if (wild.leaving()) {
                        awake = true;
                    }
                }
                chunk.dormant = !awake;
            }
        }

        if (m_foeActive) { // el pokémon de un entrenador en duelo: fuera de los chunks, siempre presente hasta que cae
            if (m_foe.gone()) m_foeActive = false;
            else {
                m_foe.fade(dt, true);
                if (m_foe.shown()) m_loaded.push_back(&m_foe);
            }
        }

        if (m_hookActive) {
            if (m_hooked.gone()) m_hookActive = false; // capturado o ido
            else {
                m_hooked.fade(dt, !m_hooked.leaving());
                if (m_hooked.shown()) m_loaded.push_back(&m_hooked);
            }
        }
    }

    WildField() { m_hooked.discard(); m_foe.discard(); }

    // --- Duelo con un entrenador: un único pokémon rival, fuera de los chunks ---
    void spawnFoe(float x, float y, float z, float yaw, int speciesIndex, int speciesId, int level) {
        m_foe.place(x, y, z, yaw);
        m_foe.setSpecies(speciesIndex, speciesId, level, false);
        m_foeActive = true;
    }
    void dismissFoe() { m_foeActive = false; m_foe.discard(); }
    bool foeActive() const { return m_foeActive; }
    CaptureTarget* foe() { return m_foeActive ? &m_foe : nullptr; }
    const CaptureTarget* foe() const { return m_foeActive ? &m_foe : nullptr; }
    bool foeDefeated() const { return m_foeActive && m_foe.gone(); }

    // --- Pesca: un único pokémon picado, fuera de los chunks ---
    // Hace picar a un pokémon en el punto del agua (lo elige 'assign'); false si ahí no pica ninguno.
    template <typename Assign>
    bool hook(float x, float y, float z, float yaw, Assign assign) {
        if (m_hookActive) return false;
        m_hooked.place(x, y, z, yaw);
        if (!assign(m_hooked)) {
            m_hooked.discard();
            return false;
        }
        m_hooked.setLeash(HOOK_LEASH);
        m_hooked.setDive(0.0f, true); // flota junto al corcho
        m_hookActive = true;
        return true;
    }
    // Lo suelta: se aleja nadando y se desvanece.
    void releaseHook(float fromX, float fromZ) {
        if (m_hookActive && m_hooked.hittable()) m_hooked.leave(fromX, fromZ);
    }
    bool hookActive() const { return m_hookActive; }
    const CaptureTarget& hooked() const { return m_hooked; }
    bool isHooked(const CaptureTarget* target) const { return target == &m_hooked; }

    // Los pokémon cargados ahora (cerca del jugador): los únicos que se dibujan, se simulan y se pueden capturar.
    const std::vector<CaptureTarget*>& loaded() const { return m_loaded; }

    private:
    static constexpr float HOOK_LEASH = 0.8f;       // el pokémon picado no se aleja del corcho

    static constexpr float DEEP_OUTSIDE_RADIUS = 22.0f; // desde fuera, las galerías solo se pueblan y cargan a esta distancia (junto a la boca)
    bool deepAllowed(float) const { return m_playerUnder; } // cada capa tiene los suyos: los de las galerías solo se cargan cuando el jugador está bajo tierra, y en la superficie solo los de la superficie

    CaptureTarget m_foe;
    bool m_foeActive = false;

    struct Chunk {
        std::vector<CaptureTarget> wilds;
        float distance = 0.0f;
        bool populated = false;
        bool deepDone = false;
        bool dormant = false; // sin nada cargado ni pendiente de renovar: se salta mientras el jugador esté lejos
    };

    static float distanceTo(int col, int row, float x, float z) {
        const float x0 = -Physics::World::HALF_SIZE + col * CHUNK, z0 = -Physics::World::HALF_SIZE + row * CHUNK;
        const float dx = x - (std::clamp)(x, x0, x0 + CHUNK), dz = z - (std::clamp)(z, z0, z0 + CHUNK);
        return std::sqrt(dx * dx + dz * dz);
    }

    // ¿Hay otro pokémon (vivo y no 'ignore') a menos de SPACING de ese punto? Basta mirar los chunks vecinos.
    bool crowded(int col, int row, const DirectX::XMFLOAT2& at, const CaptureTarget* ignore, bool deep) const { // solo cuentan los de su misma capa: los de la superficie no estorban a los de la cueva de debajo
        for (int r = (std::max)(row - 1, 0); r <= (std::min)(row + 1, CHUNKS - 1); ++r) {
            for (int c = (std::max)(col - 1, 0); c <= (std::min)(col + 1, CHUNKS - 1); ++c) {
                for (const CaptureTarget& other : m_chunks[r * CHUNKS + c].wilds) {
                    if (&other == ignore || other.gone() || other.deepSlot() != deep) continue;
                    const float dx = other.body.position.x - at.x, dz = other.body.position.z - at.y;
                    const float spacing = deep ? DEEP_SPACING : SPACING;
                    if (dx * dx + dz * dz < spacing * spacing) return true;
                }
            }
        }
        return false;
    }

    // Punto del chunk fuera de la zona de exclusión del jugador y de otros pokémon, con la altura de sus pies (la del suelo de la galería si
    // 'deep': solo en galerías cubiertas). false si no se encuentra.
    bool pointIn(int col, int row, float px, float pz, const HabitatMap& habitats, bool deep, DirectX::XMFLOAT2& out, float& y, const CaptureTarget* ignore = nullptr) const {
        for (int i = 0; i < (deep ? DEEP_TRIES : POINT_TRIES); ++i) {
            out = { -Physics::World::HALF_SIZE + col * CHUNK + RandomUtil::range(EDGE, CHUNK - EDGE),
                    -Physics::World::HALF_SIZE + row * CHUNK + RandomUtil::range(EDGE, CHUNK - EDGE) };
            const float dx = out.x - px, dz = out.y - pz;
            const float d2 = dx * dx + dz * dz;
            const bool inFront = dx * m_view.x + dz * m_view.y >= 0.0f; // semicírculo delantero
            if ((!inFront && !deep) || d2 <= (deep ? DEEP_EXCLUSION_RADIUS * DEEP_EXCLUSION_RADIUS : EXCLUSION_RADIUS * EXCLUSION_RADIUS) || d2 > SPAWN_RADIUS * SPAWN_RADIUS || crowded(col, row, out, ignore, deep)) continue;
            if (deep) {
                if (!habitats.under().covered(out.x, out.y) || habitats.under().depthAt(out.x, out.y) > 0.4f) continue; // galería cubierta y seca
                y = habitats.under().floorAt(out.x, out.y);
            } else {
                y = habitats.height(out.x, out.y);
                if (m_visible && !m_visible(out.x, y + 0.8f, out.y)) continue; // detrás de una montaña o una cueva: se queda sin cargar
            }
            return true;
        }
        return false;
    }

    // Cuántos pokémon caben en el chunk: lo que pide cada hábitat, según lo que pesa en el centro del chunk.
    static int countFor(int col, int row, const GameData& data, const HabitatMap& habitats) {
        const float cx = -Physics::World::HALF_SIZE + (col + 0.5f) * CHUNK, cz = -Physics::World::HALF_SIZE + (row + 0.5f) * CHUNK;
        if (!habitats.spawnable(cx, cz)) return 0;
        std::vector<float> weights;
        habitats.weights(cx, cz, weights);
        float count = 0.0f;
        for (size_t h = 0; h < weights.size() && h < data.habitats.size(); ++h) {
            count += weights[h] * RandomUtil::range(static_cast<float>(data.habitats[h].minWild), static_cast<float>(data.habitats[h].maxWild) + 0.99f);
        }
        if (weights.empty()) count = RandomUtil::range(2.0f, 5.0f);
        return (std::clamp)(static_cast<int>(count), 0, MAX_SURFACE);
    }

    // Cuántos pokémon caben en las galerías del chunk: lo que pide el hábitat de cada punto de la malla que es galería.
    static int deepCountFor(int col, int row, const GameData& data, const HabitatMap& habitats) {
        if (habitats.under().empty()) return 0;
        float count = 0.0f;
        for (int j = 0; j < DEEP_GRID; ++j) {
            for (int i = 0; i < DEEP_GRID; ++i) {
                const float x = -Physics::World::HALF_SIZE + col * CHUNK + (i + 0.5f) * CHUNK / DEEP_GRID, z = -Physics::World::HALF_SIZE + row * CHUNK + (j + 0.5f) * CHUNK / DEEP_GRID;
                const int h = habitats.under().covered(x, z) ? habitats.under().habitatAt(x, z) : -1;
                if (h < 0 || h >= static_cast<int>(data.habitats.size())) continue;
                count += RandomUtil::range(static_cast<float>(data.habitats[h].minWild), static_cast<float>(data.habitats[h].maxWild) + 0.99f) * (4.0f / (DEEP_GRID * DEEP_GRID));
            }
        }
        return (std::clamp)(static_cast<int>(count), 0, MAX_DEEP);
    }

    // ¿Hay algún alfa vivo cuyo territorio (círculo de TERRITORY_RADIUS alrededor de su punto) contenga el punto? Ahí no puede nacer otro alfa.
    bool alphaClaims(float x, float z) const {
        const int col = static_cast<int>(std::floor((x + Physics::World::HALF_SIZE) / CHUNK)), row = static_cast<int>(std::floor((z + Physics::World::HALF_SIZE) / CHUNK));
        for (int r = row - 2; r <= row + 2; ++r) for (int c = col - 2; c <= col + 2; ++c) {
            if (r < 0 || r >= CHUNKS || c < 0 || c >= CHUNKS) continue;
            for (const CaptureTarget& other : m_chunks[r * CHUNKS + c].wilds) {
                if (!other.alpha || other.gone()) continue;
                const float dx = other.homeX() - x, dz = other.homeZ() - z;
                if (dx * dx + dz * dz < TERRITORY_RADIUS * TERRITORY_RADIUS) return true;
            }
        }
        return false;
    }

    // Forma evolucionada de la especie (índice en data.species) o -1. 'byEvent' dice si evoluciona por un suceso del mundo (cascada, derrota...) y no por nivel:
    // esas formas pueden verse con cualquier nivel. Las que solo se consiguen con un objeto no cuentan.
    static int evolvedIndex(const GameData& data, const PokemonSpecies& species, bool& byEvent) {
        byEvent = false;
        for (const Evolution& e : species.evolutions) {
            if (e.method == Evolution::Method::STONE || e.method == Evolution::Method::TRADE) continue;
            for (size_t i = 0; i < data.species.size(); ++i) if (data.species[i].id == e.toId && !data.legendary(data.species[i]) && !PokemonRules::solitary(data.species[i])) {
                byEvent = e.method != Evolution::Method::LEVEL;
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    // Convierte al pokémon en alfa. La manada ya existe con sus niveles y es el alfa quien se adapta: queda 1 o 2 niveles por encima del más alto de ella, sin salirse de la franja de
    // su etapa. A veces es la forma evolucionada, pero solo si ese nivel cae dentro de la franja de la forma evolucionada (o si evoluciona por un suceso del mundo, que no depende
    // del nivel). 'packTop' es el nivel más alto de la manada (con el líder dentro).
    void promote(CaptureTarget& leader, const GameData& data, int packTop) {
        const int index = leader.speciesIndex();
        const PokemonSpecies& base = data.species[static_cast<size_t>(index)];
        const int want = packTop + RandomUtil::integer(1, 2);
        int use = index, level = (std::min)(PokemonRules::bandTop(base), want);
        bool byEvent = false;
        const int evo = evolvedIndex(data, base, byEvent);
        if (evo >= 0 && RandomUtil::range(0.0f, 1.0f) < EVOLVED_ALPHA_CHANCE) {
            const PokemonSpecies& form = data.species[static_cast<size_t>(evo)];
            if (byEvent || (want >= form.minLevel && want <= PokemonRules::bandTop(form))) {
                use = evo;
                level = want;
                leader.setMotion(form.floats, form.flies, form.skates, form.glides);
            }
        }
        leader.alpha = true;
        leader.setSpecies(use, data.species[static_cast<size_t>(use)].id, level, leader.shiny());
    }

    // Con cierta probabilidad el pokémon recién colocado es el líder de una manada: nacen junto a él otros de su especie (de niveles parecidos) y, a veces, él es el alfa.
    // Un alfa también puede nacer solo. Devuelve los demás miembros (el llamador los añade al chunk tras el líder, sin pasar de su capacidad).
    std::vector<CaptureTarget> makePack(int slack, CaptureTarget& leader, const DirectX::XMFLOAT2& at, float y, bool deep, const GameData& data, const HabitatMap& habitats) {
        std::vector<CaptureTarget> members;
        const int index = leader.speciesIndex();
        if (index < 0 || index >= static_cast<int>(data.species.size()) || leader.swimsNow()) return members;
        const PokemonSpecies& species = data.species[static_cast<size_t>(index)];
        if (data.legendary(species) || PokemonRules::solitary(species)) return members;
        const bool free = !alphaClaims(at.x, at.y);
        if (RandomUtil::range(0.0f, 1.0f) >= PACK_CHANCE) { // sin manada: a veces, un alfa solitario
            if (free && RandomUtil::range(0.0f, 1.0f) < SOLO_ALPHA_CHANCE) { leader.packId = ++m_nextPack; promote(leader, data, leader.level()); }
            return members;
        }
        const int size = RandomUtil::integer(PACK_MIN, PACK_MAX);
        if (size > slack) return members; // 'slack' = huecos libres del chunk descontando los que aún se colocarán (la capacidad no puede crecer: Scene guarda punteros)
        const int pack = ++m_nextPack;
        leader.packId = pack;
        const int packLevel = (std::clamp)(leader.level(), (std::min)(species.minLevel, PokemonRules::bandTop(species)), PokemonRules::bandTop(species));
        const bool alpha = free && RandomUtil::range(0.0f, 1.0f) < ALPHA_CHANCE; // un territorio no admite dos alfas
        int packTop = packLevel;
        for (int i = 1; i < size; ++i) {
            for (int attempt = 0; attempt < 8; ++attempt) {
                const float angle = RandomUtil::range(0.0f, 6.2831853f), radius = RandomUtil::range(PACK_RADIUS_MIN, PACK_RADIUS_MAX);
                const float x = at.x + std::sin(angle) * radius, z = at.y + std::cos(angle) * radius;
                float memberY;
                if (deep) {
                    if (!habitats.under().covered(x, z) || habitats.under().depthAt(x, z) > 0.4f) continue;
                    memberY = habitats.under().floorAt(x, z);
                } else {
                    memberY = habitats.height(x, z);
                    if (std::abs(memberY - y) > 1.2f) continue; // sin acantilados entre ellos
                }
                CaptureTarget member;
                member.place(x, memberY, z, RandomUtil::range(-3.14159265f, 3.14159265f), deep);
                member.setSpecies(index, species.id, PokemonRules::packMemberLevel(species, packLevel), PokemonRules::rollShiny());
                packTop = (std::max)(packTop, member.level());
                member.setSwims(false);
                member.setMotion(species.floats, species.flies, species.skates, species.glides);
                member.packId = pack;
                members.push_back(std::move(member));
                break;
            }
        }
        if (alpha) promote(leader, data, packTop); // el alfa se adapta a la manada ya formada
        return members;
    }

    template <typename Assign>
    int populate(int col, int row, int count, int deepCount, bool doSurface, bool doDeep, float px, float pz, const GameData& data, const HabitatMap& habitats, Assign& assign) {
        Chunk& chunk = m_chunks[row * CHUNKS + col];
        chunk.wilds.reserve(MAX_PER_CHUNK); // sin realojar: Scene guarda punteros a estos pokémon
        int placed = 0, placedSurface = 0, placedDeep = 0;
        for (int i = 0; i < count + deepCount; ++i) {
            const bool deep = i >= count;
            DirectX::XMFLOAT2 at;
            float y = 0.0f;
            if (!pointIn(col, row, px, pz, habitats, deep, at, y)) continue;
            CaptureTarget wild;
            wild.place(at.x, y, at.y, RandomUtil::range(-3.14159265f, 3.14159265f), deep);
            if (!assign(wild)) continue;
            const int toCome = count + deepCount - i - 1; // lo que falta por colocar en esta llamada
            const int otherSide = (!doDeep && !chunk.deepDone ? MAX_DEEP : 0) + (!doSurface && !chunk.populated ? MAX_SURFACE : 0);
            const int slack = MAX_PER_CHUNK - static_cast<int>(chunk.wilds.size()) - toCome - otherSide;
            std::vector<CaptureTarget> members = makePack(slack, wild, at, y, deep, data, habitats);
            chunk.wilds.push_back(std::move(wild));
            ++placed;
            (deep ? placedDeep : placedSurface)++;
            for (CaptureTarget& member : members) { chunk.wilds.push_back(std::move(member)); ++placed; }
        }
        // Un chunk que está detrás del jugador (o tapado por roca) no se da por poblado: se reintenta cuando quede a la vista.
        if (doSurface) chunk.populated = count == 0 || placedSurface > 0;
        if (doDeep) chunk.deepDone = deepCount == 0 || placedDeep > 0;
        return placed;
    }

    CaptureTarget m_hooked;
    bool m_hookActive = false;
    int m_nextPack = 0;
    bool m_playerUnder = false;
    std::function<bool(float, float, float)> m_visible;
    DirectX::XMFLOAT2 m_view = { 0.0f, 1.0f }; // hacia dónde mira el jugador (x, z)
    std::vector<Chunk> m_chunks;
    std::vector<CaptureTarget*> m_loaded;
    std::vector<std::pair<float, int>> m_pending;
};
