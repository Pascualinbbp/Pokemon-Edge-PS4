#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include <d3d11.h>
#include <DirectXMath.h>
#include <wrl/client.h>
#include "gpuMesh.hpp"
#include "model/model.hpp"
#include "../world/dayCycle.hpp"
#include "../world/scene.hpp"

// Render de la escena. Todo lo que hay en el mundo (paredes, jugador, pokémon, pokéballs...) se describe una
// sola vez como una lista de 'Draw'; esa misma lista se dibuja en el mapa de sombras y en la pantalla, así
// que todos los objetos proyectan y reciben sombras con exactamente la misma lógica.
class Renderer3D {
    public:
    void init(ID3D11Device* device);
    void render(ID3D11DeviceContext* context, const Scene& scene, int width, int height);
    void cleanup();

    // Proyección de la última imagen dibujada (la interfaz la usa para colocar los nombres sobre los pokémon).
    const DirectX::XMFLOAT4X4& projection() const { return m_proj; }

    private:
    template <typename T> using ComPtr = Microsoft::WRL::ComPtr<T>;

    using Vertex = GpuVertex;
    using Mesh = GpuMesh;

    // Datos por objeto (registro b0). Se envían traspuestos.
    struct ObjectConstants {
        DirectX::XMFLOAT4X4 worldViewProj;
        DirectX::XMFLOAT4X4 world;
        DirectX::XMFLOAT4 tint; // rgb = color, a = brillo propio
        DirectX::XMFLOAT4 fade = { 1.0f, 0.0f, 0.0f, 0.0f }; // x = fracción de píxeles que se dibujan (fundido entre niveles de detalle), y = 1: los complementarios
    };

    // Datos de todo el frame: luz, sombras, ambiente y cielo (registro b1).
    struct FrameConstants {
        DirectX::XMFLOAT4X4 invSky; // inversa de (vista sin traslación * proyección)
        DirectX::XMFLOAT4X4 lightViewProj;
        DirectX::XMFLOAT4 lightDir;
        DirectX::XMFLOAT4 lightColor;
        DirectX::XMFLOAT4 ambientSky;
        DirectX::XMFLOAT4 ambientGround;
        DirectX::XMFLOAT4 sunDir;
        DirectX::XMFLOAT4 moonDir;
        DirectX::XMFLOAT4 skyZenith;
        DirectX::XMFLOAT4 skyHorizon;
        DirectX::XMFLOAT4 skyParams;    // x = estrellas, y = tinte cálido, z = ángulo del cielo, w = segundos
        DirectX::XMFLOAT4 shadowParams; // x = tamaño de texel, y = desplazamiento por la normal, z = sesgo de profundidad
        DirectX::XMFLOAT4 cameraPos;    // xyz = posición de la cámara, w = marea (m)
        DirectX::XMFLOAT4 env;          // x = oscuridad (cueva, mina), y = densidad de la niebla, z = bajo el agua, w = radio del archipiélago
        DirectX::XMFLOAT4 fogColor;
        DirectX::XMFLOAT4 lampPos[8];   // luces del subsuelo (lámparas y cristales) más cercanas: xyz = posición, w = alcance
        DirectX::XMFLOAT4 lampColor[8]; // rgb = color de cada una
        DirectX::XMFLOAT4 keyPos;       // (sin uso: la luz direccional del sol y la luna es siempre la principal)
        DirectX::XMFLOAT4X4 lampViewProj; // matriz de la lámpara o cristal que proyecta sombras bajo tierra
        DirectX::XMFLOAT4 lampLight;    // rgb = luz de esa lámpara, w = alcance (0 = apagada)
        DirectX::XMFLOAT4 lampSource;   // xyz = posición de esa lámpara
        DirectX::XMFLOAT4 shadowAtlas;  // un solo mapa de sombras con dos zonas: x = ancho del sol, y = ancho de la lámpara, z = alto de la lámpara, w = dónde empieza (todo relativo al mapa entero)
    };
    static constexpr int kLamps = 8;

