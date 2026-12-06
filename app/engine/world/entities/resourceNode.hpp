#pragma once
#include <algorithm>
#include <cmath>
#include <DirectXMath.h>
#include "../../physics/physicsWorld.hpp"

// Aspecto de cada tipo de nodo (por id de la base de datos). Es el único sitio donde se define su forma y color.
namespace ResourceStyle {
    enum class Shape { TREE, CONIFER, PALM, JUNGLE, ACACIA, ROCK, BUSH, FLOWER, TULIP, SUNFLOWER, CORAL, KELP, CROP };

    struct Look {
        Shape shape;
        DirectX::XMFLOAT3 body;   // tronco / roca
        DirectX::XMFLOAT3 accent; // copa / vetas del mineral
        bool specks;              // la roca lleva vetas del color de 'accent'
        float half;               // semilado de la hitbox
        float height;             // altura de la hitbox
    };

    inline Look look(int typeId) {
        switch (typeId) {
            case 1:  return { Shape::TREE, { 0.40f, 0.26f, 0.13f }, { 0.18f, 0.55f, 0.20f }, false, 0.35f, 8.0f }; // árbol
            case 3:  return { Shape::ROCK, { 0.50f, 0.48f, 0.47f }, { 0.88f, 0.55f, 0.35f }, true,  0.85f, 1.1f }; // mena de hierro
            case 5:  return { Shape::ROCK, { 0.45f, 0.47f, 0.52f }, { 0.45f, 0.90f, 0.98f }, true,  0.85f, 1.1f }; // veta de diamante
            case 6:  return { Shape::BUSH, { 0.20f, 0.50f, 0.22f }, { 0.85f, 0.18f, 0.25f }, true,  0.55f, 0.9f }; // arbusto de bayas
            case 7:  return { Shape::BUSH, { 0.22f, 0.48f, 0.20f }, { 0.98f, 0.80f, 0.18f }, true,  0.55f, 0.9f }; // arbusto dorado
            case 8:  return { Shape::CONIFER, { 0.34f, 0.22f, 0.12f }, { 0.10f, 0.42f, 0.24f }, false, 0.35f, 8.2f }; // pino
            case 9:  return { Shape::TREE, { 0.86f, 0.84f, 0.78f }, { 0.52f, 0.72f, 0.22f }, false, 0.3f, 7.1f };   // abedul
            case 10: return { Shape::PALM, { 0.55f, 0.40f, 0.22f }, { 0.28f, 0.62f, 0.22f }, false, 0.3f, 6.1f };   // palmera
            case 11: return { Shape::TREE, { 0.30f, 0.20f, 0.16f }, { 0.98f, 0.68f, 0.80f }, false, 0.3f, 4.2f };   // cerezo en flor
            case 12: return { Shape::FLOWER, { 0.28f, 0.58f, 0.24f }, { 0.98f, 0.98f, 0.96f }, true, 0.25f, 0.55f };  // margarita (pétalos blancos)
            case 13: return { Shape::JUNGLE, { 0.30f, 0.22f, 0.14f }, { 0.08f, 0.40f, 0.12f }, false, 0.45f, 6.5f };  // árbol de jungla
            case 14: return { Shape::ACACIA, { 0.42f, 0.30f, 0.18f }, { 0.50f, 0.58f, 0.18f }, false, 0.3f, 6.5f };   // acacia
            case 15: return { Shape::BUSH, { 0.14f, 0.50f, 0.20f }, { 0.98f, 0.58f, 0.14f }, true, 0.6f, 1.0f };     // planta tropical
            case 16: return { Shape::TULIP, { 0.28f, 0.58f, 0.24f }, { 0.92f, 0.24f, 0.36f }, true, 0.25f, 0.6f };  // tulipán
            case 17: return { Shape::SUNFLOWER, { 0.30f, 0.56f, 0.22f }, { 0.99f, 0.82f, 0.14f }, true, 0.3f, 1.5f }; // girasol
            case 18: return { Shape::FLOWER, { 0.28f, 0.58f, 0.24f }, { 0.90f, 0.16f, 0.12f }, true, 0.25f, 0.5f };  // amapola
            case 19: return { Shape::ROCK, { 0.10f, 0.09f, 0.13f }, { 0.85f, 0.25f, 0.10f }, true, 0.85f, 1.1f };    // obsidiana (vetas de brasa)
            case 20: return { Shape::CORAL, { 0.95f, 0.45f, 0.50f }, { 0.98f, 0.70f, 0.30f }, false, 0.55f, 1.0f };  // coral
            case 21: return { Shape::KELP, { 0.15f, 0.45f, 0.22f }, { 0.30f, 0.65f, 0.28f }, false, 0.3f, 2.4f };    // alga
            case 22: return { Shape::ROCK, { 0.62f, 0.82f, 0.92f }, { 0.85f, 0.97f, 1.00f }, true, 0.85f, 1.1f };    // cristal de hielo
            case 23: return { Shape::ROCK, { 0.45f, 0.45f, 0.48f }, { 0.99f, 0.82f, 0.18f }, true, 0.85f, 1.1f };  // filón de oro
            case 24: return { Shape::CROP, { 0.22f, 0.55f, 0.18f }, { 0.96f, 0.50f, 0.10f }, true, 0.30f, 0.5f };   // zanahoria
            case 25: return { Shape::CROP, { 0.20f, 0.50f, 0.18f }, { 0.88f, 0.10f, 0.16f }, true, 0.30f, 0.45f };  // fresa
            case 27: return { Shape::CROP, { 0.22f, 0.50f, 0.18f }, { 0.78f, 0.60f, 0.32f }, true, 0.30f, 0.5f };   // patata
            case 26: return { Shape::CROP, { 0.55f, 0.62f, 0.20f }, { 0.92f, 0.76f, 0.26f }, false, 0.30f, 1.0f };  // trigo
            case 29: return { Shape::JUNGLE, { 0.30f, 0.22f, 0.14f }, { 0.08f, 0.40f, 0.12f }, false, 0.45f, 6.5f };   // platanera
            case 28: return { Shape::TREE, { 0.34f, 0.22f, 0.14f }, { 0.30f, 0.62f, 0.22f }, false, 0.3f, 3.8f };   // manzano
            case 4:  return { Shape::ROCK, { 0.42f, 0.42f, 0.45f }, { 0.07f, 0.07f, 0.08f }, true,  0.85f, 1.1f }; // filón de carbón
            default: return { Shape::ROCK, { 0.56f, 0.56f, 0.59f }, { 0.56f, 0.56f, 0.59f }, false, 0.85f, 1.1f }; // roca
        }
    }

