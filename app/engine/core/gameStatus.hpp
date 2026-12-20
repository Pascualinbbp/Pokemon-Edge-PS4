#pragma once
#include <string>
#include <vector>
#include <DirectXMath.h>
#include "../../models/gameData.hpp"
#include "promptAction.hpp"
#include "../world/habitat/habitatMap.hpp"
#include "../world/state/exploration.hpp"
#include "../world/state/inventory.hpp"

// Avisos grandes en pantalla.
enum class Notice { NONE, CAPTURED, ESCAPED, LUCKY, SUPER_LUCKY, OUT_OF_STOCK, REWARD, LEVEL_UP, FAINTED, INFO };

// Nombre que se dibuja sobre un pokémon (posición en el mundo, sobre su cabeza).
struct NameTag {
    DirectX::XMFLOAT3 position;
    std::string text; // "Nombre  Nv. 12"
    bool shiny = false;
};

// Un pokémon del equipo para la lista lateral del juego.
struct TeamEntry {
    const PokemonSpecies* species = nullptr;
    int level = 1;
    bool shiny = false;
    int ballId = -1;     // pokéball con la que se capturó
    bool active = false; // el que acompaña al jugador
    bool fainted = false; // sin PS (se ve en gris)
};

// Estado del juego que la interfaz necesita mostrar (el HUD no conoce la escena).
struct GameStatus {
    float aimBlend = 0.0f;      // 0 = cámara normal, 1 = cámara de apuntado completa
    Notice notice = Notice::NONE;
    bool locked = false;        // cámara fijada a un objetivo
    const Inventory* inventory = nullptr; // inventario (válido durante el frame)
    const GameData* data = nullptr;              // datos de juego (nombres de objetos...)
    bool aiming = false;                         // modo captura activo
    bool canLock = false;                        // hay un pokémon al que fijar la cámara
    const char* interactVerb = nullptr;          // acción disponible junto a un cofre o recurso ("Abrir", "Talar"...)
    const std::string* interactTarget = nullptr; // sobre qué ("Cofre común", "Árbol"...)
    const std::string* missingSkill = nullptr;   // habilidad que falta para trabajar el recurso cercano ("Talar"...)
    int missingLevel = 0;                        // nivel que exige ese recurso
    float interactTime = -1.0f;                  // tiempo restante del aviso (1 = recién aparecido, 0 = se acaba); <0 = sin límite
    bool interactOnScreen = false;               // la ayuda de interacción va fija en la pantalla, no sobre el objeto
    DirectX::XMFLOAT3 interactPos = {};          // dónde se dibuja la ayuda de interacción (sobre lo que se usa)
    DirectX::XMFLOAT3 missingPos = {};           // y el aviso de lo que falta (sobre el recurso)
    const HabitatMap* habitatMap = nullptr;      // mapa de hábitats (para el minimapa)
    float playerX = 0.0f, playerZ = 0.0f, playerYaw = 0.0f;
    const Exploration* exploration = nullptr;    // lo explorado (mapa grande)
    bool farm = false;                           // el jugador está en la granja (mundo plano): su mapa está siempre completo
    float farmX = 0.0f, farmZ = 0.0f, farmHalf = 0.0f; // centro y semilado del recinto de la granja
    std::vector<DirectX::XMFLOAT3> farmMarks;    // (x, z, tipo) de lo que muestra el mapa de la granja: 0 parcela, 1 portal
    std::vector<DirectX::XMFLOAT4> mapBlocks;    // construcciones fijas (x, z, semilado x, semilado z) para los mapas
    const std::string* habitatName = nullptr;    // hábitat dominante donde está el jugador
    int weatherId = 1;                           // id del clima (para su logo; 1 = sol cuando está despejado)
    const std::string* weatherName = nullptr;    // clima más fuerte donde está el jugador (nullptr = despejado)
    float dayAngle = 0.0f;                       // posición del sol: 0..π de día, π..2π de noche
    const char* companionMode = nullptr;         // modo del pokémon que acompaña (nullptr = no hay)
    std::vector<NameTag> nameTags;               // nombres sobre los pokémon visibles
    std::vector<TeamEntry> team;                 // el equipo, para la lista lateral
    int playerLevel = 1;                         // nivel del jugador, su experiencia (0..1) y su límite de nivel
    float playerXp = 0.0f;
    int levelCap = 1;
    DirectX::XMFLOAT4X4 viewProj = {};           // vista * proyección (para colocar los nombres en pantalla)
    const std::string* noticeText = nullptr;     // segunda línea del aviso (recompensa obtenida, pokémon capturado...)