    // Entorno del frame que no sale de la luz del día: dónde está la cámara, la marea, la niebla y la oscuridad.
    struct Environment {
        DirectX::XMFLOAT3 eye = {};
        DirectX::XMFLOAT3 focus = {};   // punto que centra el mapa de sombras (el jugador)
        float tide = 0.0f;
        float darkness = 0.0f;
        bool underwater = false;
        float worldRadius = 300.0f;
    };

    // Cómo se dibuja un objeto: iluminado con el color de sus vértices, con la textura de un modelo, o brillo aditivo (rayos, destellos).
    enum class DrawKind { SOLID, MODEL, GLOW };

    // Un objeto del mundo que proyecta y recibe sombras.
    struct Draw {
        const Mesh* mesh;
        DirectX::XMFLOAT4X4 world;
        DirectX::XMFLOAT4 tint; // rgb = color que se multiplica a los vértices, a = brillo propio (0 = iluminado, 1 = sin sombreado)
        bool castsShadow;
        DrawKind kind = DrawKind::SOLID;
        ID3D11ShaderResourceView* texture = nullptr; // solo MODEL
        DirectX::XMFLOAT4 sphere = { 0.0f, 0.0f, 0.0f, -1.0f }; // esfera envolvente en el mundo (w < 0: sin esfera, nunca se descarta)
        DirectX::XMFLOAT2 fade = { 1.0f, 0.0f };  // fundido de nivel de detalle (ver ObjectConstants::fade)
        bool visible = true;                      // false: solo proyecta sombra (no se dibuja en pantalla)
        float soft = 0.0f;                        // 1: el objeto proyecta su sombra con una malla simplificada (árboles): al recibirla se tolera ese desajuste para que no se moteen sus hojas
    };

    // Los seis planos de un volumen de visión (cámara o luz), con la normal hacia dentro.
    struct Frustum {
        DirectX::XMFLOAT4 plane[6];
        static Frustum make(DirectX::CXMMATRIX viewProj);
        bool sees(const DirectX::XMFLOAT3& center, float radius) const;
    };

    // Medidas de rendimiento: se escriben en app.log cada pocos segundos ([PERF]) para ver qué cuesta.
    struct PerfStats {
        int frames = 0;
        double frameSum = 0.0, frameMax = 0.0, collectSum = 0.0, shadowSum = 0.0, mainSum = 0.0;
        long long collected = 0, shadowDraws = 0, mainDraws = 0, shadowTris = 0, mainTris = 0, culled = 0, nodes = 0;
        double lastFrame = 0.0, lastLog = 0.0;
    };
    mutable PerfStats m_perf;
    mutable long long m_drawCount = 0, m_triCount = 0, m_cullCount = 0;
    std::unordered_map<int, const RenderModel*> m_treeModels; // modelo de árbol por (tipo, etapa, lejano) sin buscar por nombre cada frame
    const RenderModel* treeModel(int typeId, int stage, int level); // level 0 = completo, 1 = medio (_mid), 2 = lejano (_lod)

    static Mesh createMesh(ID3D11Device* device, const void* vertices, UINT vertexCount, UINT stride,
        const std::vector<uint16_t>& indices);

    // Un trozo de malla del mundo (terreno o agua): se descarta entero si queda fuera del alcance de la cámara.
    struct Chunk {
        Mesh mesh;
        DirectX::XMFLOAT3 center = {};
        float radius = 0.0f;
    };
    template <typename VertexFn, typename KeepFn>
    static std::vector<Chunk> buildChunks(ID3D11Device* device, int nodes, VertexFn vertexAt, KeepFn keepCell);
    static std::vector<Chunk> createTerrain(ID3D11Device* device, const HabitatMap& habitats, const Physics::World& world, const GameData& data);
    static std::vector<Chunk> createWater(ID3D11Device* device, const HabitatMap& habitats, const Physics::World& world);
    static std::vector<Chunk> createSkyBase(ID3D11Device* device, const HabitatMap& habitats); // base de nube de cada isla del cielo
    static std::vector<Chunk> createUnderground(ID3D11Device* device, const HabitatMap& habitats, const GameData& data); // suelo, techo y paredes de las galerías
    static std::vector<Chunk> createCaveWater(ID3D11Device* device, const HabitatMap& habitats); // lagos subterráneos
    static Mesh createOcean(ID3D11Device* device);
    static Mesh createCone(ID3D11Device* device);
    static Mesh createCube(ID3D11Device* device);
    static Mesh createCylinder(ID3D11Device* device); // cilindro unitario blanco (radio 1, de y = 0 a y = 1), con tapas
    static Mesh createIsland(ID3D11Device* device);
    static Mesh createRing(ID3D11Device* device, float innerRatio);   // tubo de radio exterior 1, altura 1 y hueco de radio innerRatio (con paredes por dentro)
    const Mesh& ring(float innerRatio);
    static Mesh createSphere(ID3D11Device* device, bool dome = false); // pokéball o, con dome, la semiesfera superior blanca
    static Mesh createStar(ID3D11Device* device);
    static Mesh createBeam(ID3D11Device* device); // cono abierto a lo largo de +Z: estrecho en z = 0 (la bola) y ancho en z = 1 (el pokémon)
    static DirectX::XMMATRIX lightViewProj(const DirectX::XMFLOAT3& lightDir, const DirectX::XMFLOAT3& focus);
    static DirectX::XMMATRIX lampViewProj(const DirectX::XMFLOAT3& lampPos, float reach);