    // Cómo crece cada forma al regenerarse (growth 0..1): el árbol es un tocón hasta STUMP_UNTIL y luego crece entero; la roca
    // común se regenera entera y la mena conserva su base (solo regenera las vetas).
    inline constexpr float STUMP_UNTIL = 0.2f;
    inline constexpr float STUMP_HEIGHT = 0.4f;
    inline constexpr float STUMP_HALF = 0.3f;

    inline bool isTree(Shape shape) { return shape == Shape::TREE || shape == Shape::CONIFER || shape == Shape::PALM || shape == Shape::JUNGLE || shape == Shape::ACACIA; }
    inline bool stump(const Look& look, float growth) { return isTree(look.shape) && growth < STUMP_UNTIL; }
    inline float treeScale(float growth) { return 0.25f + 0.75f * (growth - STUMP_UNTIL) / (1.0f - STUMP_UNTIL); }
    inline float rockScale(const Look& look, float growth) { return look.specks ? 1.0f : 0.3f + 0.7f * growth; }

    // Semilado y altura de la hitbox según su estado: el tocón y la roca pequeña también estorban.
    inline void hitbox(const Look& look, float growth, float& half, float& height) {
        half = look.half;
        height = look.height;
        if (stump(look, growth)) {
            half = STUMP_HALF;
            height = STUMP_HEIGHT;
        } else if (isTree(look.shape)) {
            const float k = treeScale(growth);
            half *= k;
            height *= k;
        } else if (look.shape == Shape::ROCK) {
            const float k = rockScale(look, growth);
            half *= k;
            height *= k;
        }
    }
}