    // Mundo vertical: temperatura, altura, aire, región y capa.
    float temperature = 20.0f;                   // °C donde está el jugador (baja con la altura)
    bool burning = false;                        // ardiendo por la lava
    int spring = 0;                              // aguas termales: 0 fuera, 1 curando, 2 pasado de tiempo (hace daño)
    float springLeft = 0.0f;                     // segundos de curación que quedan en la charca
    float altitude = 0.0f;                       // m sobre el mar
    float health = 1.0f;                         // vida (0..1)
    const std::string* deathTitle = nullptr;     // por qué se desmayó y dónde despierta (pantalla de carga)
    const std::string* deathDetail = nullptr;
    float loading = 0.0f;                        // 0..1: pantalla de carga tras desmayarse
    float warp = 0.0f;                           // 0..1: velo que cubre la pantalla al cambiar de mapa por un portal
    float hurt = 0.0f;                           // 0..1: destello de dolor
    float heal = 0.0f;                           // 0..1: brillo de curación
    float oxygen = 1.0f;                         // aire restante (0..1)
    bool showOxygen = false;                     // el medidor solo se ve bajo el agua o recuperándose
    bool exhausted = false;                      // sin aire
    bool underwater = false;                     // la cámara está bajo el agua (se tiñe la pantalla)
    float darkness = 0.0f;                       // 0..1: cueva o mina (se desvanece hacia la bocana)
    int layer = 1;                               // capa del mapa en que está el jugador (HabitatMap::Layer)
    bool climbing = false, swimming = false, diving = false;
    const std::string* regionName = nullptr;     // cueva, mina o isla del cielo (nullptr = mundo abierto)
    std::vector<Prompt> prompts;                 // ayudas inferiores (pescar, bucear...)

    // Pesca: el corcho y la línea.
    bool fishing = false;
    DirectX::XMFLOAT3 bobber = {};
    float biteAlert = 0.0f;                      // 0..1 mientras pica (el corcho se hunde)

    // Pokémon al que se apunta dentro del rango de lanzamiento.
    bool hasAimTarget = false;
    bool aimOwned = false;      // el objetivo es el pokémon de otro entrenador: no se captura (sin probabilidad)
    int chancePercent = 0;      // porcentaje de captura (ya con bonificaciones)
    bool behind = false;        // bonificación por la espalda
    bool hidden = false;        // bonificación por sigilo (oculto entre matorrales)
    bool eating = false;        // bonificación: el pokémon está comiendo

    // Radio: emisora sintonizada (0 = apagada) y rueda de emisoras (apertura 0..1, cursor en píxeles respecto al centro y emisora señalada: -1 ninguna, -2 fuera).
    int radioStation = 0;
    float radioFade = 0.0f;
    float radioCursorX = 0.0f, radioCursorY = 0.0f;
    int radioHover = -1;

    // Combate contra un legendario invocado en la estatua del inicio: elección del legendario junto a la estatua y, en combate, su vida y el menú de movimientos.
    struct LegendHud {
        bool picking = false;           // junto a la estatua sin legendario invocado
        std::string choice;             // el legendario que se invocará
        bool active = false;            // combate en curso
        bool surrendered = false;       // debilitado: ya se puede capturar
        int attempts = 0;               // pokéballs que quedan para capturarlo
        std::string bossName;
        int bossLevel = 0;
        float bossHp = 1.0f;
        float shield = 0.0f;            // segundos de protección que quedan
        int selected = 0;               // movimiento resaltado
        struct Move { std::string name; int typeId = -1; float cooldown = 0.0f; float total = 1.0f; bool damaging = true; };
        std::vector<Move> moves;
    } legend;

    struct EggHud {
        bool inReach = false;           // junto a la incubadora
        std::string choice;             // el huevo que se meterá (vacío si no lleva ninguno)
        int choices = 0;                // cuántos tipos de huevo lleva
        struct Slot { bool busy = false; int rarity = 0; float progress = 0.0f; float remaining = 0.0f; };
        std::vector<Slot> slots;
    } eggs;
};