    void collect(const Scene& scene);
    void add(const Mesh& mesh, DirectX::CXMMATRIX world, const DirectX::XMFLOAT4& tint, bool castsShadow = true,
        DrawKind kind = DrawKind::SOLID, ID3D11ShaderResourceView* texture = nullptr);
    // Instancia de un modelo cargado: cada pieza con su apertura (ModelPose) y todo bajo la transformación 'world'.
    void addModel(const RenderModel& model, DirectX::CXMMATRIX world, const DirectX::XMFLOAT4& tint, const ModelPose& pose, bool castsShadow = true);
    void addBall(int ballType, const DirectX::XMFLOAT3& position, float yaw, float spin, float roll, float lid, float scale, float glow);
    void addTransfer(const BallTransfer& transfer, const DirectX::XMFLOAT3& creature, float creatureSize);
    void addBall(const Pokeball& ball, float scale = 1.0f) { addBall(ball.typeId, ball.body.position, ball.yaw, ball.spin, ball.twist, 0.0f, scale, 0.0f); }
    void addCapture(const CaptureSequence& sequence);
    void addGlowBetween(const DirectX::XMFLOAT3& from, const DirectX::XMFLOAT3& to, float width, const DirectX::XMFLOAT4& tint);
    void addPlayer(const Scene& scene);
    bool addToolModel(const Scene& scene, PlayerAction action, const std::string& name, DirectX::CXMMATRIX hand);
    void addWateringCan(DirectX::CXMMATRIX hand);
    void addSky(const Scene& scene, float time);
    void addGeysers(const Scene& scene, float time);
    void addUnderground(const Scene& scene); // decorado de las galerías cercanas (estalactitas, raíles, lámparas...) y sus luces
    void addChest(const Chest& chest);
    void addPlot(const Crops::Plot& plot, float size);
    void addStation(const Scene& scene);
    void addWorkTables(const Scene& scene);
    void addBuildGhost(const Scene& scene);
    void addNode(const ResourceNode& node);
    const GameData* m_stageData = nullptr; // datos del juego del fotograma actual (solo lectura)
    void addGroundItem(const GroundItem& item);
    void addFruit(const Fruit& fruit);
    void addArena(const Scene& scene);
    void addPotionFx(const Scene& scene, DirectX::CXMMATRIX hand);
    void addFootprints(const Scene& scene);
    void addMachine(const ResearchMachine& machine);
    void addBoard(const Scene& scene);
    void addStatue(const Scene& scene);
    void addIncubator(const Scene& scene);
    void addLegendZones(const Scene& scene);
    void addPortal(const Portal& portal, const DirectX::XMFLOAT3& accent);
    void addFarm(const Scene& scene);
    void addProfessor(const Scene& scene);
    void addPerson(const DirectX::XMFLOAT3& p, float yaw, const DirectX::XMFLOAT3& outfit, float phase = 0.0f, float walking = 0.0f, float reach = 0.0f);
    void addTrainers(const Scene& scene);
    void addStarterMachine(const Scene& scene);
    void addBattle(const Scene& scene);
    void addCreature(const DirectX::XMFLOAT3& position, float size, float yaw, int speciesId, bool shiny);
    void setObject(ID3D11DeviceContext* context, DirectX::CXMMATRIX world, DirectX::CXMMATRIX worldViewProj,
        const DirectX::XMFLOAT4& tint, float fade = 1.0f, bool fadeInvert = false, float soft = 0.0f) const;
    void drawIndexed(ID3D11DeviceContext* context, const Mesh& mesh) const;
    void drawAll(ID3D11DeviceContext* context, DirectX::CXMMATRIX viewProj, bool shadowPass) const;
    void drawGlow(ID3D11DeviceContext* context, DirectX::CXMMATRIX viewProj) const;
    void drawChunks(ID3D11DeviceContext* context, const std::vector<Chunk>& chunks, DirectX::CXMMATRIX viewProj, float range) const;
    void drawWater(ID3D11DeviceContext* context, DirectX::CXMMATRIX viewProj) const;
    void renderShadowMap(ID3D11DeviceContext* context, DirectX::CXMMATRIX lightViewProj, UINT x, UINT size, bool clear) const;
    void drawShadowTerrain(ID3D11DeviceContext* context, DirectX::CXMMATRIX lightViewProj) const;
    void updateFrame(ID3D11DeviceContext* context, const DayCycle::Lighting& light, DirectX::CXMMATRIX view,
        DirectX::CXMMATRIX lightViewProj, const Environment& env, const DirectX::XMFLOAT4& keyPos);