// Nodo de recolección del mundo. Nunca desaparece: al agotarse vuelve a estar listo con el tiempo.
//  - Extraíble (árbol, roca, mena...): se golpea varias veces con su habilidad. Al agotarse deja el tocón (o la roca base) y
//    se regenera poco a poco; hasta que no termina no se puede volver a trabajar.
//  - Planta (arbusto...): crece sola; regarla lo acelera. Una vez crecida se recoge de un golpe: queda el arbusto sin frutos y
//    estos vuelven a crecer.
class ResourceNode {
    public:
    static constexpr float INTERACT_RANGE = 1.6f; // distancia desde el borde de su hitbox para poder golpearlo
    static constexpr float HIT_COOLDOWN = 0.4f;   // segundos mínimos entre golpes
    static constexpr float SHAKE_TIME   = 0.3f;
    static constexpr float SHAKE_AMOUNT = 0.07f;
    static constexpr float TEAM_WINDOW  = 1.5f;   // segundos durante los que cuenta que el otro siga trabajándolo
    static constexpr float TEAM_BONUS   = 2.0f;   // velocidad al trabajarlo jugador y pokémon a la vez
    static constexpr float VEIN_REACH   = 2.9f;   // las vetas de pared se alcanzan desde el centro del paso
    static constexpr float WORKER_WATER_STEP = 0.08f; // fracción de crecimiento por riego de un trabajador del hogar (riegan sin parar, así que es poco)
    static constexpr float WATER_STEP   = 0.1f;   // fracción de crecimiento que da un riego (con velocidad 1): cada planta se riega una sola vez por quien riega, hasta que crece

    Physics::Body body;

    // 'plant': se riega para acelerar su rebrote. 'regrowSeconds': tiempo en volver a estar listo. 'growth' (0..1): cuánto lleva.
    ResourceNode(int typeIndex, int typeId, int hitsNeeded, bool plant, float regrowSeconds, float growth,
                 const DirectX::XMFLOAT3& position, float yaw, bool waterable = true, bool ephemeral = false)
        : m_type(typeIndex), m_typeId(typeId), m_need(hitsNeeded), m_yaw(yaw), m_plant(plant),
          m_regrowSeconds((std::max)(1.0f, regrowSeconds)), m_growth(growth), m_waterable(waterable), m_ephemeral(ephemeral) {
        body.position = position;
    }

    // Una flor recogida desaparece: su hueco queda libre hasta que el hábitat haga brotar otra (respawn).
    bool gone() const { return m_gone; }
    float goneTime() const { return m_goneTime; }
    void respawn(int typeIndex, int typeId, int hitsNeeded, float growSeconds, const DirectX::XMFLOAT3& position, float yaw, bool underground) {
        m_type = typeIndex; m_typeId = typeId; m_need = hitsNeeded; m_yaw = yaw; m_regrowSeconds = (std::max)(1.0f, growSeconds);
        m_growth = 0.0f; m_hits = 0; m_wateredByPlayer = m_wateredByCompanion = false; m_gone = false; m_goneTime = 0.0f; m_harvested = false; m_plant = true; m_waterable = false; m_ephemeral = true;
        body.position = position;
        body.underground = underground;
    }

