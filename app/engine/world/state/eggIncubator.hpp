#pragma once
#include <algorithm>
#include <array>
#include <vector>
#include <DirectXMath.h>
#include "../../physics/physicsWorld.hpp"
#include "../../../models/gameData.hpp"

// La incubadora del punto de partida: una máquina donde se meten huevos pokémon y eclosionan solos pasado un tiempo que depende de la rareza (egg.incubator_seconds_per_rarity
// segundos por punto de rareza: un huevo común tarda 1 vez ese valor; uno excepcional, 6). Tiene varios huecos y cada huevo corre su propio tiempo. Lógica pura: la escena mete
// los huevos y recoge los que terminan, el renderizador la dibuja y la interfaz muestra su estado.
class EggIncubator {
    public:
    DirectX::XMFLOAT3 position = { 0.0f, Physics::World::START_HEIGHT, 0.0f }; // dónde está construida (la fija la escena desde la estación de la base)
    float yaw = 0.0f;
    bool built = false;                      // sin construir no existe: ni se ve, ni se usa, ni corre el tiempo
    static constexpr float REACH = 3.2f;     // a esta distancia (en horizontal) se puede usar
    static constexpr float HALF = 0.85f;      // medio lado de la base (sólida)
    static constexpr float HEIGHT = 1.5f;
    static constexpr int SLOTS = 3;
    static constexpr float DEFAULT_SECONDS_PER_RARITY = 8.0f; // tiempos de prueba: muy cortos

    struct Slot {
        int itemId = -1;       // el huevo (objeto) que hay dentro; -1 = hueco libre
        int rarity = 0;
        float elapsed = 0.0f;
        float total = 1.0f;
        bool busy() const { return itemId >= 0; }
        float progress() const { return busy() ? (std::min)(1.0f, elapsed / (std::max)(total, 0.001f)) : 0.0f; }
    };

    std::array<Slot, SLOTS> slots;
    int selected = 0; // el huevo (de los que lleva el jugador) que se meterá al usarla

    void setup(const GameData& data) {
        m_secondsPerRarity = (std::max)(0.5f, data.setting("egg.incubator_seconds_per_rarity", DEFAULT_SECONDS_PER_RARITY));
        slots = {};
        selected = 0;
    }
    float duration(int rarity) const { return m_secondsPerRarity * static_cast<float>((std::max)(rarity, 1)); }
    int freeSlot() const { for (int i = 0; i < SLOTS; ++i) if (!slots[static_cast<size_t>(i)].busy()) return i; return -1; }
    int busyCount() const { int n = 0; for (const Slot& s : slots) if (s.busy()) ++n; return n; }

    // Mete un huevo (rareza = typeId del objeto) en el primer hueco libre. Devuelve false si está llena.
    bool insert(const Item& egg) {
        const int i = freeSlot();
        if (i < 0) return false;
        Slot& s = slots[static_cast<size_t>(i)];
        s.itemId = egg.id;
        s.rarity = egg.typeId;
        s.elapsed = 0.0f;
        s.total = duration(egg.typeId);
        return true;
    }
    // Restaura un hueco guardado (la partida recuerda qué huevo había y cuánto llevaba).
    void restore(const Item& egg, float elapsed) {
        if (!insert(egg)) return;
        for (int i = SLOTS - 1; i >= 0; --i) if (slots[static_cast<size_t>(i)].itemId == egg.id && slots[static_cast<size_t>(i)].elapsed == 0.0f) { slots[static_cast<size_t>(i)].elapsed = (std::max)(0.0f, elapsed); break; }
    }

    // Avanza el tiempo; devuelve la rareza de cada huevo que acaba de eclosionar.
    std::vector<int> update(float dt) {
        std::vector<int> hatched;
        if (!built) return hatched;
        for (Slot& s : slots) {
            if (!s.busy()) continue;
            s.elapsed += dt;
            if (s.elapsed >= s.total) { hatched.push_back(s.rarity); s = Slot{}; }
        }
        return hatched;
    }

    Physics::World::Box solid() const { return { { position.x, position.y + HEIGHT * 0.5f, position.z }, { HALF, HEIGHT * 0.5f, HALF } }; }

    private:
    float m_secondsPerRarity = DEFAULT_SECONDS_PER_RARITY;
};