    ComPtr<ID3D11VertexShader> m_vertexShader;
    ComPtr<ID3D11PixelShader> m_pixelShader;
    ComPtr<ID3D11InputLayout> m_inputLayout;
    ComPtr<ID3D11VertexShader> m_shadowVertexShader;
    ComPtr<ID3D11VertexShader> m_skyVertexShader;
    ComPtr<ID3D11PixelShader> m_skyPixelShader;
    ComPtr<ID3D11Buffer> m_objectBuffer;
    ComPtr<ID3D11Buffer> m_frameBuffer;
    ComPtr<ID3D11DepthStencilState> m_skyDepth;     // el cielo ignora la profundidad
    ComPtr<ID3D11DepthStencilView> m_shadowDsv;     // mapa de sombras (profundidad desde la luz)
    ComPtr<ID3D11ShaderResourceView> m_shadowSrv;
    DirectX::XMFLOAT4X4 m_lampMatrix = {};
    DirectX::XMFLOAT4 m_lampLightValue = {};
    DirectX::XMFLOAT4 m_lampSourceValue = {};
    ComPtr<ID3D11SamplerState> m_shadowSampler;     // comparación con filtrado: bordes suaves
    ComPtr<ID3D11RasterizerState> m_shadowRaster;   // con sesgo según la pendiente
    ComPtr<ID3D11VertexShader> m_waterVertexShader; // agua: olas, marea, corriente
    ComPtr<ID3D11PixelShader> m_waterPixelShader;   // agua: transparencia por profundidad, espuma, reflejo
    ComPtr<ID3D11BlendState> m_waterBlend;
    ComPtr<ID3D11DepthStencilState> m_waterDepth;   // el agua prueba la profundidad pero no la escribe
    ComPtr<ID3D11RasterizerState> m_noCull;         // el agua se ve también desde abajo
    ComPtr<ID3D11PixelShader> m_modelPixelShader;   // modelos con textura
    ComPtr<ID3D11PixelShader> m_glowPixelShader;    // brillo aditivo
    ComPtr<ID3D11BlendState> m_additiveBlend;
    ComPtr<ID3D11SamplerState> m_modelSampler;