    // Parcela de cultivo: el nodo existe siempre, pero vacío (gone) hasta que se siembra; el hábitat nunca lo reutiliza para flores.
    // 'tree': parcela grande para árboles (se siembran semillas de árbol); si no, para cultivos pequeños.
    void makePlot(bool tree = false) { m_plot = true; m_plotTree = tree; m_gone = true; m_goneTime = 0.0f; m_plant = true; m_waterable = true; m_ephemeral = true; }
    // Zona de mina de la base: el nodo de mineral existe siempre pero oculto (gone) hasta que el jugador coloca la zona; al sacarle el mineral se regenera.
    void makeMineSlot() { m_slot = true; m_gone = true; m_goneTime = 0.0f; m_plant = false; m_ephemeral = false; }
    void activateMine(const DirectX::XMFLOAT3& position, float yaw) { body.position = position; m_yaw = yaw; m_gone = false; m_goneTime = 0.0f; m_growth = 1.0f; m_hits = 0; m_harvested = false; }
    // La mesa de la mina cambia de material (piedra, carbón, hierro): el nodo pasa a ser otro, entero y listo.
    void retypeMine(int typeIndex, int typeId, int hitsNeeded, float regrowSeconds) { m_type = typeIndex; m_typeId = typeId; m_need = hitsNeeded; m_regrowSeconds = (std::max)(1.0f, regrowSeconds); m_growth = 1.0f; m_hits = 0; m_harvested = false; m_gone = false; m_goneTime = 0.0f; }
    void deactivateMine() { m_gone = true; m_goneTime = 0.0f; }
    // Una parcela vuelve a quedar vacía (se retira desde el modo construcción).
    void clearPlot() { m_gone = true; m_goneTime = 0.0f; m_growth = 0.0f; m_hits = 0; m_fruitTree = false; m_fruit = 0.0f; }
    void placeAt(const DirectX::XMFLOAT3& position, float yaw) { body.position = position; m_yaw = yaw; }
    bool reserved() const { return m_slot; } // hueco de la base (parcela o mina): el hábitat nunca lo reutiliza
    bool plot() const { return m_plot; }
    bool treePlot() const { return m_plotTree; }
    // 'fruitTree': árbol frutal (palmera, jungla, cerezo): crecido no se tala, da su fruta cada cierto tiempo. El resto se tala (con sus golpes) y deja la parcela libre.
    void sow(int typeIndex, int typeId, int hitsNeeded, float growSeconds, float yaw, bool fruitTree = false) {
        m_type = typeIndex; m_typeId = typeId; m_need = hitsNeeded; m_yaw = yaw; m_regrowSeconds = (std::max)(1.0f, growSeconds);
        m_growth = 0.0f; m_hits = 0; m_wateredByPlayer = m_wateredByCompanion = false; m_gone = false; m_goneTime = 0.0f; m_harvested = false;
        m_plant = true; m_waterable = true; m_ephemeral = true;
        m_fruitTree = fruitTree; m_fruit = 0.0f;
    }

    // Árbol frutal crecido: la fruta madura sola (FRUIT_SECONDS) y se recoge directamente del árbol.
    static constexpr float FRUIT_SECONDS = 90.0f;
    bool fruitTree() const { return m_fruitTree; }
    bool fruitReady() const { return m_fruitTree && !m_gone && !growing() && m_fruit >= 1.0f; }
    float fruitRipeness() const { return m_fruit; }
    bool takeFruit() { if (!fruitReady()) return false; m_fruit = 0.0f; m_shake = SHAKE_TIME; return true; }
    // Avanza la maduración de la fruta 'seconds' segundos sin más (cálculo de ausencia: ver FarmWork).
    void ripen(float seconds) { if (m_fruitTree && !m_gone && !growing()) m_fruit = (std::min)(1.0f, m_fruit + seconds / FRUIT_SECONDS); }
    // Riego repetible (los pokémon que riegan lo hacen una y otra vez): da crecimiento sin las limitaciones de work().
    void water(float rate) {
        if (m_gone || !growing()) return;
        m_growth = (std::min)(1.0f, m_growth + WORKER_WATER_STEP * rate);
        if (m_growth >= 1.0f) m_wateredByPlayer = m_wateredByCompanion = false;
        m_shake = SHAKE_TIME * 0.5f;
    }
    // Deja la cosecha lista para un solo golpe (los trabajadores recogen de una vez lo que el jugador golpea varias veces).
    void prepareHarvest() { m_cooldown = 0.0f; m_hits = (std::max)(0, m_need - 1); }
    // Estado guardado de una parcela (crecimiento y madurez de la fruta).
    void setState(float growth, float fruit) { m_growth = (std::clamp)(growth, 0.0f, 1.0f); m_fruit = (std::clamp)(fruit, 0.0f, 1.0f); }
    void grow(float seconds) { if (!m_gone && growing()) { m_growth = (std::min)(1.0f, m_growth + seconds / m_regrowSeconds); if (m_growth >= 1.0f) m_wateredByPlayer = m_wateredByCompanion = false; } }