    std::vector<Chunk> m_terrain; // relieve coloreado según hábitat, altura y pendiente; se rehace cuando cambia el mapa
    std::vector<Chunk> m_water;   // superficie del agua (mar, ríos, lagos, charcas, cascadas)
    mutable bool m_inCave = false;                       // la cámara está bajo tierra: el mapa de sombras solo usa objetos de esa capa
    const Scene* m_scene = nullptr;                      // la escena que se está recogiendo (para saber en qué capa está cada objeto)
    std::vector<Chunk> m_cave;    // galerías de cuevas y minas
    std::vector<Chunk> m_caveWater; // agua subterránea
    float m_clock = 0.0f;           // tiempo de la escena que se está dibujando (animaciones de adorno)
    std::vector<Chunk> m_skyBase;   // base de nube bajo cada isla del cielo
    struct Lamp { DirectX::XMFLOAT3 position; float reach; DirectX::XMFLOAT3 color; float distance; bool aura = false; }; // aura: luz propia del pokémon con (Bioluminiscencia), ilumina también de noche y bajo el agua
    std::vector<Lamp> m_lamps;    // luces del subsuelo cercanas a la cámara (las kLamps más próximas se envían al shader)
    Mesh m_ocean;                 // el mar hasta el horizonte, fuera del archipiélago
    Mesh m_cone;                  // la base rocosa de la isla del cielo
    ID3D11Device* m_device = nullptr;
    ID3D11DeviceContext* m_context = nullptr; // el de render(): lo usan los modelos con huesos al colocarse
    bool m_worldBuilt = false;
    unsigned m_worldSeed = 0;
    DirectX::XMFLOAT3 m_focus = {}; // posición del jugador en el último frame (el detalle de los árboles cuenta la distancia a la cámara y al jugador: los de al lado nunca se ven lejanos)
    DirectX::XMFLOAT3 m_eye = {}; // posición de la cámara en el último frame (recorte del terreno)
    float m_glow = 0.0f;   // cuánto brilla el jugador (Bioluminiscencia), 0..1
    float m_sunLevel = 1.0f;      // fuerza de la luz del sol (o la luna): se apaga al pasar a una lámpara y se enciende al volver a la superficie
    float m_lampLevel = 0.0f;     // fuerza de la lámpara que proyecta sombras (luz puntual)
    float m_caveBlend = 0.0f;     // 0 = ambiente de superficie, 1 = ambiente de cueva
    bool m_keyValid = false;
    DirectX::XMFLOAT3 m_keyPos = {};            // posición de esa lámpara
    DirectX::XMFLOAT3 m_keyColor = { 1.0f, 1.0f, 1.0f };
    float m_keyReach = 8.0f;
    mutable DirectX::XMFLOAT4 m_shadowSkip = { 0.0f, 0.0f, 0.0f, -1.0f }; // lámpara que se excluye del mapa de sombras (w < 0: ninguna)
    float m_darkness = 0.0f;      // oscuridad actual (suave al entrar y salir de cuevas)

    Mesh m_island; // malla plana de la isla de la granja
    std::unordered_map<int, Mesh> m_rings; // tubos huecos ya creados, por radio interior (milésimas)
    Mesh m_cylinder; // cilindro unitario: plataformas y pedestales redondos
    Mesh m_cube;   // cubo unitario blanco centrado en el origen: paredes, pokémon y su morro (se tiñe al dibujar)
    Mesh m_sphere; // pokéball: mitad tintada con el color del tipo, banda oscura y mitad blanca
    Mesh m_dome;   // semiesfera blanca de los objetos sueltos
    Mesh m_star;   // estrella de la animación de captura
    Mesh m_beam;   // rayo rojo de la captura
    ModelCache m_models;                  // modelos .glb cargados una sola vez
    // Modelo de pokéball de cada tipo (PokeballStyle::look): se carga una sola vez y lo comparten todas las bolas de ese modelo.
    struct BallModel { const RenderModel* model = nullptr; int lid = -1; };
    const BallModel& ballModel(int ballType);
    std::unordered_map<std::string, BallModel> m_ballModels;
    struct ChestModel { const RenderModel* model = nullptr; int lid = -1; };
    const ChestModel& chestModel(const char* name);
    std::unordered_map<std::string, ChestModel> m_chestModels;

    std::vector<Draw> m_draws; // se reutiliza entre frames

    // La proyección solo se recalcula cuando cambia el aspecto de la ventana o el campo de visión (apuntado).
    DirectX::XMFLOAT4X4 m_proj = {};
    float m_aspect = 0.0f;
    float m_fov = 0.0f;
};