    int typeIndex() const { return m_type; }
    int typeId() const { return m_typeId; }
    float yaw() const { return m_yaw; }
    bool plant() const { return m_plant; }
    bool growing() const { return m_growth < 1.0f && !m_gone; } // aún no se puede recoger (o extraer)
    bool depleted() const { return m_gone || (!m_plant && growing()); } // extraíble agotado: nada que hacer hasta que se regenere
    float growth() const { return m_growth; }
    // ¿Se puede trabajar ahora? (no una flor o alga que aún crece sola, ni un nodo agotado)
    // Las flores del mundo son solo decorado: no se recogen, no dan objetos y ningún pokémon las trabaja.
    bool decor() const {
        if (m_plot || m_slot) return false;
        const ResourceStyle::Shape shape = ResourceStyle::look(m_typeId).shape;
        return shape == ResourceStyle::Shape::FLOWER || shape == ResourceStyle::Shape::TULIP || shape == ResourceStyle::Shape::SUNFLOWER;
    }
    bool workable() const { return !decor() && !depleted() && !(m_plant && growing() && !m_waterable) && !(m_fruitTree && !growing() && !fruitReady()); }
    // ¿Puede quien trabaja (jugador o su pokémon) hacerlo ahora? Una planta que crece solo se riega una vez por cada uno hasta que termina de crecer.
    bool canWork(bool byPlayer) const { return workable() && !(m_plant && growing() && (byPlayer ? m_wateredByPlayer : m_wateredByCompanion)); }
    int hits() const { return m_hits; } // golpes ya dados al extraerlo (0 = sin empezar)

    // Distancia máxima (desde el centro) a la que el jugador puede golpearlo.
    float reach() const { return m_vein ? VEIN_REACH : INTERACT_RANGE + ResourceStyle::look(m_typeId).half; }

    // Veta incrustada en la pared de una galería: un parche de mineral a ras de roca (no estorba ni se pisa). 'yaw' mira hacia fuera de la pared.
    void makeVein(float yaw) { m_vein = true; m_yaw = yaw; }
    bool vein() const { return m_vein; }
    void setRegrowSeconds(float seconds) { m_regrowSeconds = (std::max)(1.0f, seconds); }

    // Jugador y pokémon lo están trabajando a la vez: ambos van más rápido.
    float teamBonus(bool byPlayer) const { return (byPlayer ? m_companionTimer : m_playerTimer) > 0.0f ? TEAM_BONUS : 1.0f; }

    // Un paso de trabajo del jugador o su pokémon: riega si es una planta que aún crece; si no, golpea.
    // 'speed': velocidad de quien trabaja (herramienta o pokémon); mayor = menos espera hasta el siguiente paso.
    // Devuelve true si cuenta (no está agotado ni en enfriamiento).
    bool work(bool byPlayer, float speed = 1.0f) {
        if (decor() || depleted() || m_cooldown > 0.0f) return false;
        if (m_fruitTree && !growing()) return false; // el frutal crecido no se tala: se le recoge la fruta (takeFruit)
        if (m_plant && growing() && !m_waterable) return false; // las flores y algas crecen solas: no se riegan
        if (m_plant && growing()) { // regar: una vez por jugador y una por pokémon hasta que crezca (si no, las cosechas serían infinitas)
            bool& watered = byPlayer ? m_wateredByPlayer : m_wateredByCompanion;
            if (watered) return false;
            watered = true;
        }
        (byPlayer ? m_playerTimer : m_companionTimer) = TEAM_WINDOW;
        const float rate = teamBonus(byPlayer) * speed;
        if (growing()) {
            m_growth = (std::min)(1.0f, m_growth + WATER_STEP * rate);
            if (m_growth >= 1.0f) m_wateredByPlayer = m_wateredByCompanion = false;
        }
        else if (++m_hits >= m_need) {
            m_hits = 0;
            m_harvested = true;
            if (m_ephemeral) { m_gone = true; m_goneTime = 0.0f; }
            else m_growth = 0.0f; // queda el tocón / la base y empieza a regenerarse
        }
        m_cooldown = HIT_COOLDOWN / rate;
        m_shake = SHAKE_TIME;
        return true;
    }

    // true una sola vez tras el golpe que lo agota: quien lo trabaja cobra entonces el material.
    bool takeHarvest() {
        const bool harvested = m_harvested;
        m_harvested = false;
        return harvested;
    }

    // El pokémon está trabajándolo ahora mismo (aunque aún no haya completado un golpe).
    void companionWorking() { m_companionTimer = TEAM_WINDOW; }

    void update(float dt) {
        m_cooldown = (std::max)(0.0f, m_cooldown - dt);
        m_shake = (std::max)(0.0f, m_shake - dt);
        if (m_gone) m_goneTime += dt;
        else if (growing()) {
            m_growth = (std::min)(1.0f, m_growth + dt / m_regrowSeconds);
            if (m_growth >= 1.0f) m_wateredByPlayer = m_wateredByCompanion = false; // crecida: se podrá volver a regar una vez cada uno
        }
        else ripen(dt);
        m_playerTimer = (std::max)(0.0f, m_playerTimer - dt);
        m_companionTimer = (std::max)(0.0f, m_companionTimer - dt);
    }

    // Sacudida lateral tras un golpe (con amortiguación).
    float shakeOffset() const { return std::sin(m_shake * 55.0f) * SHAKE_AMOUNT * (m_shake / SHAKE_TIME); }

    // Siempre sólido, también el tocón o la roca que se está regenerando (con el tamaño que tienen en ese momento).
    Physics::World::Box solid() const {
        float half, height;
        ResourceStyle::hitbox(ResourceStyle::look(m_typeId), m_growth, half, height);
        return { { body.position.x, body.position.y + height * 0.5f, body.position.z }, { half, height * 0.5f, half } };
    }

    private:
    int m_type;
    int m_typeId;
    int m_need;
    float m_yaw;
    bool m_plant;
    float m_regrowSeconds;
    float m_growth;                // 0..1; 1 = listo
    bool m_waterable = true;       // regarla acelera su crecimiento (solo arbustos)
    bool m_ephemeral = false;      // al recogerse desaparece
    bool m_wateredByPlayer = false, m_wateredByCompanion = false; // ya regada por el jugador / por su pokémon en este crecimiento
    bool m_vein = false;           // mineral incrustado en una pared
    bool m_plot = false;           // parcela de cultivo (ver makePlot)
    bool m_plotTree = false;       // parcela de árbol
    bool m_fruitTree = false;      // árbol frutal sembrado en la parcela
    float m_fruit = 0.0f;          // 0..1 madurez de la fruta
    bool m_slot = false;
    bool m_gone = false;
    float m_goneTime = 0.0f;
    int m_hits = 0;
    bool m_harvested = false;
    float m_cooldown = 0.0f;
    float m_shake = 0.0f;
    float m_playerTimer = 0.0f;    // segundos que faltan para dar por parado al jugador
    float m_companionTimer = 0.0f; // ídem para el pokémon
};
