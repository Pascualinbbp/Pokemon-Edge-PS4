#include <cstdio>
#include <cstdlib>
#include <chrono>
#include "renderer3D.hpp"
#include "../../utils/graphics/d3dUtil.hpp"
#include "../world/style/habitatStyle.hpp"
#include "../world/style/itemStyle.hpp"
#include "../world/style/pokemonStyle.hpp"
#include "undergroundGeometry.hpp"
#include "../../utils/core/crashUtil.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

using namespace DirectX;
using Microsoft::WRL::ComPtr;

namespace {
    // Normal de un anillo del cuerpo del jugador: horizontal hacia fuera con algo de inclinación vertical.
    XMFLOAT3 ringNormal(float theta, float tilt) {
        const float x = std::cos(theta), z = std::sin(theta);
        const float n = std::sqrt(1.0f + tilt * tilt);
        return { x / n, tilt / n, z / n };
    }

    // Añade un triángulo orientado hacia fuera (cara frontal = sentido horario visto desde fuera) en una
    // forma convexa centrada en 'center'. Así no hay que acertar el orden de los vértices a mano.
    template <typename V>
    void addOutward(std::vector<uint16_t>& indices, const std::vector<V>& vertices, int a, int b, int c, const XMFLOAT3& center) {
        const XMVECTOR pa = XMLoadFloat3(&vertices[a].pos);
        const XMVECTOR pb = XMLoadFloat3(&vertices[b].pos);
        const XMVECTOR pc = XMLoadFloat3(&vertices[c].pos);
        const XMVECTOR normal = XMVector3Cross(XMVectorSubtract(pb, pa), XMVectorSubtract(pc, pa));
        const XMVECTOR centroid = XMVectorScale(XMVectorAdd(XMVectorAdd(pa, pb), pc), 1.0f / 3.0f);
        const XMVECTOR outward = XMVectorSubtract(centroid, XMLoadFloat3(&center));
        if (XMVectorGetX(XMVector3Dot(normal, outward)) < 0.0f) std::swap(b, c);
        indices.push_back(static_cast<uint16_t>(a));
        indices.push_back(static_cast<uint16_t>(b));
        indices.push_back(static_cast<uint16_t>(c));
    }

    XMMATRIX wallWorld(const Physics::World::Box& wall) {
        return XMMatrixScaling(wall.half.x * 2.0f, wall.half.y * 2.0f, wall.half.z * 2.0f) *
               XMMatrixTranslation(wall.center.x, wall.center.y, wall.center.z);
    }

    const XMFLOAT4 kWhite = { 1.0f, 1.0f, 1.0f, 0.0f };
    const XMFLOAT4 kWallTint = { 0.62f, 0.58f, 0.52f, 0.0f };
    const XMFLOAT4 kNoseTint = { 1.0f, 0.90f, 0.15f, 0.0f };

    // Mapa de sombras: una proyección ortográfica centrada en el jugador (el mundo es enorme) cuyo centro salta de texel en
    // texel, así las sombras no "nadan" al moverse. Vista desde la dirección de la luz activa.
#if defined(__ORBIS__) // la PS4 dibuja por software: el modelo completo se queda en un radio menor
    constexpr float kLod1 = 14.0f, kLodBand1 = 3.0f; // árboles: completo hasta ~22 m, medio (_mid) hasta ~48 m y lejano (_lod) más allá; el cambio se funde en bandas
    constexpr float kLod2 = 36.0f, kLodBand2 = 5.0f;
#else
    constexpr float kLod1 = 20.0f, kLodBand1 = 4.0f; // árboles: completo hasta ~32 m, medio (_mid) hasta ~70 m y lejano (_lod) más allá; el cambio se funde en bandas
    constexpr float kLod2 = 52.0f, kLodBand2 = 6.0f;
#endif
    constexpr float kNodeDrawRange = 90.0f; // los materiales de recolección más lejos no se dibujan
    constexpr float kCaveDrawRange = 90.0f; // las galerías (y su decorado) más lejos no se dibujan
    constexpr float kLampRange = 50.0f;     // las luces del subsuelo más lejos no cuentan
#if defined(__ORBIS__) // la PS4 rasteriza el mapa por software: menos área y menos texels (el borde se funde, no se corta)
    constexpr UINT kShadowMapSize = 1024;
    constexpr float kShadowHalfExtent = 40.0f; // radio de mundo que recibe sombras alrededor del jugador
#else
    constexpr UINT kShadowMapSize = 2048;
    constexpr float kShadowHalfExtent = 64.0f;
#endif
#if defined(__ORBIS__)
    constexpr UINT kLampMapSize = 512;
#else
    constexpr UINT kLampMapSize = 1024;
#endif
    constexpr float kShadowCasterRange = kShadowHalfExtent * 0.92f; // los árboles más lejos del foco no proyectan sombra (ya cae fuera del mapa o en su borde fundido)
    constexpr float kShadowFullLod = 12.0f; // (sin uso: la sombra de los árboles usa una única malla)    // solo los árboles tan cerca del foco proyectan su sombra con el modelo medio; el resto con el más simple (la sombra no cambia de forma con la distancia a la cámara)
    constexpr float kLightDistance = 400.0f;
    constexpr float kLightDepth = 500.0f;      // profundidad total del volumen de sombras (cubre desde el mar hasta la isla del cielo)
    constexpr float kFarPlane = 700.0f;
    constexpr float kTerrainDrawRange = 640.0f; // los trozos de terreno más lejos no se dibujan
    constexpr int kChunkCells = 32;             // celdas por lado de cada trozo de terreno (33 x 33 vértices: cabe en índices de 16 bits)
    constexpr float kFogDensity = 0.0020f;
    constexpr float kWaterFogDensity = 0.07f;
    constexpr float kOceanHalf = 1500.0f;
    constexpr float kHip = 0.62f;               // altura de la cadera del personaje
    constexpr float HOOK_ANIM_TIME = 1.5f;      // lo que dura la animación de recoger la caña con el pokémon enganchado
    constexpr float kShadowNormalOffset = 0.08f; // evita el moteado en superficies casi paralelas a la luz
    constexpr float kShadowDepthBias = 0.00015f;

    constexpr const char* kShaderCode = R"(
        cbuffer Object : register(b0) {
            matrix WorldViewProj;
            matrix World;
            float4 Tint;
            float4 Fade;
        }
        cbuffer Frame : register(b1) {
            matrix InvSky;
            matrix LightViewProj;
            float4 LightDir;
            float4 LightColor;
            float4 AmbientSky;
            float4 AmbientGround;
            float4 SunDir;
            float4 MoonDir;
            float4 SkyZenith;
            float4 SkyHorizon;
            float4 SkyParams;
            float4 ShadowParams; // x = texel, y = desplazamiento por la normal, z = sesgo
            float4 CameraPos;    // xyz = cámara, w = marea
            float4 Env;          // x = oscuridad, y = densidad de niebla, z = bajo el agua, w = radio del archipiélago
            float4 FogColor;
            float4 LampPos[8];   // xyz = posición, w = alcance
            float4 LampColor[8];
            float4 KeyPos;       // (sin uso)
            matrix LampViewProj; // lámpara de la cueva con su propio mapa de sombras
            float4 LampLight;    // rgb = su luz, w = alcance (0 = apagada)
            float4 LampSource;   // xyz = su posición
            float4 ShadowAtlas;  // un solo mapa de sombras con dos zonas (sol y lámpara): ver Renderer3D
        }
        Texture2D ShadowMap : register(t0);
        SamplerComparisonState ShadowSampler : register(s0);

        // --- Objetos iluminados ---
        struct VS_IN { float3 pos : POSITION; float3 nrm : NORMAL; float4 col : COLOR; };
        struct PS_IN { float4 pos : SV_POSITION; float3 nrm : TEXCOORD0; float3 wpos : TEXCOORD1; float4 col : COLOR; };

        PS_IN VS(VS_IN input) {
            PS_IN output;
            output.pos = mul(float4(input.pos, 1.0f), WorldViewProj);
            output.wpos = mul(float4(input.pos, 1.0f), World).xyz;
            output.nrm = mul(input.nrm, (float3x3)World);
            output.col = input.col;
            return output;
        }

        // Fracción de luz directa que llega a un punto (1 = iluminado, 0 = en sombra). Promedia 3x3 lecturas
        // con comparación por hardware: el borde de la sombra (y la penumbra de una sombra tapada a medias) es suave.
        // 'ndl' = coseno entre la normal y la luz: con luz rasante el desplazamiento por la normal crece (si no, rayas y goteo de luz en el suelo y los troncos).
        float Shadow(float3 wpos, float3 n, float ndl, float soft) {
            float4 lp = mul(float4(wpos + n * ShadowParams.y * (1.0f + 3.0f * (1.0f - ndl)), 1.0f), LightViewProj);
            if (lp.w <= 0.0001f) return 1.0f; // detrás de la luz puntual
            lp.xyz /= lp.w; // proyección en perspectiva (luz puntual); en la direccional w vale 1
            float2 uv = lp.xy * float2(0.5f, -0.5f) + 0.5f;
            float depth = lp.z - ShadowParams.z * (KeyPos.w > 0.0f ? 6.0f : 1.0f) - soft * 0.0012f; // 'soft' (árboles): su sombra sale de una malla simplificada, así que la propia copa debe ignorarla
            if (uv.x < 0.0f || uv.x > 1.0f || uv.y < 0.0f || uv.y > 1.0f || lp.z > 1.0f) return 1.0f; // fuera del volumen de sombras: iluminado
            float2 edge = abs(uv * 2.0f - 1.0f);
            float edgeFade = smoothstep(0.80f, 1.0f, max(edge.x, edge.y)); // la sombra se funde hacia el borde del mapa en vez de cortarse de golpe
            float sum = 0.0f;
            [unroll] for (int y = -1; y <= 1; ++y) { // 3x3 lecturas separadas un texel, cada una con comparación bilineal por hardware: penumbra ancha y estable (sin dientes ni parpadeo)
                [unroll] for (int x = -1; x <= 1; ++x) {
                    sum += ShadowMap.SampleCmpLevelZero(ShadowSampler, float2((uv.x + x * ShadowParams.x) * ShadowAtlas.x, uv.y + y * ShadowParams.x), depth);
                }
            }
            return lerp(sum * (1.0f / 9.0f), 1.0f, edgeFade);
        }

        // Luz de la lámpara de la cueva en un punto, con su propia sombra (luz puntual: la sombra sale de la lámpara, no de donde esté el jugador).
        float3 LampIrradiance(float3 wpos, float3 n) {
            if (LampLight.w <= 0.0f) return float3(0.0f, 0.0f, 0.0f);
            float3 d = LampSource.xyz - wpos;
            float dist = length(d);
            float strength = saturate(1.0f - dist / LampLight.w);
            strength *= strength;
            float ndl = saturate(dot(n, d / max(dist, 0.001f)));
            if (ndl <= 0.0f || strength <= 0.0f) return float3(0.0f, 0.0f, 0.0f);
            float off = ShadowParams.y * (1.0f + 3.0f * (1.0f - ndl));
            float4 lp = mul(float4(wpos + n * off, 1.0f), LampViewProj);
            float lit = 1.0f;
            if (lp.w > 0.0001f) {
                lp.xyz /= lp.w;
                float2 uv = lp.xy * float2(0.5f, -0.5f) + 0.5f;
                if (uv.x >= 0.0f && uv.x <= 1.0f && uv.y >= 0.0f && uv.y <= 1.0f && lp.z <= 1.0f) {
                    float depth = lp.z - ShadowParams.z * 6.0f;
                    float2 edge = abs(uv * 2.0f - 1.0f);
                    float edgeFade = smoothstep(0.80f, 1.0f, max(edge.x, edge.y));
                    float sum = 0.0f;
                    [unroll] for (int y = 0; y <= 1; ++y) {
                        [unroll] for (int x = 0; x <= 1; ++x) {
                            sum += ShadowMap.SampleCmpLevelZero(ShadowSampler, float2((uv.x + (x - 0.5f) * ShadowParams.w) * ShadowAtlas.y + ShadowAtlas.w, (uv.y + (y - 0.5f) * ShadowParams.w) * ShadowAtlas.z), depth);
                        }
                    }
                    lit = lerp(sum * 0.25f, 1.0f, edgeFade);
                }
            }
            return LampLight.rgb * (ndl * strength * lit);
        }

        // Luz que proyecta sombras en un punto: dirección hacia la luz y fuerza. El sol y la luna son direccionales; una lámpara es una luz puntual
        // (la dirección sale de la propia lámpara hacia el punto, no de dónde esté el jugador) y se apaga con la distancia.
        float3 ToLight(float3 wpos, out float strength) {
            strength = 1.0f;
            if (KeyPos.w <= 0.0f) return LightDir.xyz;
            float3 d = KeyPos.xyz - wpos;
            float dist = length(d);
            strength = saturate(1.0f - dist / KeyPos.w);
            strength *= strength;
            return d / max(dist, 0.001f);
        }

        // Niebla (o agua turbia bajo la superficie) y oscuridad de cuevas: solo se ve lo que queda cerca de la luz del jugador.
        float3 ApplyEnv(float3 color, float3 wpos) {
            float dist = length(wpos - CameraPos.xyz);
            float torch = saturate(1.0f - dist / 28.0f);
            float3 gain = torch * torch + 0.03f;
            float3 aura = float3(0.0f, 0.0f, 0.0f);
            [unroll] for (int i = 0; i < 8; ++i) { // lámparas y cristales: iluminan lo que tienen cerca
                if (LampPos[i].w <= 0.01f) continue;
                float l = saturate(1.0f - length(wpos - LampPos[i].xyz) / max(LampPos[i].w, 0.01f));
                if (LampColor[i].w > 0.5f) aura += LampColor[i].rgb * l * l; // brillo del jugador (Bioluminiscencia): vale aunque no sea una cueva
                else gain += LampColor[i].rgb * l * l;
            }
            color *= lerp(float3(1.0f, 1.0f, 1.0f), gain, Env.x);
            color += aura * (color * 2.0f + 0.22f); // luz real: suma claridad aunque la superficie esté a oscuras
            float fog = 1.0f - exp(-dist * Env.y);
            if (Env.z > 0.5f) fog = max(fog, smoothstep(7.0f, 20.0f, dist)); // bajo el agua solo se ve un área alrededor del jugador
            fog *= 1.0f - saturate(max(aura.r, max(aura.g, aura.b)) * 1.5f);   // la luz del jugador atraviesa la niebla cercana
            return lerp(color, FogColor.rgb, saturate(fog));
        }

        float4 PS(PS_IN input) : SV_Target {
            float3 n = normalize(input.nrm);
            float strength;
            float ndl = saturate(dot(n, ToLight(input.wpos, strength)));
            float diffuse = ndl * strength;
            float lit = 0.0f;
            if (ndl > 0.0f) lit = Shadow(input.wpos, n, ndl, 0.0f);
            float3 ambient = lerp(AmbientGround.rgb, AmbientSky.rgb, n.y * 0.5f + 0.5f);
            // El alfa del vértice indica cuánto se tiñe (1 = todo, 0 = conserva su color); el alfa del tinte es el brillo propio.
            float3 albedo = lerp(input.col.rgb, input.col.rgb * Tint.rgb, input.col.a);
            float3 shaded = albedo * (ambient + LightColor.rgb * diffuse * lit + LampIrradiance(input.wpos, n));
            return float4(ApplyEnv(saturate(lerp(shaded, albedo, Tint.a)), input.wpos), 1.0f);
        }

        // --- Modelos con textura (coordenadas de textura en col.xy; col.z = 1 si las zonas rojas toman el color del tinte) ---
        Texture2D ModelTexture : register(t1);
        SamplerState ModelSampler : register(s1);

        float4 PS_MODEL(PS_IN input) : SV_Target {
            if (Fade.x < 0.999f) { // fundido entre niveles de detalle: trama de puntos ordenada (cada nivel pone sus píxeles y el otro los complementarios)
                float t = frac(52.9829189f * frac(dot(input.pos.xy, float2(0.06711056f, 0.00583715f))));
                clip(Fade.y > 0.5f ? t - Fade.x : Fade.x - t);
            }
            float3 n = normalize(input.nrm);
            float strength;
            float ndl = saturate(dot(n, ToLight(input.wpos, strength)));
            float diffuse = ndl * strength;
            float lit = 0.0f;
            if (ndl > 0.0f) lit = Shadow(input.wpos, n, ndl, Fade.z);
            float3 ambient = lerp(AmbientGround.rgb, AmbientSky.rgb, n.y * 0.5f + 0.5f);
            float3 tex = ModelTexture.Sample(ModelSampler, input.col.xy).rgb;
            float redness = saturate((tex.r - max(tex.g, tex.b)) * 3.0f) * input.col.z;
            float3 albedo = lerp(tex, Tint.rgb * saturate(tex.r * 1.1f + 0.05f), redness);
            float3 shaded = albedo * (ambient + LightColor.rgb * diffuse * lit + LampIrradiance(input.wpos, n));
            return float4(ApplyEnv(saturate(lerp(shaded, albedo, Tint.a)), input.wpos), 1.0f);
        }

        // --- Brillo aditivo (rayo, silueta, destellos): más intenso en el borde; col.r atenúa a lo largo del rayo ---
        float4 PS_GLOW(PS_IN input) : SV_Target {
            float3 v = normalize(CameraPos.xyz - input.wpos);
            float rim = pow(1.0f - saturate(abs(dot(normalize(input.nrm), v))), 1.5f);
            float k = input.col.r * (0.55f + 0.9f * rim);
            return float4(Tint.rgb * Tint.a * k, 1.0f);
        }

        // --- Mapa de sombras: solo profundidad ---
        float4 VS_SHADOW(VS_IN input) : SV_POSITION {
            return mul(float4(input.pos, 1.0f), WorldViewProj);
        }

        // --- Cielo: degradado, sol, luna y estrellas, todo en un triángulo a pantalla completa ---
        struct SKY_OUT { float4 pos : SV_POSITION; float2 ndc : TEXCOORD0; };

        SKY_OUT VS_SKY(uint id : SV_VertexID) {
            float2 p = float2((id == 2) ? 3.0f : -1.0f, (id == 1) ? 3.0f : -1.0f);
            SKY_OUT output;
            output.pos = float4(p, 1.0f, 1.0f);
            output.ndc = p;
            return output;
        }

        float hash21(float2 p) {
            p = frac(p * float2(123.34f, 456.21f));
            p += dot(p, p + 45.32f);
            return frac(p.x * p.y);
        }

        float4 PS_SKY(SKY_OUT input) : SV_Target {
            float4 w = mul(float4(input.ndc, 1.0f, 1.0f), InvSky);
            float3 dir = normalize(w.xyz / w.w);

            float up = saturate(dir.y);
            float3 sky = lerp(SkyHorizon.rgb, SkyZenith.rgb, pow(up, 0.55f));

            float sunDot = dot(dir, SunDir.xyz);
            float warm = SkyParams.y;
            sky += warm * float3(0.95f, 0.42f, 0.12f) * pow(saturate(sunDot), 5.0f) * (1.0f - up);

            // Estrellas: celdas con un punto de brillo y parpadeo, giran con el cielo.
            float stars = SkyParams.x * smoothstep(0.0f, 0.15f, dir.y);
            if (stars > 0.01f) {
                float2 uv = float2(atan2(dir.y, dir.x) + SkyParams.z, asin(clamp(dir.z, -1.0f, 1.0f))) * 70.0f;
                float2 cell = floor(uv);
                float2 f = frac(uv) - 0.5f;
                float h = hash21(cell);
                if (h > 0.965f) {
                    float2 jitter = (float2(hash21(cell + 7.1f), hash21(cell + 3.7f)) - 0.5f) * 0.5f;
                    float size = lerp(0.10f, 0.22f, hash21(cell + 1.3f));
                    float star = 1.0f - smoothstep(0.0f, size, length(f - jitter));
                    float twinkle = 0.75f + 0.25f * sin(SkyParams.w * 3.0f + h * 100.0f);
                    sky += star * twinkle * stars * float3(0.95f, 0.97f, 1.0f);
                }
            }

            // Sol y luna (no se ven por debajo del horizonte).
            float above = smoothstep(-0.02f, 0.03f, dir.y);
            float sun = smoothstep(0.99880f, 0.99925f, sunDot);
            sky += above * sun * float3(1.6f, 1.45f, 1.1f);
            sky += above * pow(saturate(sunDot), 48.0f) * 0.30f * float3(1.0f, 0.85f, 0.6f) * saturate(SunDir.y * 4.0f + 0.4f);

            float moonDot = dot(dir, MoonDir.xyz);
            float moon = smoothstep(0.99900f, 0.99935f, moonDot);
            sky = lerp(sky, float3(0.92f, 0.94f, 1.0f), above * moon * saturate(MoonDir.y * 6.0f + 0.5f));
            sky += above * pow(saturate(moonDot), 220.0f) * 0.25f * float3(0.7f, 0.8f, 1.0f) * saturate(MoonDir.y * 4.0f);

            sky = lerp(sky, FogColor.rgb, Env.z);   // bajo el agua no hay cielo
            sky *= 1.0f - Env.x * 0.97f;            // en una cueva tampoco
            return float4(saturate(sky), 1.0f);
        }

        // --- Agua: olas, marea, corriente, transparencia según la profundidad, espuma y reflejo del cielo ---
        // Por vértice: pos = superficie base, nrm = (profundidad, corriente x, corriente z), col.a = tipo
        // (0 mar, 1 río, 2 lago, 3 charca de pantano, 4 cascada, 5 mar abierto hasta el horizonte, 6 agua de nube, 8 agua termal, 10 lava + enfriamiento).
        struct WATER_IN { float4 pos : SV_POSITION; float3 wpos : TEXCOORD0; float3 info : TEXCOORD1; float kind : TEXCOORD2; };

        float WaveHeight(float2 p, float kind, float t) {
            float amp = kind > 9.5f ? 0.10f : kind > 7.5f ? 0.02f : kind < 0.5f ? 0.22f : kind < 1.5f ? 0.05f : kind < 2.5f ? 0.09f : kind < 3.5f ? 0.02f : 0.10f;
            float h = sin(dot(p, float2(0.55f, 0.35f)) + t * 1.3f) * 0.6f
                    + sin(dot(p, float2(-0.31f, 0.72f)) + t * 1.7f) * 0.3f
                    + sin(dot(p, float2(1.10f, -0.40f)) + t * 2.3f) * 0.1f;
            return h * amp;
        }

        WATER_IN VS_WATER(VS_IN input) {
            WATER_IN output;
            float kind = floor(input.col.a + 0.5f);
            bool sea = kind < 0.5f || (kind > 4.5f && kind < 5.5f);
            float3 p = input.pos;
            p.y += (sea ? CameraPos.w : 0.0f) + WaveHeight(p.xz, kind > 5.5f ? 3.0f : kind > 4.5f ? 0.0f : kind, SkyParams.w);
            output.pos = mul(float4(p, 1.0f), WorldViewProj);
            output.wpos = p;
            output.info = float3(input.nrm.x + (sea ? CameraPos.w : 0.0f), input.nrm.y, input.nrm.z);
            output.kind = kind;
            return output;
        }

        float LavaHash(float2 p) { return frac(sin(dot(p, float2(127.1f, 311.7f))) * 43758.5453f); }
        float LavaNoise(float2 p) {
            float2 i = floor(p), f = frac(p);
            f = f * f * (3.0f - 2.0f * f);
            return lerp(lerp(LavaHash(i), LavaHash(i + float2(1.0f, 0.0f)), f.x), lerp(LavaHash(i + float2(0.0f, 1.0f)), LavaHash(i + float2(1.0f, 1.0f)), f.x), f.y);
        }
        float2 LavaCells(float2 p) { // Voronoi: (distancia al centro más cercano, distancia a la arista entre los dos más cercanos)
            float2 i = floor(p), f = frac(p);
            float d1 = 8.0f, d2 = 8.0f;
            for (int y = -1; y <= 1; ++y) {
                for (int x = -1; x <= 1; ++x) {
                    float2 g = float2(x, y);
                    float2 o = float2(LavaHash(i + g), LavaHash(i + g + 17.31f));
                    float d = length(g + o - f);
                    if (d < d1) { d2 = d1; d1 = d; } else if (d < d2) d2 = d;
                }
            }
            return float2(d1, d2 - d1);
        }
        float2 CausticPoint(float2 cell, float t) { // punto de cada celda que se mueve despacio
            float2 h = float2(LavaHash(cell), LavaHash(cell + 17.31f));
            return 0.5f + 0.38f * sin(t * 0.55f + 6.2831f * h);
        }
        // Red de celdas como el reflejo de la luz en el agua: devuelve cuánto cae la posición sobre una arista (1 = en la línea blanca).
        float Caustic(float2 p, float t) {
            float2 i = floor(p), f = frac(p);
            float d1 = 8.0f, d2 = 8.0f;
            [unroll] for (int y = -1; y <= 1; ++y) {
                [unroll] for (int x = -1; x <= 1; ++x) {
                    float2 g = float2(x, y);
                    float d = length(g + CausticPoint(i + g, t) - f);
                    if (d < d1) { d2 = d1; d1 = d; } else if (d < d2) d2 = d;
                }
            }
            return 1.0f - smoothstep(0.0f, 0.11f, d2 - d1);
        }

        float4 PS_WATER(WATER_IN input) : SV_Target {
            float k = floor(input.kind + 0.5f);
            float2 pxz = input.wpos.xz;
            bool open = k > 4.5f && k < 5.5f, cloud = k > 5.5f && k < 6.5f, lava = k > 9.5f, hot = k > 7.5f && k < 9.5f;
            if (open) clip(length(pxz) - (Env.w - 8.0f)); // el mar abierto solo fuera del archipiélago
            float t = SkyParams.w;
            float kk = (cloud || lava) ? 3.0f : open ? 0.0f : k;

            float e = 0.35f;
            float h0 = WaveHeight(pxz, kk, t);
            float hx = WaveHeight(pxz + float2(e, 0.0f), kk, t);
            float hz = WaveHeight(pxz + float2(0.0f, e), kk, t);
            float3 n = normalize(float3(-(hx - h0) / e * 2.5f, 1.0f, -(hz - h0) / e * 2.5f));
            float3 v = normalize(CameraPos.xyz - input.wpos);
            float depth = input.info.x;
            float2 flow = input.info.yz;

            if (lava) { // lava como en las fotos: costra negra agrietada con venas incandescentes de naranja a amarillo; aguas abajo se enfría y solo quedan grietas rojas
                float cool = saturate((input.kind - 10.0f) / 0.45f);
                float2 q = pxz * 0.22f;                                                            // sin arrastrar por la corriente (cizalla con el tiempo): solo palpita despacio
                float2 warp = float2(LavaNoise(q * 0.7f + t * 0.03f), LavaNoise(q * 0.7f + 31.0f - t * 0.03f)) - 0.5f;
                q += warp * 1.6f;
                float2 cell = LavaCells(q * 1.1f);                                                  // x = distancia al centro, y = distancia a la arista
                float vein = 1.0f - smoothstep(0.02f, 0.20f + 0.10f * (1.0f - cool), cell.y);       // grietas incandescentes entre placas
                float mottle = LavaNoise(q * 3.1f + 7.0f) * 0.6f + LavaNoise(q * 7.3f) * 0.4f;
                float heat = saturate(vein * (0.65f + 0.55f * mottle) * (1.0f - 0.85f * cool) + (1.0f - cool) * 0.28f * smoothstep(0.45f, 0.9f, mottle));
                float3 crust = lerp(float3(0.07f, 0.035f, 0.03f), float3(0.20f, 0.06f, 0.03f), mottle);
                float3 ember = lerp(float3(0.62f, 0.10f, 0.02f), float3(0.98f, 0.38f, 0.05f), smoothstep(0.2f, 0.6f, heat));
                ember = lerp(ember, float3(1.0f, 0.68f, 0.20f), smoothstep(0.7f, 1.0f, heat));
                float3 lc = lerp(crust, ember, smoothstep(0.08f, 0.5f, heat));
                float glow = 0.55f + 0.9f * heat * (1.0f - 0.7f * cool) + 0.08f * sin(t * 1.3f + mottle * 9.0f);
                float alpha = 1.0f - smoothstep(0.80f, 1.0f, cool);
                return float4(ApplyEnv(lc * 0.25f, input.wpos) + lc * glow, alpha);
            }
            float3 shallow, deep;
            float full;
            if (hot)                  { shallow = float3(0.58f, 0.90f, 0.86f); deep = float3(0.16f, 0.60f, 0.64f); full = 2.0f; }
            else if (cloud)           { shallow = float3(0.93f, 0.96f, 1.0f); deep = float3(0.60f, 0.73f, 0.95f); full = 2.0f; }
            else if (k < 0.5f || open) { shallow = float3(0.30f, 0.80f, 0.84f); deep = float3(0.03f, 0.18f, 0.42f); full = 7.0f; }
            else if (k < 1.5f)        { shallow = float3(0.38f, 0.74f, 0.74f); deep = float3(0.10f, 0.36f, 0.52f); full = 4.5f; }
            else if (k < 2.5f)        { shallow = float3(0.30f, 0.68f, 0.74f); deep = float3(0.06f, 0.28f, 0.46f); full = 8.0f; }
            else if (k < 3.5f)        { shallow = float3(0.30f, 0.46f, 0.16f); deep = float3(0.10f, 0.24f, 0.10f); full = 2.0f; }
            else                      { shallow = float3(0.80f, 0.92f, 0.96f); deep = float3(0.45f, 0.70f, 0.85f); full = 3.0f; }
            float tdep = saturate(depth / full);
            float3 base = lerp(shallow, deep, sqrt(tdep));
            float alpha = cloud ? lerp(0.55f, 0.88f, sqrt(tdep)) : (k > 2.5f && k < 3.5f) ? lerp(0.55f, 0.92f, tdep) : (k > 3.5f && k < 4.5f) ? 0.85f : lerp(0.28f, 1.0f, smoothstep(0.0f, (k < 0.5f || open) ? 11.0f : 9.0f, depth)); // el agua profunda no deja ver el fondo ni lo que nada en él
            alpha *= smoothstep(0.0f, 0.25f, depth); // en la orilla es transparente
            if (open) alpha = 1.0f;

            float diff = saturate(dot(n, LightDir.xyz));
            float3 color = base * (AmbientSky.rgb + LightColor.rgb * diff * 0.8f);
            float fres = 0.04f + 0.70f * pow(1.0f - saturate(dot(n, v)), 4.0f);
            color = lerp(color, SkyHorizon.rgb * 0.9f + AmbientSky.rgb * 0.2f, fres);
            float spec = pow(saturate(dot(reflect(-LightDir.xyz, n), v)), 90.0f);
            color += LightColor.rgb * spec * ((k > 2.5f && k < 3.5f) ? 0.2f : 1.2f);

            // Espuma en la orilla, rayas de corriente y cascadas.
            float foam = 0.0f;
            if (k < 2.5f) {
                float edge = 1.0f - smoothstep(0.0f, 0.5f, depth);
                float wob = 0.5f + 0.5f * sin(t * 1.8f + pxz.x * 0.9f + pxz.y * 0.7f);
                foam = edge * (0.4f + 0.6f * wob);
            }
            float speed = length(flow);
            if (speed > 0.05f) {
                float2 d = flow / speed;
                float s = sin(dot(pxz, d) * 2.6f - t * speed * 4.0f + sin(dot(pxz, float2(-d.y, d.x)) * 1.7f) * 1.3f);
                foam += saturate(s - 0.7f) * 0.5f * saturate(speed);
            }
            if (k > 3.5f && k < 4.5f) foam += 0.5f + 0.4f * sin(pxz.x * 2.1f + pxz.y * 3.0f - t * 9.0f);
            color = lerp(color, float3(0.95f, 0.98f, 1.0f), saturate(foam) * 0.85f);
            alpha = saturate(alpha + foam * 0.5f + fres * 0.25f);
            if (!(k > 3.5f && k < 4.5f)) { // reflejos de luz sobre la superficie: red de líneas blancas que ondula (no en cascadas)
                float2 cp = pxz * (cloud ? 0.18f : 0.32f) + float2(sin(t * 0.21f + pxz.y * 0.05f), cos(t * 0.17f + pxz.x * 0.05f)) * 0.6f;
                float ln = Caustic(cp, t) * 0.7f + Caustic(cp * 1.9f + 3.7f, t * 1.3f) * 0.3f;
                float shine = saturate(dot(n, LightDir.xyz)) * 0.5f + 0.5f;
                float k2 = ln * (cloud ? 0.25f : 0.5f) * shine * (1.0f - 0.5f * saturate(fres));
                color = lerp(color, float3(1.0f, 1.0f, 1.0f), k2);
                alpha = saturate(alpha + k2 * 0.35f);
            }
            return float4(ApplyEnv(color, input.wpos), alpha);
        }
    )";
}

Renderer3D::Mesh Renderer3D::createMesh(ID3D11Device* device, const void* vertices, UINT vertexCount, UINT stride,
                                        const std::vector<uint16_t>& indices) {
    Mesh mesh;
    mesh.indexCount = static_cast<UINT>(indices.size());
    mesh.stride = stride;
    mesh.bound(vertices, vertexCount, stride);
    mesh.vertices = D3dUtil::createBuffer(device, stride * vertexCount, D3D11_BIND_VERTEX_BUFFER,
        vertices, D3D11_USAGE_IMMUTABLE, "CreateBuffer (vertex)");
    mesh.indices = D3dUtil::createBuffer(device, static_cast<UINT>(sizeof(uint16_t) * indices.size()), D3D11_BIND_INDEX_BUFFER,
        indices.data(), D3D11_USAGE_IMMUTABLE, "CreateBuffer (index)");
    return mesh;
}

// Trozos de malla de un campo de nodos (n x n, un nodo cada Heightfield::CELL metros): cada trozo son kChunkCells celdas por lado con
// vértices propios (cabe en 16 bits) y solo las celdas que 'keepCell' acepta. vertexAt(col, row) da el vértice de un nodo.
template <typename VertexFn, typename KeepFn>
std::vector<Renderer3D::Chunk> Renderer3D::buildChunks(ID3D11Device* device, int nodes, VertexFn vertexAt, KeepFn keepCell) {
    std::vector<Chunk> chunks;
    const int cells = nodes - 1;
    const int count = (cells + kChunkCells - 1) / kChunkCells;
    constexpr int side = kChunkCells + 1;
    std::vector<Vertex> vertices;
    std::vector<uint16_t> indices;
    for (int cz = 0; cz < count; ++cz) {
        for (int cx = 0; cx < count; ++cx) {
            const int col0 = cx * kChunkCells, row0 = cz * kChunkCells;
            indices.clear();
            for (int r = 0; r < kChunkCells && row0 + r < cells; ++r) {
                for (int c = 0; c < kChunkCells && col0 + c < cells; ++c) {
                    if (!keepCell(col0 + c, row0 + r)) continue;
                    const int i0 = r * side + c, i1 = i0 + 1, i2 = i0 + side, i3 = i2 + 1;
                    for (const int i : { i0, i2, i1, i1, i2, i3 }) indices.push_back(static_cast<uint16_t>(i));
                }
            }
            if (indices.empty()) continue;

            vertices.clear();
            XMFLOAT3 lo = { 1.0e9f, 1.0e9f, 1.0e9f }, hi = { -1.0e9f, -1.0e9f, -1.0e9f };
            for (int r = 0; r < side; ++r) {
                for (int c = 0; c < side; ++c) {
                    const Vertex v = vertexAt((std::min)(col0 + c, nodes - 1), (std::min)(row0 + r, nodes - 1));
                    vertices.push_back(v);
                    lo = { (std::min)(lo.x, v.pos.x), (std::min)(lo.y, v.pos.y), (std::min)(lo.z, v.pos.z) };
                    hi = { (std::max)(hi.x, v.pos.x), (std::max)(hi.y, v.pos.y), (std::max)(hi.z, v.pos.z) };
                }
            }
            Chunk chunk;
            chunk.mesh = createMesh(device, vertices.data(), static_cast<UINT>(vertices.size()), sizeof(Vertex), indices);
            chunk.center = { (lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, (lo.z + hi.z) * 0.5f };
            chunk.radius = 0.5f * std::sqrt((hi.x - lo.x) * (hi.x - lo.x) + (hi.y - lo.y) * (hi.y - lo.y) + (hi.z - lo.z) * (hi.z - lo.z));
            chunks.push_back(std::move(chunk));
        }
    }
    return chunks;
}

// Relieve del mundo. Color según el hábitat y la altura: arena junto al mar, roca en lo empinado, nieve y hielo en las cumbres
// (por encima de la línea de nieve) y fondo de arena o fango bajo el agua (el agua es una superficie aparte, translúcida).
// Los nodos fuera del archipiélago y de las regiones no se dibujan, ni lo que queda vacío alrededor de la isla del cielo.
std::vector<Renderer3D::Chunk> Renderer3D::createTerrain(ID3D11Device* device, const HabitatMap& habitats, const Physics::World& world, const GameData& data) {
    const Physics::Heightfield& terrain = world.terrain;
    constexpr XMFLOAT3 DEFAULT_GROUND = { 0.22f, 0.62f, 0.23f };
    constexpr XMFLOAT3 ROCK = { 0.46f, 0.44f, 0.42f };
    constexpr XMFLOAT3 SNOW = { 0.94f, 0.96f, 1.0f };
    constexpr XMFLOAT3 ICE = { 0.74f, 0.88f, 0.98f };
    constexpr XMFLOAT3 SAND = { 0.80f, 0.74f, 0.52f };
    constexpr XMFLOAT3 MUD = { 0.26f, 0.32f, 0.34f };
    std::vector<XMFLOAT3> habitatColors;
    for (const Habitat& habitat : data.habitats) habitatColors.push_back(HabitatStyle::color(habitat.name));

    const auto mix = [](const XMFLOAT3& a, const XMFLOAT3& b, float t) {
        t = (std::clamp)(t, 0.0f, 1.0f);
        return XMFLOAT3{ a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t };
    };
    const auto smooth = [](float a, float b, float x) {
        const float t = (std::clamp)((x - a) / (b - a), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    };

    std::vector<float> weights;
    const int nodes = terrain.count();
    const auto vertexAt = [&](int col, int row) {
        const float x = terrain.nodeCoord(col), z = terrain.nodeCoord(row);
        const float height = terrain.at(col, row);
        float gx, gz;
        terrain.gradient(x, z, gx, gz);
        const float slope = std::sqrt(gx * gx + gz * gz);
        const float length = std::sqrt(gx * gx + 1.0f + gz * gz);

        XMFLOAT3 color;
        if (height < 0.0f) { // fondo: arena en lo somero, fango en lo hondo
            color = mix(SAND, MUD, -height / 10.0f);
            habitats.weights(x, z, weights);
            float seabed = 0.0f; // arrecife, algas y volcán submarino tiñen el fondo
            XMFLOAT3 tint = { 0.0f, 0.0f, 0.0f };
            for (size_t i = 0; i < weights.size() && i < habitatColors.size(); ++i) {
                if (!data.habitats[i].seabed() && data.habitats[i].placement != HabitatPlacement::VENT) continue;
                seabed += weights[i];
                tint = { tint.x + weights[i] * habitatColors[i].x, tint.y + weights[i] * habitatColors[i].y, tint.z + weights[i] * habitatColors[i].z };
            }
            if (seabed > 0.01f) color = mix(color, { tint.x / seabed, tint.y / seabed, tint.z / seabed }, seabed * 0.85f);
            if (habitats.waterKind(x, z) == HabitatMap::HOT || habitats.waterKind(x, z) == HabitatMap::GEYSER) color = XMFLOAT3{ 0.66f, 0.64f, 0.60f }; // el fondo de las aguas termales es de piedra
        } else {
            color = habitatColors.empty() ? DEFAULT_GROUND : XMFLOAT3{ 0.0f, 0.0f, 0.0f };
            habitats.weights(x, z, weights);
            for (size_t i = 0; i < weights.size() && i < habitatColors.size(); ++i) {
                color.x += weights[i] * habitatColors[i].x;
                color.y += weights[i] * habitatColors[i].y;
                color.z += weights[i] * habitatColors[i].z;
            }
            if (habitats.waterKind(x, z) == HabitatMap::HOT || habitats.waterKind(x, z) == HabitatMap::GEYSER) color = mix(color, XMFLOAT3{ 0.66f, 0.64f, 0.60f }, 0.9f); // las charcas termales y su orilla son de piedra
            if (const float basalt = habitats.volcanicRockAt(col, row); basalt > 0.01f) color = mix(color, XMFLOAT3{ 0.13f, 0.12f, 0.13f }, basalt * 0.92f); // roca volcánica junto a la lava
            if (!habitats.regionAt(x, z)) {
                color = mix(color, SAND, smooth(0.5f, 0.0f, height) * 0.6f * (1.0f - habitats.volcanicRockAt(col, row)));           // la tierra pegada al mar es arenosa
                const float feature = habitats.featureWeight(x, z);                     // volcanes y glaciares conservan su color
                const float rock = smooth(0.55f, 1.0f, slope) * (1.0f - feature);      // lo empinado es roca
                color = mix(color, ROCK, rock);
                const float line = HabitatMap::SNOW_LINE + 2.5f * std::sin(x * 0.11f) * std::cos(z * 0.09f); // línea de nieve irregular
                const float snow = smooth(line - 2.0f, line + 2.5f, height) * (1.0f - 0.65f * rock) * (1.0f - feature);
                color = mix(color, SNOW, snow);
                color = mix(color, ICE, smooth(line + 10.0f, line + 22.0f, height) * (0.35f + 0.65f * rock)); // y hielo más arriba
            }
        }
        const float tone = 0.96f + 0.04f * std::sin(x * 1.7f) * std::cos(z * 1.3f); // variación fina para que el relieve se lea
        return Vertex{ { x, height, z }, { -gx / length, 1.0f / length, -gz / length }, { color.x * tone, color.y * tone, color.z * tone, 1.0f } };
    };
    const auto keepCell = [&](int col, int row) {
        const float x = terrain.nodeCoord(col) + Physics::Heightfield::CELL * 0.5f, z = terrain.nodeCoord(row) + Physics::Heightfield::CELL * 0.5f;
        if (!habitats.playable(x, z) || habitats.under().hole(col, row)) return false; // la boca de una galería la dibuja el subsuelo
        const float void_ = HabitatMap::SKY_VOID * 0.5f;
        if (const HabitatMap::Region* region = habitats.regionAt(x, z); region && region->kind == HabitatPlacement::SKY) {
            // Más allá del mar de nubes el relieve cae al vacío: no se dibuja (lo tapa la base de nube de createSkyBase).
            const float limit = region->floorY - HabitatMap::SKY_SEA_DEPTH - 1.5f;
            if (terrain.at(col, row) < limit && terrain.at(col + 1, row) < limit && terrain.at(col, row + 1) < limit && terrain.at(col + 1, row + 1) < limit) return false;
        }
        return terrain.at(col, row) > void_ && terrain.at(col + 1, row) > void_ && terrain.at(col, row + 1) > void_ && terrain.at(col + 1, row + 1) > void_;
    };
    return buildChunks(device, nodes, vertexAt, keepCell);
}

// Superficie del agua: una malla plana a la altura del agua en cada nodo con agua (y los de su orilla), con la profundidad, la corriente y el
// tipo de agua en cada vértice; el shader pone las olas, la marea, la transparencia y la espuma.
std::vector<Renderer3D::Chunk> Renderer3D::createWater(ID3D11Device* device, const HabitatMap& habitats, const Physics::World& world) {
    const Physics::Heightfield& ground = world.terrain;
    const Physics::Heightfield& level = world.water;
    const int n = ground.count();
    constexpr float WET = 0.03f;
    const auto wet = [&](int c, int r) { return c >= 0 && r >= 0 && c < n && r < n && level.at(c, r) - ground.at(c, r) > WET; };
    const auto code = [](uint8_t kind) {
        switch (static_cast<HabitatMap::Water>(kind)) {
            case HabitatMap::RIVER: case HabitatMap::UPPER_RIVER: return 1.0f;
            case HabitatMap::LAKE: case HabitatMap::UPPER_LAKE:   return 2.0f;
            case HabitatMap::POND:                                return 3.0f;
            case HabitatMap::CASCADE:                             return 4.0f;
            case HabitatMap::CLOUD:                               return 6.0f;
            case HabitatMap::LAVA:                                return 10.0f; // lejos de los demás códigos: al interpolar entre vértices el agua termal (8) nunca cae en el rango de la lava
            case HabitatMap::HOT: case HabitatMap::GEYSER:                               return 8.0f;
            default:                                              return 0.0f;
        }
    };

    const auto codeAt = [&](int col, int row) { // la lava lleva además cuánto se ha enfriado (parte decimal, hasta 0,45)
        float k = code(habitats.kindAtNode(col, row));
        if (k > 9.5f) k += 0.45f * habitats.lavaCoolAt(col, row);
        return k;
    };
    const auto isLava = [](float k) { return k > 9.5f; };
    // La lava y el agua van en mallas distintas: el tipo se interpola entre vértices y, si compartieran malla, en el borde entre un río y la lava saldrían tipos intermedios
    // (lago, charca, cascada) y la textura de la lava se mezclaría con la del agua. Cada malla solo ve su propio líquido; el resto de nodos cuenta como orilla.
    const auto build = [&](bool lavaMesh) {
        const auto mine = [&](int c, int r) { return wet(c, r) && isLava(codeAt(c, r)) == lavaMesh; };
        const auto vertexAt = [&](int col, int row) {
            float y = level.at(col, row), depth = (std::max)(0.0f, level.at(col, row) - ground.at(col, row)), kind = 0.0f;
            if (mine(col, row)) kind = codeAt(col, row);
            else { // el borde de la orilla toma el nivel y el tipo del líquido de esta malla que tiene al lado
                float sum = 0.0f;
                int count = 0;
                for (int dr = -1; dr <= 1; ++dr) {
                    for (int dc = -1; dc <= 1; ++dc) {
                        if (!mine(col + dc, row + dr)) continue;
                        sum += level.at(col + dc, row + dr);
                        kind = codeAt(col + dc, row + dr);
                        ++count;
                    }
                }
                if (count > 0) y = sum / static_cast<float>(count);
                if (isLava(kind)) y = (std::min)(y, ground.at(col, row) - 0.08f); // la lava nunca se extiende por encima del terreno de la orilla: solo ocupa el surco
                if (wet(col, row)) y = (std::min)(y, ground.at(col, row) - 0.08f);   // un nodo mojado por el otro líquido queda oculto bajo el terreno: si no, el agua flotaría sobre el surco de la lava
                depth = 0.0f;
            }
            return Vertex{ { ground.nodeCoord(col), y, ground.nodeCoord(row) }, { depth, world.flowX.at(col, row), world.flowZ.at(col, row) }, { 1.0f, 1.0f, 1.0f, kind } };
        };
        const auto keepCell = [&](int col, int row) { return mine(col, row) || mine(col + 1, row) || mine(col, row + 1) || mine(col + 1, row + 1); };
        return buildChunks(device, n, vertexAt, keepCell);
    };
    std::vector<Chunk> chunks = build(false);
    for (Chunk& chunk : build(true)) chunks.push_back(std::move(chunk));
    return chunks;
}

// Galerías de cuevas y minas (UndergroundGeometry): cada lote de geometría es un trozo que se descarta si queda lejos.
std::vector<Renderer3D::Chunk> Renderer3D::createUnderground(ID3D11Device* device, const HabitatMap& habitats, const GameData& data) {
    std::vector<Chunk> chunks;
    for (const UndergroundGeometry::Batch& batch : UndergroundGeometry::build(habitats, data)) {
        Chunk chunk;
        chunk.mesh = createMesh(device, batch.vertices.data(), static_cast<UINT>(batch.vertices.size()), sizeof(Vertex), batch.indices);
        chunk.center = batch.center;
        chunk.radius = batch.radius;
        chunks.push_back(std::move(chunk));
    }
    return chunks;
}

// Agua de las grutas: como la superficie del agua, pero sobre las capas subterráneas (tipo de agua 2, como un lago tranquilo).
std::vector<Renderer3D::Chunk> Renderer3D::createCaveWater(ID3D11Device* device, const HabitatMap& habitats) {
    const Underground& under = habitats.under();
    const Physics::Heightfield& floor = under.floorField();
    const Physics::Heightfield& level = under.waterField();
    const int n = floor.count();
    constexpr float WET = 0.03f;
    const auto wet = [&](int c, int r) { return c >= 0 && r >= 0 && c < n && r < n && under.nodeDefined(c, r) && level.at(c, r) - floor.at(c, r) > WET; };
    const auto vertexAt = [&](int col, int row) {
        float y = level.at(col, row), depth = (std::max)(0.0f, level.at(col, row) - floor.at(col, row)), kind = 2.0f;
        if (!wet(col, row)) { // el borde de la orilla toma el nivel del agua que tiene al lado
            float sum = 0.0f;
            int count = 0;
            for (int dr = -1; dr <= 1; ++dr) for (int dc = -1; dc <= 1; ++dc) if (wet(col + dc, row + dr)) { sum += level.at(col + dc, row + dr); ++count; }
            y = count > 0 ? sum / static_cast<float>(count) : 0.0f;
            depth = 0.0f;
        }
        return Vertex{ { floor.nodeCoord(col), y, floor.nodeCoord(row) }, { depth, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, kind } };
    };
    const auto keepCell = [&](int col, int row) { return wet(col, row) || wet(col + 1, row) || wet(col, row + 1) || wet(col + 1, row + 1); };
    return buildChunks(device, n, vertexAt, keepCell);
}

// Base de nube de cada isla del cielo: una sola malla ligera por isla (un anillo abultado que sobresale del borde del mar de nubes y se
// recoge hacia abajo hasta una punta) en vez de la roca o el abismo; la isla parece apoyada en una nube. Colores y lóbulos fijos.
std::vector<Renderer3D::Chunk> Renderer3D::createSkyBase(ID3D11Device* device, const HabitatMap& habitats) {
    constexpr int SEGMENTS = 72, RINGS = 8;              // anillos desde el borde (0) hasta la punta
    constexpr float LIP = 6.0f;                          // cuánto sobresale la nube del borde del mar
    constexpr XMFLOAT3 TOP = { 0.98f, 0.98f, 1.0f }, BOTTOM = { 0.70f, 0.76f, 0.88f };
    std::vector<Chunk> chunks;
    for (const HabitatMap::Region& region : habitats.regions()) {
        if (region.kind != HabitatPlacement::SKY) continue;
        const float level = region.floorY - 0.35f;      // nivel del mar de nubes
        const float depth = region.thickness; // grosor del lente de nube: pequeño frente a su anchura
        const XMFLOAT3 core = { region.x, level - depth * 0.5f, region.z };
        std::vector<Vertex> vertices;
        vertices.reserve(SEGMENTS * (RINGS + 1) + 1);
        for (int k = 0; k <= RINGS; ++k) {
            const float t = k <= 1 ? 0.0f : static_cast<float>(k - 1) / static_cast<float>(RINGS - 1); // 0 en el borde, 1 en la punta
            const XMFLOAT3 tone = { TOP.x + (BOTTOM.x - TOP.x) * t, TOP.y + (BOTTOM.y - TOP.y) * t, TOP.z + (BOTTOM.z - TOP.z) * t };
            for (int i = 0; i < SEGMENTS; ++i) {
                const float a = static_cast<float>(i) / SEGMENTS * XM_2PI;
                const float ca = std::cos(a), sa = std::sin(a);
                const float edge = region.seaRadius * HabitatMap::skyShape(region, ca, sa);
                const float lump = 1.0f + 0.10f * std::sin(3.0f * a + region.lobe[0] + 2.0f * k) + 0.09f * std::sin(7.0f * a + region.lobe[1] + 1.3f * k) + 0.08f * std::sin(13.0f * a + region.lobe[2] + 0.7f * k) + 0.05f * std::sin(23.0f * a + region.lobe[0] * 2.0f + 0.9f * k); // borde de nube abultado
                float radius, y;
                if (k == 0) { radius = edge - 0.5f; y = level - 0.4f; }                       // bajo la superficie del mar
                else if (k == 1) { radius = edge + LIP * lump; y = level - 1.6f; }            // el borde abultado
                else { const float s = t * 1.5707963f; radius = (edge + LIP) * std::cos(s) * lump; y = level - 1.6f - (depth - 1.6f) * std::sin(s); } // el vientre del lente: elipse
                const float shade = 0.94f + 0.06f * std::sin(5.0f * a + 1.7f * k);
                vertices.push_back({ { region.x + ca * radius, y, region.z + sa * radius }, { ca, 0.0f, sa }, { tone.x * shade, tone.y * shade, tone.z * shade, 1.0f } });
            }
        }
        const int tip = static_cast<int>(vertices.size());
        vertices.push_back({ { region.x, level - depth - 2.0f, region.z }, { 0.0f, -1.0f, 0.0f }, { BOTTOM.x * 0.95f, BOTTOM.y * 0.95f, BOTTOM.z * 0.95f, 1.0f } });

        // Normales por diferencias entre vecinos del anillo y de la columna, orientadas hacia fuera del centro de la nube.
        const auto at = [&](int k, int i) -> const Vertex& { return vertices[static_cast<size_t>((std::clamp)(k, 0, RINGS)) * SEGMENTS + ((i % SEGMENTS) + SEGMENTS) % SEGMENTS]; };
        for (int k = 0; k <= RINGS; ++k) {
            for (int i = 0; i < SEGMENTS; ++i) {
                const XMVECTOR along = XMVectorSubtract(XMLoadFloat3(&at(k, i + 1).pos), XMLoadFloat3(&at(k, i - 1).pos));
                const XMVECTOR down = XMVectorSubtract(XMLoadFloat3(&at((std::min)(k + 1, RINGS), i).pos), XMLoadFloat3(&at((std::max)(k - 1, 0), i).pos));
                XMVECTOR n = XMVector3Normalize(XMVector3Cross(down, along));
                Vertex& v = vertices[static_cast<size_t>(k) * SEGMENTS + i];
                const XMVECTOR outward = XMVectorSubtract(XMLoadFloat3(&v.pos), XMLoadFloat3(&core));
                if (XMVectorGetX(XMVector3Dot(n, outward)) < 0.0f) n = XMVectorNegate(n);
                XMStoreFloat3(&v.normal, n);
            }
        }

        std::vector<uint16_t> indices;
        const auto push = [&](int a, int b, int c) { // cara frontal hacia fuera del centro de la nube
            const XMVECTOR pa = XMLoadFloat3(&vertices[a].pos), pb = XMLoadFloat3(&vertices[b].pos), pc = XMLoadFloat3(&vertices[c].pos);
            const XMVECTOR cross = XMVector3Cross(XMVectorSubtract(pb, pa), XMVectorSubtract(pc, pa));
            const XMVECTOR centroid = XMVectorScale(XMVectorAdd(XMVectorAdd(pa, pb), pc), 1.0f / 3.0f);
            const bool facing = XMVectorGetX(XMVector3Dot(cross, XMVectorSubtract(centroid, XMLoadFloat3(&core)))) >= 0.0f;
            indices.push_back(static_cast<uint16_t>(a));
            indices.push_back(static_cast<uint16_t>(facing ? b : c));
            indices.push_back(static_cast<uint16_t>(facing ? c : b));
        };
        for (int k = 0; k < RINGS; ++k) {
            for (int i = 0; i < SEGMENTS; ++i) {
                const int j = (i + 1) % SEGMENTS;
                const int a = k * SEGMENTS + i, b = k * SEGMENTS + j, c = (k + 1) * SEGMENTS + i, d = (k + 1) * SEGMENTS + j;
                push(a, c, b);
                push(b, c, d);
            }
        }
        for (int i = 0; i < SEGMENTS; ++i) push(RINGS * SEGMENTS + i, tip, RINGS * SEGMENTS + (i + 1) % SEGMENTS);

        Chunk chunk;
        chunk.mesh = createMesh(device, vertices.data(), static_cast<UINT>(vertices.size()), sizeof(Vertex), indices);
        chunk.center = core;
        chunk.radius = region.seaRadius * 1.5f + depth;
        chunks.push_back(std::move(chunk));
    }
    return chunks;
}

// El mar hasta el horizonte: un único cuadrado enorme (tipo de agua 5); el shader solo lo pinta fuera del archipiélago.
Renderer3D::Mesh Renderer3D::createOcean(ID3D11Device* device) {
    const float h = kOceanHalf;
    const Vertex vertices[4] = {
        { { -h, 0.0f, -h }, { 50.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 5.0f } },
        { { -h, 0.0f,  h }, { 50.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 5.0f } },
        { {  h, 0.0f, -h }, { 50.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 5.0f } },
        { {  h, 0.0f,  h }, { 50.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 5.0f } },
    };
    return createMesh(device, vertices, 4, sizeof(Vertex), { 0, 1, 2, 2, 1, 3 });
}

// Cono invertido unitario (radio 1 arriba, punta a -1 abajo): la base rocosa de la isla del cielo, más oscura cuanto más abajo.
Renderer3D::Mesh Renderer3D::createCone(ID3D11Device* device) {
    constexpr int segments = 20;
    std::vector<Vertex> vertices;
    for (int i = 0; i < segments; ++i) {
        const float theta = static_cast<float>(i) / segments * XM_2PI;
        const float wobble = 0.9f + 0.1f * std::sin(theta * 5.0f); // el borde no es un círculo perfecto
        vertices.push_back({ { std::cos(theta) * wobble, 0.0f, std::sin(theta) * wobble }, ringNormal(theta, -0.6f), { 0.52f, 0.44f, 0.36f, 1.0f } });
    }
    for (int i = 0; i < segments; ++i) {
        const float theta = (static_cast<float>(i) + 0.5f) / segments * XM_2PI;
        vertices.push_back({ { std::cos(theta) * 0.55f, -0.5f, std::sin(theta) * 0.55f }, ringNormal(theta, -0.6f), { 0.40f, 0.34f, 0.30f, 1.0f } });
    }
    vertices.push_back({ { 0.0f, -1.0f, 0.0f }, { 0.0f, -1.0f, 0.0f }, { 0.28f, 0.24f, 0.22f, 1.0f } });
    const int tip = 2 * segments;
    const XMFLOAT3 inside = { 0.0f, -0.3f, 0.0f };
    std::vector<uint16_t> indices;
    for (int i = 0; i < segments; ++i) {
        const int j = (i + 1) % segments;
        addOutward(indices, vertices, i, j, segments + i, inside);
        addOutward(indices, vertices, j, segments + j, segments + i, inside);
        addOutward(indices, vertices, segments + i, segments + j, tip, inside);
    }
    return createMesh(device, vertices.data(), static_cast<UINT>(vertices.size()), sizeof(Vertex), indices);
}

// Cilindro unitario blanco (radio 1, de y = 0 a y = 1) con tapas: el color lo pone el tinte.
Renderer3D::Mesh Renderer3D::createCylinder(ID3D11Device* device) {
    constexpr int segments = 32;
    const XMFLOAT4 white = { 1.0f, 1.0f, 1.0f, 1.0f };
    std::vector<Vertex> vertices;
    std::vector<uint16_t> indices;
    for (int i = 0; i < segments; ++i) { // lado: dos anillos con normal radial
        const float theta = static_cast<float>(i) / segments * XM_2PI, c = std::cos(theta), s = std::sin(theta);
        vertices.push_back({ { c, 0.0f, s }, { c, 0.0f, s }, white });
        vertices.push_back({ { c, 1.0f, s }, { c, 0.0f, s }, white });
    }
    const XMFLOAT3 inside = { 0.0f, 0.5f, 0.0f };
    for (int i = 0; i < segments; ++i) {
        const int j = (i + 1) % segments;
        addOutward(indices, vertices, 2 * i, 2 * j, 2 * i + 1, inside);
        addOutward(indices, vertices, 2 * i + 1, 2 * j, 2 * j + 1, inside);
    }
    for (const float y : { 0.0f, 1.0f }) { // tapas: abanico desde el centro
        const int center = static_cast<int>(vertices.size());
        const XMFLOAT3 normal = { 0.0f, y > 0.5f ? 1.0f : -1.0f, 0.0f };
        vertices.push_back({ { 0.0f, y, 0.0f }, normal, white });
        for (int i = 0; i < segments; ++i) {
            const float theta = static_cast<float>(i) / segments * XM_2PI;
            vertices.push_back({ { std::cos(theta), y, std::sin(theta) }, normal, white });
        }
        for (int i = 0; i < segments; ++i) addOutward(indices, vertices, center, center + 1 + i, center + 1 + (i + 1) % segments, inside);
    }
    return createMesh(device, vertices.data(), static_cast<UINT>(vertices.size()), sizeof(Vertex), indices);
}

// Cubo unitario blanco centrado en el origen (el color lo pone el tinte y el volumen la iluminación).
Renderer3D::Mesh Renderer3D::createCube(ID3D11Device* device) {
    struct Face { XMFLOAT3 n, u, v; float shade; };
    const Face faces[6] = {
        { { 0, 1, 0 },  { 1, 0, 0 }, { 0, 0, 1 }, 1.00f },
        { { 0, -1, 0 }, { 1, 0, 0 }, { 0, 0, 1 }, 0.45f },
        { { 1, 0, 0 },  { 0, 1, 0 }, { 0, 0, 1 }, 0.80f },
        { { -1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, 0.65f },
        { { 0, 0, 1 },  { 1, 0, 0 }, { 0, 1, 0 }, 0.90f },
        { { 0, 0, -1 }, { 1, 0, 0 }, { 0, 1, 0 }, 0.70f },
    };

    std::vector<Vertex> vertices;
    std::vector<uint16_t> indices;
    vertices.reserve(24);
    indices.reserve(36);

    const XMFLOAT3 center = { 0.0f, 0.0f, 0.0f };
    for (const Face& f : faces) {
        const XMFLOAT4 color = { 1.0f, 1.0f, 1.0f, 1.0f };
        const int first = static_cast<int>(vertices.size());
        for (int k = 0; k < 4; ++k) {
            const float su = (k & 1) ? 0.5f : -0.5f;
            const float sv = (k & 2) ? 0.5f : -0.5f;
            vertices.push_back({ { f.n.x * 0.5f + f.u.x * su + f.v.x * sv,
                                   f.n.y * 0.5f + f.u.y * su + f.v.y * sv,
                                   f.n.z * 0.5f + f.u.z * su + f.v.z * sv }, f.n, color });
        }
        addOutward(indices, vertices, first, first + 1, first + 2, center);
        addOutward(indices, vertices, first + 2, first + 1, first + 3, center);
    }
    return createMesh(device, vertices.data(), static_cast<UINT>(vertices.size()), sizeof(Vertex), indices);
}

// Pokéball unitaria: la mitad superior (alfa 1) se tiñe con el color del tipo, el ecuador es una banda oscura y la
// mitad inferior es blanca. Así se nota cómo se inclina al tambalearse.
Renderer3D::Mesh Renderer3D::createSphere(ID3D11Device* device, bool dome) {
    constexpr int rings = 16;
    constexpr int segments = 16;
    constexpr int bandFirst = 7, bandLast = 9;

    std::vector<Vertex> vertices;
    std::vector<uint16_t> indices;
    vertices.reserve((rings + 1) * segments);
    indices.reserve(rings * segments * 6);

    const int last = dome ? rings / 2 : rings; // la semiesfera llega hasta el ecuador
    for (int r = 0; r <= last; ++r) {
        const float phi = XM_PI * static_cast<float>(r) / rings; // 0 = polo superior
        const float y = std::cos(phi);
        const float ring = std::sin(phi);
        const XMFLOAT4 color = dome ? XMFLOAT4{ 1.0f, 1.0f, 1.0f, 1.0f } : r < bandFirst ? XMFLOAT4{ 1.0f, 1.0f, 1.0f, 1.0f }
                             : r <= bandLast ? XMFLOAT4{ 0.07f, 0.07f, 0.08f, 0.0f }
                                             : XMFLOAT4{ 0.95f, 0.95f, 0.95f, 0.0f };
        for (int s = 0; s < segments; ++s) {
            const float theta = static_cast<float>(s) / segments * XM_2PI;
            const XMFLOAT3 p = { std::cos(theta) * ring, y, std::sin(theta) * ring };
            vertices.push_back({ p, p, color });
        }
    }

    const XMFLOAT3 center = { 0.0f, 0.0f, 0.0f };
    for (int r = 0; r < last; ++r) {
        for (int s = 0; s < segments; ++s) {
            const int next = (s + 1) % segments;
            const int a = r * segments + s, b = r * segments + next;
            const int c = (r + 1) * segments + s, d = (r + 1) * segments + next;
            addOutward(indices, vertices, a, b, c, center);
            addOutward(indices, vertices, c, b, d, center);
        }
    }
    return createMesh(device, vertices.data(), static_cast<UINT>(vertices.size()), sizeof(Vertex), indices);
}

// Estrella de cinco puntas extruida (radio 0.5, grosor 0.12), blanca: el color lo pone el tinte.
Renderer3D::Mesh Renderer3D::createStar(ID3D11Device* device) {
    constexpr int corners = 10; // 5 puntas y 5 huecos
    constexpr float outer = 0.5f, inner = 0.21f, half = 0.06f;
    const XMFLOAT4 white = { 1.0f, 1.0f, 1.0f, 1.0f };
    const XMFLOAT3 center = { 0.0f, 0.0f, 0.0f };

    XMFLOAT2 outline[corners];
    for (int i = 0; i < corners; ++i) {
        const float angle = XM_PIDIV2 + XM_2PI * static_cast<float>(i) / corners;
        const float radius = (i & 1) ? inner : outer;
        outline[i] = { std::cos(angle) * radius, std::sin(angle) * radius };
    }

    std::vector<Vertex> vertices;
    std::vector<uint16_t> indices;

    // Caras delantera y trasera: abanico desde el centro.
    for (const float z : { half, -half }) {
        const XMFLOAT3 normal = { 0.0f, 0.0f, z > 0.0f ? 1.0f : -1.0f };
        const int first = static_cast<int>(vertices.size());
        vertices.push_back({ { 0.0f, 0.0f, z }, normal, white });
        for (const XMFLOAT2& p : outline) vertices.push_back({ { p.x, p.y, z }, normal, white });
        for (int i = 0; i < corners; ++i) addOutward(indices, vertices, first, first + 1 + i, first + 1 + (i + 1) % corners, center);
    }

    // Canto: un rectángulo por cada lado de la silueta.
    for (int i = 0; i < corners; ++i) {
        const XMFLOAT2& a = outline[i];
        const XMFLOAT2& b = outline[(i + 1) % corners];
        const float length = std::sqrt((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y));
        const XMFLOAT3 normal = { (b.y - a.y) / length, -(b.x - a.x) / length, 0.0f };

        const int first = static_cast<int>(vertices.size());
        vertices.push_back({ { a.x, a.y, half }, normal, white });
        vertices.push_back({ { b.x, b.y, half }, normal, white });
        vertices.push_back({ { a.x, a.y, -half }, normal, white });
        vertices.push_back({ { b.x, b.y, -half }, normal, white });
        addOutward(indices, vertices, first, first + 1, first + 2, center);
        addOutward(indices, vertices, first + 2, first + 1, first + 3, center);
    }
    return createMesh(device, vertices.data(), static_cast<UINT>(vertices.size()), sizeof(Vertex), indices);
}

// Rayo: cono abierto de 1 de largo a lo largo de +Z (radio 0.12 en z = 0, 1 en z = 1). col.r es la intensidad a lo largo del rayo.
Renderer3D::Mesh Renderer3D::createBeam(ID3D11Device* device) {
    constexpr int segments = 20;
    std::vector<Vertex> vertices;
    std::vector<uint16_t> indices;
    for (int ring = 0; ring < 2; ++ring) {
        const float z = static_cast<float>(ring), radius = ring == 0 ? 0.12f : 1.0f;
        const float shade = ring == 0 ? 1.0f : 0.35f;
        for (int s = 0; s < segments; ++s) {
            const float theta = static_cast<float>(s) / segments * XM_2PI;
            const float x = std::cos(theta), y = std::sin(theta);
            vertices.push_back({ { x * radius, y * radius, z }, { x, y, 0.0f }, { shade, shade, shade, 1.0f } });
        }
    }
    for (int s = 0; s < segments; ++s) {
        const int next = (s + 1) % segments;
        indices.insert(indices.end(), { static_cast<uint16_t>(s), static_cast<uint16_t>(next), static_cast<uint16_t>(segments + s),
                                        static_cast<uint16_t>(segments + s), static_cast<uint16_t>(next), static_cast<uint16_t>(segments + next) });
    }
    return createMesh(device, vertices.data(), static_cast<UINT>(vertices.size()), sizeof(Vertex), indices);
}

void Renderer3D::init(ID3D11Device* device) {
    // 1. Shaders
    const ComPtr<ID3DBlob> vsBlob = D3dUtil::compileShader(kShaderCode, "VS", "vs_4_0");
    const ComPtr<ID3DBlob> psBlob = D3dUtil::compileShader(kShaderCode, "PS", "ps_4_0");
    D3dUtil::check(device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &m_vertexShader), "CreateVertexShader");
    D3dUtil::check(device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &m_pixelShader), "CreatePixelShader");

    const ComPtr<ID3DBlob> shadowVsBlob = D3dUtil::compileShader(kShaderCode, "VS_SHADOW", "vs_4_0");
    D3dUtil::check(device->CreateVertexShader(shadowVsBlob->GetBufferPointer(), shadowVsBlob->GetBufferSize(), nullptr, &m_shadowVertexShader), "CreateVertexShader (shadow)");

    const ComPtr<ID3DBlob> skyVsBlob = D3dUtil::compileShader(kShaderCode, "VS_SKY", "vs_4_0");
    const ComPtr<ID3DBlob> skyPsBlob = D3dUtil::compileShader(kShaderCode, "PS_SKY", "ps_4_0");
    D3dUtil::check(device->CreateVertexShader(skyVsBlob->GetBufferPointer(), skyVsBlob->GetBufferSize(), nullptr, &m_skyVertexShader), "CreateVertexShader (sky)");
    D3dUtil::check(device->CreatePixelShader(skyPsBlob->GetBufferPointer(), skyPsBlob->GetBufferSize(), nullptr, &m_skyPixelShader), "CreatePixelShader (sky)");

    const ComPtr<ID3DBlob> waterVsBlob = D3dUtil::compileShader(kShaderCode, "VS_WATER", "vs_4_0");
    const ComPtr<ID3DBlob> waterPsBlob = D3dUtil::compileShader(kShaderCode, "PS_WATER", "ps_4_0");
    D3dUtil::check(device->CreateVertexShader(waterVsBlob->GetBufferPointer(), waterVsBlob->GetBufferSize(), nullptr, &m_waterVertexShader), "CreateVertexShader (water)");
    D3dUtil::check(device->CreatePixelShader(waterPsBlob->GetBufferPointer(), waterPsBlob->GetBufferSize(), nullptr, &m_waterPixelShader), "CreatePixelShader (water)");

    const ComPtr<ID3DBlob> modelPsBlob = D3dUtil::compileShader(kShaderCode, "PS_MODEL", "ps_4_0");
    D3dUtil::check(device->CreatePixelShader(modelPsBlob->GetBufferPointer(), modelPsBlob->GetBufferSize(), nullptr, &m_modelPixelShader), "CreatePixelShader (model)");
    const ComPtr<ID3DBlob> glowPsBlob = D3dUtil::compileShader(kShaderCode, "PS_GLOW", "ps_4_0");
    D3dUtil::check(device->CreatePixelShader(glowPsBlob->GetBufferPointer(), glowPsBlob->GetBufferSize(), nullptr, &m_glowPixelShader), "CreatePixelShader (glow)");

    // 2. Input layout (el mapa de sombras reutiliza el de los objetos)
    const D3D11_INPUT_ELEMENT_DESC layout[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0, 0,                        D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT,    0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, D3D11_APPEND_ALIGNED_ELEMENT, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };
    D3dUtil::check(device->CreateInputLayout(layout, _countof(layout), vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &m_inputLayout), "CreateInputLayout");

    // 3. Buffers de constantes
    m_objectBuffer = D3dUtil::createBuffer(device, sizeof(ObjectConstants), D3D11_BIND_CONSTANT_BUFFER,
        nullptr, D3D11_USAGE_DEFAULT, "CreateBuffer (object constants)");
    m_frameBuffer = D3dUtil::createBuffer(device, sizeof(FrameConstants), D3D11_BIND_CONSTANT_BUFFER,
        nullptr, D3D11_USAGE_DEFAULT, "CreateBuffer (frame constants)");

    // 4. Estados: cielo sin profundidad y mapa de sombras (textura de profundidad legible desde el shader).
    D3D11_DEPTH_STENCIL_DESC skyDepth = {};
    skyDepth.DepthEnable = FALSE;
    skyDepth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    skyDepth.DepthFunc = D3D11_COMPARISON_ALWAYS;
    D3dUtil::check(device->CreateDepthStencilState(&skyDepth, &m_skyDepth), "CreateDepthStencilState (sky)");

    // El agua: mezcla por alfa, prueba la profundidad sin escribirla y se ve por las dos caras.
    D3D11_BLEND_DESC blend = {};
    blend.RenderTarget[0].BlendEnable = TRUE;
    blend.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    blend.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blend.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
    blend.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    D3dUtil::check(device->CreateBlendState(&blend, &m_waterBlend), "CreateBlendState (water)");

    // El brillo suma su color a lo que hay detrás (sin escribir profundidad).
    D3D11_BLEND_DESC additive = blend;
    additive.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
    additive.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
    additive.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO;
    additive.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
    D3dUtil::check(device->CreateBlendState(&additive, &m_additiveBlend), "CreateBlendState (additive)");

    D3D11_SAMPLER_DESC modelSampler = {};
    modelSampler.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    modelSampler.AddressU = modelSampler.AddressV = modelSampler.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
    modelSampler.ComparisonFunc = D3D11_COMPARISON_NEVER;
    modelSampler.MaxLOD = D3D11_FLOAT32_MAX;
    D3dUtil::check(device->CreateSamplerState(&modelSampler, &m_modelSampler), "CreateSamplerState (model)");

    D3D11_DEPTH_STENCIL_DESC waterDepth = {};
    waterDepth.DepthEnable = TRUE;
    waterDepth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    waterDepth.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    D3dUtil::check(device->CreateDepthStencilState(&waterDepth, &m_waterDepth), "CreateDepthStencilState (water)");

    D3D11_RASTERIZER_DESC noCull = {};
    noCull.FillMode = D3D11_FILL_SOLID;
    noCull.CullMode = D3D11_CULL_NONE;
    noCull.DepthClipEnable = TRUE;
    D3dUtil::check(device->CreateRasterizerState(&noCull, &m_noCull), "CreateRasterizerState (no cull)");

    D3D11_TEXTURE2D_DESC shadowDesc = {};
    shadowDesc.Width = kShadowMapSize + kLampMapSize; // un solo mapa: el sol y la luna a la izquierda, la lámpara de la cueva a la derecha
    shadowDesc.Height = kShadowMapSize;
    shadowDesc.MipLevels = 1;
    shadowDesc.ArraySize = 1;
    shadowDesc.Format = DXGI_FORMAT_R32_TYPELESS;
    shadowDesc.SampleDesc.Count = 1;
    shadowDesc.Usage = D3D11_USAGE_DEFAULT;
    shadowDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
    ComPtr<ID3D11Texture2D> shadowTexture;
    D3dUtil::check(device->CreateTexture2D(&shadowDesc, nullptr, &shadowTexture), "CreateTexture2D (shadow map)");

    D3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc = {};
    dsvDesc.Format = DXGI_FORMAT_D32_FLOAT;
    dsvDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    D3dUtil::check(device->CreateDepthStencilView(shadowTexture.Get(), &dsvDesc, &m_shadowDsv), "CreateDepthStencilView (shadow map)");

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Format = DXGI_FORMAT_R32_FLOAT;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MipLevels = 1;
    D3dUtil::check(device->CreateShaderResourceView(shadowTexture.Get(), &srvDesc, &m_shadowSrv), "CreateShaderResourceView (shadow map)");

    D3D11_SAMPLER_DESC sampler = {};
    sampler.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
    sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
    sampler.BorderColor[0] = sampler.BorderColor[1] = sampler.BorderColor[2] = sampler.BorderColor[3] = 1.0f; // fuera del mapa: iluminado
    sampler.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
    sampler.MaxLOD = D3D11_FLOAT32_MAX;
    D3dUtil::check(device->CreateSamplerState(&sampler, &m_shadowSampler), "CreateSamplerState (shadow)");

    D3D11_RASTERIZER_DESC raster = {};
    raster.FillMode = D3D11_FILL_SOLID;
    raster.CullMode = D3D11_CULL_BACK;
    raster.DepthClipEnable = TRUE;
    raster.SlopeScaledDepthBias = 1.5f;
    D3dUtil::check(device->CreateRasterizerState(&raster, &m_shadowRaster), "CreateRasterizerState (shadow)");

    // 5. Geometría
    m_device = device;
    m_ocean = createOcean(device);
    m_cone = createCone(device);
    m_cylinder = createCylinder(device);
    m_cube = createCube(device);
    m_island = createIsland(device);
    m_sphere = createSphere(device);
    m_dome = createSphere(device, true);
    m_star = createStar(device);
    m_beam = createBeam(device);
    m_draws.reserve(256);
}

XMMATRIX Renderer3D::lightViewProj(const XMFLOAT3& lightDir, const XMFLOAT3& focus) {
    // La dirección del sol cambia sin parar y cada cambio, por pequeño que sea, hace que los bordes de la sombra "reptan" de texel en texel (parpadeo): el mapa de
    // sombras usa la dirección redondeada a pasos de 0.4 grados, así que entre paso y paso la sombra no se mueve en absoluto.
    XMFLOAT3 dir;
    XMStoreFloat3(&dir, XMVector3Normalize(XMLoadFloat3(&lightDir)));
    constexpr float kStep = 0.4f * 0.01745329252f;
    const float azimuth = std::round(std::atan2(dir.x, dir.z) / kStep) * kStep, elevation = std::round(std::asin((std::clamp)(dir.y, -1.0f, 1.0f)) / kStep) * kStep;
    const XMVECTOR toLight = XMVectorSet(std::sin(azimuth) * std::cos(elevation), std::sin(elevation), std::cos(azimuth) * std::cos(elevation), 0.0f);
    const XMMATRIX view = XMMatrixLookAtLH(XMVectorScale(toLight, kLightDistance), XMVectorZero(), g_XMIdentityR1);
    // El centro del volumen de sombras, en el espacio de la luz, salta de texel en texel: las sombras no tiemblan al moverse.
    XMFLOAT3 f;
    XMStoreFloat3(&f, XMVector3TransformCoord(XMLoadFloat3(&focus), view));
    const float texel = 2.0f * kShadowHalfExtent / static_cast<float>(kShadowMapSize);
    const float cx = std::floor(f.x / texel + 0.5f) * texel, cy = std::floor(f.y / texel + 0.5f) * texel;
    return view * XMMatrixOrthographicOffCenterLH(cx - kShadowHalfExtent, cx + kShadowHalfExtent, cy - kShadowHalfExtent, cy + kShadowHalfExtent,
                                                  f.z - kLightDepth * 0.5f, f.z + kLightDepth * 0.5f);
}

// Luz puntual (lámpara o cristal): proyección en perspectiva desde su propia posición. La dirección a la que mira solo decide qué zona cubre el mapa y se
// redondea a pasos de 10 grados, así que moverse no mueve las sombras: cada punto del mundo recibe siempre la misma sombra de esa lámpara.
XMMATRIX Renderer3D::lampViewProj(const XMFLOAT3& lampPos, float reach) {
    // La lámpara mira siempre hacia abajo: la sombra solo depende de la lámpara y del mundo, nunca de dónde esté el jugador.
    const XMMATRIX view = XMMatrixLookToLH(XMLoadFloat3(&lampPos), XMVectorSet(0.0f, -1.0f, 0.0f, 0.0f), g_XMIdentityR2);
    return view * XMMatrixPerspectiveFovLH(2.1f, 1.0f, 0.8f, reach * 1.2f);
}

void Renderer3D::add(const Mesh& mesh, CXMMATRIX world, const XMFLOAT4& tint, bool castsShadow, DrawKind kind, ID3D11ShaderResourceView* texture) {
    Draw draw = { &mesh, {}, tint, castsShadow, kind, texture };
    XMStoreFloat4x4(&draw.world, world);
    if (mesh.radius > 0.0f) { // esfera envolvente en el mundo: sirve para descartar lo que no se ve
        const XMVECTOR c = XMVector3TransformCoord(XMLoadFloat3(&mesh.center), world);
        const float scale = (std::max)({ XMVectorGetX(XMVector3Length(world.r[0])), XMVectorGetX(XMVector3Length(world.r[1])), XMVectorGetX(XMVector3Length(world.r[2])) });
        draw.sphere = { XMVectorGetX(c), XMVectorGetY(c), XMVectorGetZ(c), mesh.radius * scale };
    }
    m_draws.push_back(draw);
}

void Renderer3D::addModel(const RenderModel& model, CXMMATRIX world, const XMFLOAT4& tint, const ModelPose& pose, bool castsShadow) {
    for (size_t i = 0; i < model.parts.size(); ++i) {
        add(model.parts[i].mesh, model.partMatrix(static_cast<int>(i), pose.get(static_cast<int>(i))) * world, tint, castsShadow,
            DrawKind::MODEL, model.texture.Get());
    }
}

Renderer3D::Frustum Renderer3D::Frustum::make(CXMMATRIX viewProj) {
    XMFLOAT4X4 m;
    XMStoreFloat4x4(&m, viewProj);
    const auto col = [&](int c) { return XMFLOAT4{ m.m[0][c], m.m[1][c], m.m[2][c], m.m[3][c] }; };
    const XMFLOAT4 c0 = col(0), c1 = col(1), c2 = col(2), c3 = col(3);
    const auto add = [](const XMFLOAT4& a, const XMFLOAT4& b, float k) { return XMFLOAT4{ a.x + k * b.x, a.y + k * b.y, a.z + k * b.z, a.w + k * b.w }; };
    Frustum f;
    f.plane[0] = add(c3, c0, 1.0f);  // izquierda
    f.plane[1] = add(c3, c0, -1.0f); // derecha
    f.plane[2] = add(c3, c1, 1.0f);  // abajo
    f.plane[3] = add(c3, c1, -1.0f); // arriba
    f.plane[4] = c2;                 // cerca (z de 0 a 1)
    f.plane[5] = add(c3, c2, -1.0f); // lejos
    for (XMFLOAT4& p : f.plane) {
        const float length = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
        if (length > 1.0e-6f) { p.x /= length; p.y /= length; p.z /= length; p.w /= length; }
    }
    return f;
}

bool Renderer3D::Frustum::sees(const XMFLOAT3& c, float radius) const {
    for (const XMFLOAT4& p : plane) {
        if (p.x * c.x + p.y * c.y + p.z * c.z + p.w < -radius) return false;
    }
    return true;
}

// Modelo de un árbol por tipo, etapa y nivel de detalle (si falta el simplificado se usa el siguiente más detallado).
const RenderModel* Renderer3D::treeModel(int typeId, int stage, int level) {
    const int key = typeId * 100 + stage * 10 + level;
    const auto found = m_treeModels.find(key);
    if (found != m_treeModels.end()) return found->second;
    const std::string name = "trees/" + std::to_string(typeId) + "_" + std::to_string(stage);
    const RenderModel* model = nullptr;
    if (level >= 3) model = m_models.get(m_device, name + "_shadow", false); // sombra: malla simplificada (~1000 triángulos) fija a cualquier distancia
    if (!model && level >= 2) model = m_models.get(m_device, name + "_lod", false);
    if (!model && level >= 1) model = m_models.get(m_device, name + "_mid", false);
    if (!model) model = m_models.get(m_device, name, false);
    m_treeModels[key] = model;
    return model;
}

// Lista única de lo que hay en el mundo: la usan el mapa de sombras y la pantalla.
static const auto kStart = std::chrono::steady_clock::now(); // origen del reloj de adornos

void Renderer3D::collect(const Scene& scene) {
    CRASH_SCOPE();
    m_draws.clear();
    m_scene = &scene;

    for (const Physics::World::Box& wall : scene.world.obstacles) {
        add(m_cube, wallWorld(wall), kWallTint);
    }

    const XMFLOAT3& p = scene.player.body.position;
    CRASH_AT();
    addPlayer(scene); // también en el combate por turnos: el jugador frente al entrenador rival
    const float time = scene.dayCycle.lighting().time;
    m_clock = std::fmod(std::chrono::duration<float>(std::chrono::steady_clock::now() - kStart).count(), 3600.0f);
    addSky(scene, time);
    addGeysers(scene, time);
    addUnderground(scene);
    for (const CaptureTarget* wild : scene.wild.loaded()) {
        const CaptureTarget& target = *wild;
        const float size = target.scale();
        if (size > 0.001f) {
            XMFLOAT3 at = target.drawCenter();
            if (target.eating()) at.y -= size * 0.18f * (0.5f + 0.5f * std::sin(target.eatPhase() * 6.2831853f * 4.0f)); // picotea: la cabeza sube y baja
            if (target.alpha || target.boss) at.y = target.body.position.y + size * 0.5f; // más grande que los demás: se apoya en el suelo, no se hunde
            addCreature(at, size, target.yaw(), target.shownId(), target.shiny());
            if (target.alpha || target.boss) { // corona de estrellas: roja el alfa de una manada, dorada un legendario invocado
                const XMFLOAT4 crown = target.boss ? XMFLOAT4{ 1.0f, 0.88f, 0.35f, 1.0f } : XMFLOAT4{ 1.0f, 0.18f, 0.12f, 1.0f };
                for (int i = 0; i < 3; ++i) {
                    const float a = m_clock * 1.6f + i * (XM_2PI / 3.0f), star = size * 0.14f;
                    add(m_star, XMMatrixScaling(star, star, star) * XMMatrixRotationY(m_clock * 2.0f + i) *
                        XMMatrixTranslation(at.x + std::cos(a) * size * 0.35f, at.y + size * 0.62f + 0.12f * std::sin(m_clock * 3.0f + i), at.z + std::sin(a) * size * 0.35f), crown, false);
                }
            }
        }

        if (const CaptureSequence* sequence = target.sequence()) addCapture(*sequence);
    }

    bool petInTheWay = false; // apuntando, el acompañante no tapa la cámara
    if (scene.companion.active() && scene.camera.aimBlend() > 0.3f) {
        const XMFLOAT3 eye = scene.camera.eye(scene.player.body.position), at = scene.companion.center();
        const float dx = at.x - eye.x, dy = at.y - eye.y, dz = at.z - eye.z;
        petInTheWay = dx * dx + dy * dy + dz * dz < 5.0f * 5.0f;
    }
    if (scene.companion.active() && !petInTheWay && !scene.battle) {
        const Companion& pet = scene.companion;
        const float size = Companion::SIZE * pet.scale() * pet.evolveScale();
        if (size > 0.001f) {
            const XMFLOAT3 at = pet.drawCenter();
            addCreature({ at.x, at.y + pet.bob(), at.z }, size, pet.yaw(), pet.speciesId(), pet.shiny());
            if (pet.glow() > 0.01f) { // evolución: un resplandor blanco que crece y envuelve al pokémon
                const float k = size * (1.2f + 0.8f * pet.glow());
                add(m_sphere, XMMatrixScaling(k, k, k) * XMMatrixTranslation(at.x, at.y, at.z), { 1.0f, 1.0f, 1.0f, 0.85f * pet.glow() }, false, DrawKind::GLOW);
            }
        }
        if (const BallTransfer* transfer = pet.transfer()) addTransfer(*transfer, pet.drawCenter(), Companion::SIZE * pet.scale());
    }

    if (const BallTransfer* thrown = scene.trainerBall()) addTransfer(*thrown, scene.wild.foe() ? scene.wild.foe()->center() : thrown->pose().position, Companion::SIZE); // pokéball del entrenador del mundo

    for (const Scene::Strike& strike : scene.strikes) { // golpe del acompañante: rayo (a distancia) e impacto con el color de su tipo
        int r = 255, g = 255, b = 255;
        PokemonStyle::typeRgb(strike.typeId, r, g, b);
        const float fade = 1.0f - strike.age / Scene::STRIKE_TIME;
        const XMFLOAT3 tone = { static_cast<float>(r) / 255.0f, static_cast<float>(g) / 255.0f, static_cast<float>(b) / 255.0f };
        if (strike.ranged) addGlowBetween(strike.from, strike.to, 0.16f * fade + 0.04f, { tone.x, tone.y, tone.z, 0.9f * fade });
        const float k = 0.25f + 0.6f * (1.0f - fade);
        add(m_sphere, XMMatrixScaling(k, k, k) * XMMatrixTranslation(strike.to.x, strike.to.y, strike.to.z), { tone.x, tone.y, tone.z, 1.1f * fade }, false, DrawKind::GLOW);
    }

    for (const Chest& chest : scene.chests.entities) addChest(chest);
    m_stageData = &scene.data(); // addNode lee de ahí las etapas de crecimiento de cada planta (tabla plantable)
    if (scene.atFarm()) { addStation(scene); addWorkTables(scene); addBuildGhost(scene); }
    for (const ResourceNode& node : scene.nodes) {
        const float dx = node.body.position.x - p.x, dz = node.body.position.z - p.z;
        if (scene.battle) { // en el combate por turnos la zona de combate queda despejada
            const XMFLOAT3 a = scene.arenaCenter();
            const float ax = node.body.position.x - a.x, az = node.body.position.z - a.z;
            if (ax * ax + az * az < (Scene::ARENA_RADIUS + 1.5f) * (Scene::ARENA_RADIUS + 1.5f)) continue;
        }
        if (!node.gone() && dx * dx + dz * dz <= kNodeDrawRange * kNodeDrawRange) addNode(node);
    }
    for (const GroundItem& item : scene.groundItems.entities) addGroundItem(item);
    for (const Fruit& fruit : scene.fruits) addFruit(fruit);
    addFootprints(scene);
    addMachine(scene.machine);
    addMachine(scene.baseMachine);
    if (scene.atFarm()) addBoard(scene);
    addStatue(scene);
    addIncubator(scene);
    addLegendZones(scene);
    addPortal(scene.gate, { 0.35f, 0.80f, 1.0f });
    addPortal(scene.farmGate, { 0.45f, 1.0f, 0.55f });
    addFarm(scene);
    CRASH_AT();
    addProfessor(scene);
    addStarterMachine(scene);
    CRASH_AT();
    addTrainers(scene);
    CRASH_AT();
    if (scene.battle) { addArena(scene); CRASH_AT(); addBattle(scene); }
    CRASH_AT();

    for (const Pokeball& ball : scene.balls) addBall(ball);
}

// Jugador: torso, cabeza, dos brazos y dos piernas (cubos) con la postura de PlayerPose (andar, trepar, nadar, bucear, usar una
// herramienta) y, si la usa, la herramienta en la mano.
void Renderer3D::addPlayer(const Scene& scene) {
    const Player& player = scene.player;
    const PlayerPose pose = player.pose();
    const XMFLOAT3& p = player.body.position;
    const XMMATRIX root = XMMatrixScaling(1.0f, player.heightScale(), 1.0f) * XMMatrixRotationY(player.facing()) * XMMatrixTranslation(p.x, p.y, p.z);
    const XMMATRIX hip = XMMatrixRotationX(pose.lean) * XMMatrixTranslation(0.0f, kHip, 0.0f) * root; // el cuerpo se inclina desde la cadera

    const bool girl = scene.playerFemale;
    static const XMFLOAT4 skin = { 0.95f, 0.78f, 0.62f, 0.0f }, pants = { 0.20f, 0.26f, 0.52f, 0.0f }, hair = { 0.18f, 0.12f, 0.10f, 0.0f };
    const XMFLOAT4 shirt = girl ? XMFLOAT4{ 0.88f, 0.34f, 0.56f, 0.0f } : XMFLOAT4{ 0.85f, 0.18f, 0.18f, 0.0f };
    constexpr float ARM = 0.5f, LEG = kHip, SHOULDER_X = 0.32f, SHOULDER_Y = 0.46f, LEG_X = 0.12f;

    add(m_cube, XMMatrixScaling(0.50f, 0.52f, 0.28f) * XMMatrixTranslation(0.0f, 0.26f, 0.0f) * hip, shirt);                  // torso
    add(m_cube, XMMatrixScaling(0.30f, 0.30f, 0.30f) * XMMatrixTranslation(0.0f, 0.68f, 0.02f) * hip, skin);                 // cabeza
    add(m_cube, XMMatrixScaling(0.32f, 0.10f, 0.32f) * XMMatrixTranslation(0.0f, 0.86f, 0.01f) * hip, hair);                 // pelo
    if (girl) { // pelo largo: nuca y coleta
        add(m_cube, XMMatrixScaling(0.32f, 0.30f, 0.07f) * XMMatrixTranslation(0.0f, 0.68f, -0.15f) * hip, hair);
        add(m_cube, XMMatrixScaling(0.10f, 0.34f, 0.10f) * XMMatrixTranslation(0.0f, 0.52f, -0.22f) * hip, hair);
    }

    // Miembro colgando desde su articulación: 'angle' lo levanta hacia delante, 'roll' lo separa del cuerpo.
    const auto limbFrame = [&](float x, float y, float angle, float roll) {
        return XMMatrixRotationX(-angle) * XMMatrixRotationZ(roll) * XMMatrixTranslation(x, y, 0.0f) * hip;
    };
    const auto limb = [&](const XMFLOAT4& tint, float width, float length, const XMMATRIX& frame) {
        add(m_cube, XMMatrixScaling(width, length, width) * XMMatrixTranslation(0.0f, -length * 0.5f, 0.0f) * frame, tint);
    };
    const XMMATRIX rightArm = limbFrame(SHOULDER_X, SHOULDER_Y, pose.rightArm, pose.rightRoll);
    const XMMATRIX leftArm = limbFrame(-SHOULDER_X, SHOULDER_Y, pose.leftArm, -pose.leftRoll);
    limb(skin, 0.13f, ARM, rightArm);
    limb(skin, 0.13f, ARM, leftArm);
    limb(pants, 0.18f, LEG, limbFrame(LEG_X, 0.0f, pose.rightLeg, 0.0f));
    limb(pants, 0.18f, LEG, limbFrame(-LEG_X, 0.0f, pose.leftLeg, 0.0f));

    if (player.diving() && player.breathesUnderwater) { // burbuja de aire alrededor de la cabeza
        const float t = scene.world.time;
        add(m_cube, XMMatrixScaling(0.78f, 0.78f, 0.78f) * XMMatrixRotationY(t * 0.6f) * XMMatrixTranslation(0.0f, 0.68f, 0.02f) * hip, { 0.78f, 0.93f, 1.0f, 0.22f }, false);
        for (int i = 0; i < 6; ++i) {
            const float a = t * 1.4f + i * 1.0472f, rise = std::fmod(t * 0.7f + i * 0.17f, 1.0f);
            add(m_cube, XMMatrixScaling(0.07f, 0.07f, 0.07f) * XMMatrixTranslation(std::cos(a) * 0.42f, 0.35f + rise * 0.7f, std::sin(a) * 0.42f) * hip, { 0.9f, 0.97f, 1.0f, 0.45f }, false);
        }
    }

    if (pose.holding != PlayerAction::NONE) {
        const XMMATRIX hand = XMMatrixRotationX(-pose.toolTilt) * XMMatrixTranslation(0.0f, -ARM, 0.0f) * rightArm; // marco de la mano: -y sigue la dirección del brazo
        const Scene::HeldTool held = scene.heldTool(pose.holding);
        if (pose.holding == PlayerAction::WATER) addWateringCan(hand); // la regadera aún no tiene modelo 3D
        else if (held.level >= 1) addToolModel(scene, pose.holding, held.model, hand); // sin su modelo no se dibuja nada: el motivo queda en app.log
        addPotionFx(scene, hand);
    }
}

// Modelo 3D de la herramienta en la mano (assets/models/items/herramientas/<id>_<nivel>.glb). Las hachas y los picos son estáticos; la caña tiene
// huesos y cada fase de la pesca reproduce su animación (<modelo>_lanzar/picar/recoger.json) ajustada a lo que dura esa fase. El modelo se dibuja entero,
// tal como está hecho: con su hilo y su corcho, que son parte de la caña.
// Devuelve false si el modelo no existe.
bool Renderer3D::addToolModel(const Scene& scene, PlayerAction action, const std::string& name, CXMMATRIX hand) {
    CRASH_SCOPE();
    const RenderModel* model = m_models.get(m_device, name, false);
    if (!model) return false;
    const bool rod = action == PlayerAction::FISH;
    // Del modelo a la mano (-y es el brazo, +z delante). Hacha, pico y caña tienen el mango en el origen (la caña, en x = -0,36 ya espejado) y la cabeza arriba (y);
    // el modelo llega espejado a DirectX y sus herramientas miran hacia +x: ese lado (el filo del hacha, la punta de la caña, que también se inclina hacia +x al lanzar) queda hacia delante.
    const XMMATRIX orient = XMMATRIX(XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f), XMVectorSet(0.0f, -1.0f, 0.0f, 0.0f), XMVectorSet(1.0f, 0.0f, 0.0f, 0.0f), XMVectorSet(0.0f, 0.0f, 0.0f, 1.0f));
    const XMMATRIX grip = rod ? XMMatrixTranslation(0.296f, -0.093f, 0.0f) : XMMatrixTranslation(0.0f, -0.12f, 0.0f); // por dónde se agarra: la caña, un poco por encima del culatín (x = -0,36 en el modelo)
    const XMMATRIX world = grip * orient * hand;

    if (model->skinned()) {
        const Fishing& fishing = scene.fishing;
        const char* clipName = nullptr;
        float fraction = 0.0f;
        switch (fishing.phase()) {
            case Fishing::Phase::CASTING: clipName = "lanzar";  fraction = fishing.phaseTime() / Fishing::CAST_TIME; break;
            case Fishing::Phase::WAITING: clipName = "lanzar";  fraction = 1.0f; break;
            case Fishing::Phase::BITING:  clipName = "picar";   fraction = fishing.phaseTime() / Fishing::BITE_WINDOW; break;
            case Fishing::Phase::HOOKED:  clipName = "recoger"; fraction = fishing.phaseTime() / HOOK_ANIM_TIME; break;
            default: break;
        }
        const SkinUtil::Clip* clip = clipName ? m_models.clip(name, clipName) : nullptr;
        const float time = clip ? (std::clamp)(fraction, 0.0f, 1.0f) * clip->duration : 0.0f;
        XMFLOAT3 end = {}, up = {};
        const XMFLOAT3* lineEnd = nullptr;
        if (fishing.active()) { // el corcho va al agua: el punto donde cayó, en coordenadas del modelo
            const XMFLOAT3& b = fishing.bobber();
            XMStoreFloat3(&end, XMVector3Transform(XMVectorSet(b.x, b.y, b.z, 1.0f), XMMatrixInverse(nullptr, grip * orient * hand)));
            lineEnd = &end;
            XMStoreFloat3(&up, XMVector3TransformNormal(XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f), XMMatrixInverse(nullptr, grip * orient * hand))); // el corcho flota derecho en el mundo, sin seguir el giro de la caña
        }
        model->pose(m_context, clip, time, false, nullptr, lineEnd, lineEnd ? &up : nullptr);
    }
    addModel(*model, world, { 1.0f, 1.0f, 1.0f, 0.0f }, ModelPose());
    return true;
}

// La regadera en la mano (marco: el origen es la mano y -y apunta hacia donde apunta el brazo). Es la única herramienta sin modelo 3D.
void Renderer3D::addWateringCan(CXMMATRIX hand) {
    static const XMFLOAT4 blue = { 0.20f, 0.42f, 0.85f, 0.0f };
    const auto part = [&](float sx, float sy, float sz, float x, float y, float z) {
        add(m_cube, XMMatrixScaling(sx, sy, sz) * XMMatrixTranslation(x, y, z) * hand, blue);
    };
    part(0.26f, 0.22f, 0.22f, 0.0f, -0.12f, 0.08f);
    part(0.05f, 0.05f, 0.30f, 0.0f, -0.10f, 0.30f);
}

// Decorado de las galerías cercanas a la cámara y las luces que iluminan sus paredes (lámparas y cristales).
void Renderer3D::addUnderground(const Scene& scene) {
    m_lamps.clear();
    const Underground& under = scene.habitats.under();
    if (under.empty()) return;
    const XMFLOAT3& eye = m_eye;
    const auto tint = [](float r, float g, float b, float glow = 0.0f) { return XMFLOAT4{ r, g, b, glow }; };
    const XMFLOAT4 rock = tint(0.95f, 0.93f, 0.9f), timber = tint(0.42f, 0.30f, 0.18f), steel = tint(0.55f, 0.56f, 0.62f);

    // Viga o barra entre dos puntos, de sección cuadrada.
    const auto bar = [&](const XMFLOAT3& a, const XMFLOAT3& b, float thickness, const XMFLOAT4& color) {
        const float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
        const float length = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (length < 1.0e-3f) return;
        add(m_cube, XMMatrixScaling(thickness, thickness, length) * XMMatrixRotationRollPitchYaw(-std::asin(dy / length), std::atan2(dx, dz), 0.0f) *
                    XMMatrixTranslation((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f, (a.z + b.z) * 0.5f), color, true);
    };
    const auto block = [&](const XMFLOAT3& size, float yaw, const XMFLOAT3& at, const XMFLOAT4& color) {
        add(m_cube, XMMatrixScaling(size.x, size.y, size.z) * XMMatrixRotationY(yaw) * XMMatrixTranslation(at.x, at.y, at.z), color, true);
    };

    using Prop = Underground::Prop;
    for (const Prop& prop : under.props()) {
        const float dx = prop.a.x - eye.x, dz = prop.a.z - eye.z;
        const float d2 = dx * dx + dz * dz;
        if (d2 > kCaveDrawRange * kCaveDrawRange) continue;
        const Underground::Style& style = Underground::style(prop.color);
        const XMFLOAT3& a = prop.a;
        const float turn = std::fmod(a.x * 12.9898f + a.z * 78.233f, 6.2831853f); // giro fijo de cada elemento
        switch (prop.type) {
            case Prop::STALACTITE:
                add(m_cone, XMMatrixScaling(prop.w, prop.h, prop.w) * XMMatrixRotationY(turn) * XMMatrixTranslation(a.x, a.y, a.z), rock, false);
                break;
            case Prop::STALAGMITE:
                add(m_cone, XMMatrixScaling(prop.w, prop.h, prop.w) * XMMatrixRotationY(turn) * XMMatrixRotationX(XM_PI) * XMMatrixTranslation(a.x, a.y, a.z), rock, true);
                break;
            case Prop::PILLAR: {
                const float height = prop.b.y - a.y;
                add(m_cone, XMMatrixScaling(prop.w * 1.5f, height * 0.5f, prop.w * 1.5f) * XMMatrixTranslation(a.x, a.y + height * 0.5f, a.z), rock, false);
                add(m_cone, XMMatrixScaling(prop.w * 1.5f, height * 0.5f, prop.w * 1.5f) * XMMatrixRotationX(XM_PI) * XMMatrixTranslation(a.x, a.y + height * 0.5f, a.z), rock, false);
                break;
            }
            case Prop::BOULDER:
                block({ prop.w, prop.w * 0.7f, prop.w * 0.85f }, turn, { a.x, a.y, a.z }, tint(0.5f, 0.48f, 0.46f));
                break;
            case Prop::CRYSTAL:
                block({ prop.w, prop.h, prop.w }, turn, { a.x, a.y + prop.h * 0.5f, a.z }, tint(style.r, style.g, style.b, style.glow));
                block({ prop.w * 0.6f, prop.h * 0.7f, prop.w * 0.6f }, turn + 0.8f, { a.x + prop.w * 0.7f, a.y + prop.h * 0.35f, a.z }, tint(style.r, style.g, style.b, style.glow));
                if (d2 < kLampRange * kLampRange) m_lamps.push_back({ { a.x, a.y + prop.h * 0.5f, a.z }, 7.0f, { style.r * style.glow, style.g * style.glow, style.b * style.glow }, std::sqrt(d2) });
                break;
            case Prop::ORE: // el mundo no tiene minerales (solo la mina de la base): las vetas decorativas de las cuevas tampoco se dibujan
                break;
            case Prop::LAMP: {
                const XMFLOAT3& n = prop.b;
                const XMFLOAT3 tip = { a.x + n.x * 0.28f, a.y, a.z + n.z * 0.28f };
                bar(a, tip, 0.06f, timber);
                block({ 0.2f, 0.26f, 0.2f }, turn, { tip.x, tip.y - 0.08f, tip.z }, tint(1.0f, 0.78f, 0.35f, 1.0f));
                if (d2 < kLampRange * kLampRange) m_lamps.push_back({ tip, 13.0f, { 1.0f, 0.78f, 0.42f }, std::sqrt(d2) });
                break;
            }
            case Prop::POST:
                block({ prop.w, prop.h, prop.w }, 0.0f, { a.x, a.y + prop.h * 0.5f, a.z }, timber);
                break;
            case Prop::BEAM:
                bar(a, prop.b, prop.w, timber);
                break;
            case Prop::SLEEPER:
                block({ prop.w, 0.1f, 0.22f }, std::atan2(prop.b.x, prop.b.z), a, timber);
                break;
            case Prop::RAIL:
                bar(a, prop.b, prop.w, steel);
                break;
            case Prop::CART: {
                const float yaw = std::atan2(prop.b.x, prop.b.z), w = prop.w;
                block({ w * 0.9f, w * 0.5f, w * 1.3f }, yaw, { a.x, a.y + w * 0.5f, a.z }, tint(0.40f, 0.36f, 0.34f));
                block({ w * 0.75f, w * 0.18f, w * 1.1f }, yaw, { a.x, a.y + w * 0.78f, a.z }, tint(0.16f, 0.15f, 0.15f));
                const float cx = std::cos(yaw), sx = std::sin(yaw); // ruedas: dos por lado
                for (const float side : { -1.0f, 1.0f }) for (const float end : { -1.0f, 1.0f }) {
                    block({ 0.07f, w * 0.28f, w * 0.28f }, yaw, { a.x + cx * side * w * 0.5f + sx * end * w * 0.42f, a.y + w * 0.16f, a.z - sx * side * w * 0.5f + cx * end * w * 0.42f }, steel);
                }
                break;
            }
        }
    }
    std::sort(m_lamps.begin(), m_lamps.end(), [](const Lamp& l, const Lamp& r) { return l.distance < r.distance; });
    if (m_lamps.size() > static_cast<size_t>(kLamps)) m_lamps.resize(kLamps);
}

// Islas del cielo: en el mar, las corrientes ascendentes que llevan hasta ellas (la base de nube de cada isla es una malla fija: createSkyBase).
void Renderer3D::addSky(const Scene& scene, float time) {
    const XMFLOAT3& p = scene.player.body.position;
    for (const Physics::World::Updraft& stream : scene.habitats.updrafts()) { // la corriente: una espiral de bloques claros que sube del mar al cielo
        const float dx = stream.x - p.x, dz = stream.z - p.z;
        if (dx * dx + dz * dz > 300.0f * 300.0f) continue;
        const float base = (std::max)(scene.world.waterLevel(stream.x, stream.z), scene.world.groundHeight(stream.x, stream.z));
        const int count = static_cast<int>((stream.topY - base) / 3.0f);
        for (int i = 0; i < count; ++i) {
            const float a = time * 1.2f + i * 0.6f, r = stream.radius * (0.35f + 0.5f * std::fabs(std::sin(i * 1.3f)));
            add(m_cube, XMMatrixScaling(0.8f, 0.8f, 0.8f) * XMMatrixRotationY(a) * XMMatrixTranslation(stream.x + std::cos(a) * r, base + std::fmod(i * 3.0f + time * 14.0f, stream.topY - base), stream.z + std::sin(a) * r), { 0.82f, 0.95f, 1.0f, 1.0f }, false);
        }
    }
}

// Géiseres: el vapor sube siempre de la charca; al erupcionar, un chorro de bloques de agua blanca sube hasta su altura y cae.
void Renderer3D::addGeysers(const Scene& scene, float time) {
    const XMFLOAT3& p = scene.player.body.position;
    for (const Physics::World::Geyser& geyser : scene.world.geysers) {
        const float dx = geyser.x - p.x, dz = geyser.z - p.z;
        if (dx * dx + dz * dz > 220.0f * 220.0f) continue;
        const float base = (std::max)(scene.world.waterLevel(geyser.x, geyser.z), scene.world.groundHeight(geyser.x, geyser.z));
        const float level = scene.world.eruption(geyser);
        const float steam = geyser.radius * (level > 0.0f ? 1.4f : 0.7f);
        for (int i = 0; i < 6; ++i) { // vapor sobre el lago
            const float rise = std::fmod(time * 0.8f + i * 0.17f, 1.0f), size = (0.8f + 2.0f * rise) * (level > 0.0f ? 1.6f : 1.0f);
            add(m_cube, XMMatrixScaling(size, size, size) * XMMatrixRotationY(time + i) * XMMatrixTranslation(geyser.x + std::sin(i * 2.4f) * steam, base + 0.4f + rise * 5.0f, geyser.z + std::cos(i * 2.4f) * steam),
                { 0.92f, 0.94f, 0.96f, 1.0f }, false);
        }
        if (level <= 0.0f) continue;
        // Chorro vertical: una columna de agua que sube desde el centro del lago hasta la altura de la erupción...
        const float top = geyser.height * level;
        const int count = static_cast<int>(top / 0.9f);
        for (int i = 0; i < count; ++i) {
            const float t = static_cast<float>(i) / (std::max)(count, 1), a = time * 9.0f + i * 1.9f, r = geyser.radius * 0.3f * (1.0f - 0.5f * t) * std::fabs(std::sin(i * 2.7f));
            const float s = geyser.radius * (0.75f - 0.35f * t);
            add(m_cube, XMMatrixScaling(s, 0.9f, s) * XMMatrixRotationY(a) * XMMatrixTranslation(geyser.x + std::cos(a) * r, base + t * top, geyser.z + std::sin(a) * r),
                { 0.85f, 0.95f, 1.0f, 0.25f }, false);
        }
        // ...y las gotas que lanza hacia arriba y que caen de vuelta en el lago.
        constexpr int DROPS = 36;
        for (int i = 0; i < DROPS; ++i) {
            const float u = std::fmod(time * 0.45f + static_cast<float>(i) / DROPS, 1.0f), a = i * 2.399f, landing = geyser.radius * (0.8f + 2.2f * std::fabs(std::sin(i * 1.7f)));
            const float y = top * (0.35f + 0.65f * std::fabs(std::sin(i * 0.9f))) * 4.0f * u * (1.0f - u), r = landing * u, size = 0.35f + 0.25f * std::fabs(std::sin(i * 3.1f));
            add(m_cube, XMMatrixScaling(size, size, size) * XMMatrixRotationY(a) * XMMatrixTranslation(geyser.x + std::cos(a) * r, base + y, geyser.z + std::sin(a) * r),
                { 0.80f, 0.92f, 1.0f, 0.35f }, false);
        }
    }
}

// Pokémon (salvaje o compañero): cubo del color de su especie con un morro amarillo que marca hacia dónde mira.
void Renderer3D::addCreature(const XMFLOAT3& c, float size, float yaw, int speciesId, bool shiny) {
    const XMFLOAT3 base = PokemonStyle::color(speciesId);
    const XMFLOAT3 color = shiny ? PokemonStyle::shiny(base) : base;
    add(m_cube, XMMatrixScaling(size, size, size) * XMMatrixTranslation(c.x, c.y, c.z), { color.x, color.y, color.z, shiny ? 0.3f : 0.0f });

    const float nose = size * 0.4f;
    add(m_cube, XMMatrixScaling(nose, nose, nose) *
        XMMatrixTranslation(c.x + std::sin(yaw) * size * 0.5f, c.y + size * 0.15f, c.z + std::cos(yaw) * size * 0.5f), kNoseTint);

    if (!shiny) return;
    // Los shiny centellean: estrellas doradas que orbitan y laten a su alrededor.
    constexpr int SPARKLES = 5;
    constexpr XMFLOAT4 GOLD = { 1.0f, 0.92f, 0.45f, 1.0f };
    for (int i = 0; i < SPARKLES; ++i) {
        const float phase = m_clock * 1.4f + i * (XM_2PI / SPARKLES);
        const float pulse = 0.5f + 0.5f * std::sin(m_clock * 5.0f + i * 2.1f);
        const float star = size * (0.10f + 0.16f * pulse);
        const float radius = size * (0.85f + 0.2f * std::sin(m_clock * 0.9f + i));
        add(m_star, XMMatrixScaling(star, star, star) * XMMatrixRotationY(m_clock * 2.0f + i) *
            XMMatrixTranslation(c.x + std::cos(phase) * radius, c.y + size * (0.1f + 0.9f * std::fmod(m_clock * 0.35f + i * 0.2f, 1.0f)) - size * 0.3f, c.z + std::sin(phase) * radius), GOLD, false);
    }
}

// Nodo de recolección: árbol (tronco y copa), roca (bloques irregulares, con vetas si es mena) o arbusto. Se sacude al golpearlo.
// Nunca desaparece: un árbol talado deja el tocón y vuelve a crecer, una roca o mena regenera su mineral y un arbusto
// recogido se queda sin frutos hasta que le vuelven a crecer.
namespace {
// Árboles con modelo .glb por etapa (assets/models/trees/<id>_<etapa>.glb, 3 etapas de crecimiento; ya vienen a su tamaño): roble, pino, abedul, palmera, cerezo, acacia, manzano y platanera (y, para lejos, <id>_<etapa>_lod.glb).
constexpr bool hasTreeModel(int typeId) { return typeId == 1 || typeId == 8 || typeId == 9 || typeId == 10 || typeId == 11 || typeId == 14 || typeId == 28 || typeId == 29; }
constexpr float CHERRY_FRUIT_SCALE = 2.0f; // cereza.glb viene a medio tamaño
constexpr float APPLE_FRUIT_SCALE = 1.5f;  // la manzana (10 cm) se agranda un poco para que se vea colgando del árbol
constexpr const char* CHERRY_MODEL = "fruits/cherry"; // assets/models/fruits/cherry.glb
constexpr const char* APPLE_MODEL = "fruits/apple";   // assets/models/fruits/apple.glb
}

void Renderer3D::addNode(const ResourceNode& node) {
    const ResourceStyle::Look look = ResourceStyle::look(node.typeId());
    const XMFLOAT3& p = node.body.position;
    // Un árbol plantado en una parcela nace como brote (no como tocón): su crecimiento se dibuja desde el tamaño pequeño del árbol joven.
    const float g = node.plot() && ResourceStyle::isTree(look.shape) ? ResourceStyle::STUMP_UNTIL + (1.0f - ResourceStyle::STUMP_UNTIL) * node.growth() : node.growth();
    const XMMATRIX base = XMMatrixTranslation(node.shakeOffset(), 0.0f, 0.0f) * XMMatrixRotationY(node.yaw()) * XMMatrixTranslation(p.x, p.y, p.z);

    // Bloque (tamaño, giro, posición local, color, brillo) bajo una transformación de grupo.
    const auto draw = [&](const XMMATRIX& group, const XMFLOAT3& size, float yaw, const XMFLOAT3& at, const XMFLOAT3& color, float glow) {
        add(m_cube, XMMatrixScaling(size.x, size.y, size.z) * XMMatrixRotationY(yaw) * XMMatrixTranslation(at.x, at.y, at.z) * group,
            { color.x, color.y, color.z, glow });
    };
    const auto part = [&](const XMFLOAT3& size, float yaw, const XMFLOAT3& at, const XMFLOAT3& color, float glow) { draw(base, size, yaw, at, color, glow); };

    using Shape = ResourceStyle::Shape;
    if (node.fruitReady()) { // frutal maduro de la granja: se ve la fruta en el árbol (se recoge con interactuar)
        const Fruit::Kind kind = node.typeId() == 10 ? Fruit::Kind::COCONUT : node.typeId() == 29 ? Fruit::Kind::BANANA : node.typeId() == 28 ? Fruit::Kind::APPLE : Fruit::Kind::CHERRY;
        const int count = kind == Fruit::Kind::COCONUT ? 3 : kind == Fruit::Kind::BANANA ? 2 : 7;
        for (int i = 0; i < count; ++i) {
            const float angle = node.yaw() + i * 2.4f, out = kind == Fruit::Kind::COCONUT ? 0.4f : kind == Fruit::Kind::BANANA ? 0.7f : 1.0f + 0.25f * (i % 4);
            const float up = look.height * (kind == Fruit::Kind::COCONUT ? 0.9f : kind == Fruit::Kind::BANANA ? 0.78f : 0.55f + 0.05f * (i % 5));
            addFruit(Fruit(kind, 0, XMFLOAT3{ p.x + std::sin(angle) * out, p.y + up, p.z + std::cos(angle) * out }, 0.0f, 0.0f));
        }
    }
    if (ResourceStyle::isTree(look.shape)) {
        using ResourceStyle::STUMP_HEIGHT;
        if (ResourceStyle::stump(look, g)) {
            part({ 0.55f, STUMP_HEIGHT, 0.55f }, 0.0f, { 0.0f, STUMP_HEIGHT * 0.5f, 0.0f }, look.body, 0.0f);
            part({ 0.4f, 0.03f, 0.4f }, 0.0f, { 0.0f, STUMP_HEIGHT + 0.01f, 0.0f }, { look.body.x * 1.35f, look.body.y * 1.3f, look.body.z * 1.2f }, 0.0f);
            return;
        }
        if (hasTreeModel(node.typeId())) { // modelo .glb por etapa (assets/models/trees/<id>_<etapa>.glb)
            const float t = (g - ResourceStyle::STUMP_UNTIL) / (1.0f - ResourceStyle::STUMP_UNTIL); // 0..1 desde que brota del tocón
            const bool grown = node.growth() >= 1.0f; // la etapa 3 es el árbol adulto: solo cuando ha terminado de crecer (es cuando da fruta o se puede talar)
            const int stage = grown ? 3 : t < 0.3f ? 1 : 2;
            const float lo = stage == 1 ? 0.0f : 0.3f, hi = 1.0f;
            const float s = stage == 3 ? 1.0f : (0.85f + 0.15f * std::clamp((t - lo) / (hi - lo), 0.0f, 1.0f)); // crece un poco dentro de cada etapa
            const float ex = p.x - m_eye.x, ez = p.z - m_eye.z;
            const float fx = p.x - m_focus.x, fz = p.z - m_focus.z;
            const float d = (std::min)(std::sqrt(ex * ex + ez * ez), std::sqrt(fx * fx + fz * fz));
            const XMMATRIX& at = base;
            // Tres niveles de detalle (completo, medio y lejano) con fundido entre ellos para que no se note el cambio; la sombra usa siempre uno barato.
            const float s1 = stage >= 2 ? std::clamp((d - (kLod1 - kLodBand1)) / (2.0f * kLodBand1), 0.0f, 1.0f) : 0.0f;
            const float s2 = stage >= 2 ? std::clamp((d - (kLod2 - kLodBand2)) / (2.0f * kLodBand2), 0.0f, 1.0f) : 0.0f;
            const auto put = [&](int level, float fade, bool invert, bool visible, bool shadow) {
                const RenderModel* model = treeModel(node.typeId(), stage, level);
                if (!model) return false;
                const RenderModel* ground = level >= 3 ? treeModel(node.typeId(), stage, 2) : model; // la malla de sombra se apoya donde la del nivel lejano
                const size_t first = m_draws.size();
                addModel(*model, XMMatrixTranslation(0.0f, -(ground ? ground : model)->boundsMin.y, 0.0f) * XMMatrixScaling(s, s, s) * at, { 1.0f, 1.0f, 1.0f, 0.0f }, ModelPose(), shadow);
                for (size_t i = first; i < m_draws.size(); ++i) { m_draws[i].fade = { fade, invert ? 1.0f : 0.0f }; m_draws[i].visible = visible; m_draws[i].soft = visible ? 1.0f : 0.0f; }
                return true;
            };
            if (treeModel(node.typeId(), stage, 0)) {
                if (s1 < 1.0f) put(0, 1.0f - s1, false, true, false);
                if (stage >= 2 && s1 > 0.0f && s2 < 1.0f) {
                    if (s1 < 1.0f) put(1, 1.0f - s1, true, true, false);
                    else if (s2 > 0.0f) put(1, 1.0f - s2, false, true, false);
                    else put(1, 1.0f, false, true, false);
                }
                if (stage >= 2 && s2 > 0.0f) {
                    if (s2 < 1.0f) put(2, 1.0f - s2, true, true, false);
                    else put(2, 1.0f, false, true, false);
                }
                const float sdx = p.x - m_focus.x, sdz = p.z - m_focus.z; // la sombra depende de la distancia al foco de la luz, no de la cámara
                const float sd = std::sqrt(sdx * sdx + sdz * sdz);
                if (sd < kShadowCasterRange) put(stage >= 2 ? 3 : 0, 1.0f, false, false, true); // solo sombra: siempre la misma malla barata (sin saltos al moverse)
                return;
            }
        }
        const float k = ResourceStyle::treeScale(g); // el árbol joven crece entero desde el tocón
        const XMMATRIX tree = XMMatrixScaling(k, k, k) * base;
        if (look.shape == Shape::CONIFER) {
            draw(tree, { 0.45f, 1.5f, 0.45f }, 0.0f, { 0.0f, 0.75f, 0.0f }, look.body, 0.0f);
            draw(tree, { 2.4f, 1.0f, 2.4f }, 0.0f, { 0.0f, 1.7f, 0.0f }, look.accent, 0.0f);
            draw(tree, { 1.7f, 1.0f, 1.7f }, 0.4f, { 0.0f, 2.55f, 0.0f }, look.accent, 0.0f);
            draw(tree, { 1.0f, 1.0f, 1.0f }, 0.8f, { 0.0f, 3.4f, 0.0f }, look.accent, 0.0f);
        } else if (look.shape == Shape::JUNGLE) {
            draw(tree, { 0.7f, 3.4f, 0.7f }, 0.0f, { 0.0f, 1.7f, 0.0f }, look.body, 0.0f);
            draw(tree, { 3.6f, 1.3f, 3.6f }, 0.0f, { 0.0f, 3.9f, 0.0f }, look.accent, 0.0f);
            draw(tree, { 2.6f, 1.2f, 2.6f }, 0.6f, { 0.3f, 4.9f, -0.2f }, { look.accent.x * 1.15f, look.accent.y * 1.15f, look.accent.z * 1.15f }, 0.0f);
            draw(tree, { 0.12f, 1.6f, 0.12f }, 0.0f, { 1.3f, 3.1f, 0.9f }, { 0.14f, 0.45f, 0.14f }, 0.0f); // lianas
            draw(tree, { 0.12f, 1.2f, 0.12f }, 0.0f, { -1.2f, 3.3f, -0.7f }, { 0.14f, 0.45f, 0.14f }, 0.0f);
        } else if (look.shape == Shape::ACACIA) {
            draw(tree, { 0.32f, 2.6f, 0.32f }, 0.1f, { 0.0f, 1.3f, 0.0f }, look.body, 0.0f);
            draw(tree, { 0.22f, 1.0f, 0.22f }, 0.0f, { 0.5f, 2.9f, 0.0f }, look.body, 0.0f);
            draw(tree, { 3.8f, 0.35f, 3.2f }, 0.3f, { 0.4f, 3.5f, 0.0f }, look.accent, 0.0f); // copa plana en sombrilla
            draw(tree, { 2.4f, 0.35f, 2.2f }, 0.9f, { 0.4f, 3.75f, 0.0f }, { look.accent.x * 1.1f, look.accent.y * 1.1f, look.accent.z * 1.1f }, 0.0f);
        } else if (look.shape == Shape::PALM) {
            draw(tree, { 0.35f, 2.9f, 0.35f }, 0.0f, { 0.0f, 1.45f, 0.0f }, look.body, 0.0f);
            draw(tree, { 2.6f, 0.2f, 0.6f }, 0.0f, { 0.0f, 3.0f, 0.0f }, look.accent, 0.0f);
            draw(tree, { 0.6f, 0.2f, 2.6f }, 0.0f, { 0.0f, 3.05f, 0.0f }, look.accent, 0.0f);
            draw(tree, { 2.2f, 0.2f, 0.5f }, 0.785f, { 0.0f, 3.1f, 0.0f }, look.accent, 0.0f);
            draw(tree, { 0.5f, 0.2f, 2.2f }, 0.785f, { 0.0f, 3.15f, 0.0f }, look.accent, 0.0f);
        } else {
            draw(tree, { 0.5f, 1.9f, 0.5f }, 0.0f, { 0.0f, 0.95f, 0.0f }, look.body, 0.0f);
            draw(tree, { 2.3f, 1.5f, 2.3f }, 0.0f, { 0.0f, 2.65f, 0.0f }, look.accent, 0.0f);
            draw(tree, { 1.5f, 1.2f, 1.5f }, 0.785f, { 0.0f, 3.65f, 0.0f }, look.accent, 0.0f);
        }
        // Frutos solo decorativos (no son lo que cae al sacudir el árbol): cocos bajo las hojas de la palmera, plátanos bajo la copa de la jungla
        // y cerezas colgando de los cerezos.
        const auto ball = [&](float r, const XMFLOAT3& at, const XMFLOAT3& color) {
            add(m_sphere, XMMatrixScaling(r, r, r) * XMMatrixTranslation(at.x, at.y, at.z) * tree, { color.x, color.y, color.z, 0.0f });
        };
        const int type = node.typeId();
        if (type == 10) { // palmera: racimo de cocos justo bajo las hojas
            for (int i = 0; i < 5; ++i) {
                const float a = static_cast<float>(i) * 1.2566f + 0.4f;
                ball(0.17f, { std::cos(a) * 0.28f, 2.86f - 0.05f * (i % 2), std::sin(a) * 0.28f }, { 0.36f, 0.24f, 0.12f });
            }
        } else if (type == 29) { // platanera: racimos de plátanos colgando bajo la copa
            for (int i = 0; i < 6; ++i) {
                const float a = static_cast<float>(i) * 1.0472f + 0.3f, rad = 1.0f + 0.35f * (i % 2);
                for (int j = 0; j < 4; ++j) {
                    const float o = (static_cast<float>(j) - 1.5f) * 0.13f;
                    draw(tree, { 0.11f, 0.42f, 0.11f }, a, { std::cos(a) * rad + std::sin(a) * o, 2.9f, std::sin(a) * rad - std::cos(a) * o }, { 0.97f, 0.84f, 0.18f }, 0.0f);
                }
            }
        } else if (type == 11) { // cerezo: cerezas rojas colgando bajo la copa y asomando entre las flores
            for (int i = 0; i < 12; ++i) {
                const float a = static_cast<float>(i) * 0.5236f + 0.2f, rad = 0.8f + 0.4f * (i % 3), y = 1.8f + 0.15f * (i % 2);
                const XMFLOAT3 at = { std::cos(a) * rad, y, std::sin(a) * rad };
                draw(tree, { 0.03f, 0.40f, 0.03f }, 0.0f, { at.x, y + 0.25f, at.z }, { 0.20f, 0.45f, 0.15f }, 0.0f);
                ball(0.15f, { at.x + 0.08f, y - 0.05f, at.z }, { 0.85f, 0.05f, 0.12f });
                ball(0.15f, { at.x - 0.08f, y - 0.10f, at.z }, { 0.85f, 0.05f, 0.12f });
            }
            for (int i = 0; i < 8; ++i) { // sobre la copa, a la vista
                const float a = static_cast<float>(i) * 0.785f + 0.5f;
                ball(0.13f, { std::cos(a) * 1.2f, 2.5f + 0.25f * (i % 3), std::sin(a) * 1.2f }, { 0.85f, 0.05f, 0.12f });
            }
        }
        return;
    }

    if (look.shape == Shape::FLOWER || look.shape == Shape::TULIP || look.shape == Shape::SUNFLOWER) { // una sola flor: tallo, hojas y cabeza que se abre al crecer
        const float k = std::clamp(0.35f + 0.65f * g, 0.0f, 1.0f);
        const float h = look.height * k * (look.shape == Shape::SUNFLOWER ? 0.9f : 0.75f);
        const float bloom = std::clamp((g - 0.25f) / 0.75f, 0.0f, 1.0f);
        const float stem = look.shape == Shape::SUNFLOWER ? 0.09f : 0.045f;
        part({ stem, h, stem }, 0.0f, { 0.0f, h * 0.5f, 0.0f }, look.body, 0.0f);
        part({ stem * 4.0f, 0.03f, stem * 1.6f }, 0.5f, { 0.07f, h * 0.35f, 0.0f }, look.body, 0.0f);   // hojas
        part({ stem * 1.6f, 0.03f, stem * 4.0f }, 0.2f, { -0.06f, h * 0.5f, 0.05f }, look.body, 0.0f);
        if (bloom <= 0.0f) return;
        if (look.shape == Shape::TULIP) { // cáliz cerrado de tres piezas
            part({ 0.13f * bloom, 0.12f * bloom, 0.13f * bloom }, 0.0f, { 0.0f, h + 0.04f, 0.0f }, look.accent, 0.15f);
            part({ 0.17f * bloom, 0.10f * bloom, 0.17f * bloom }, 0.785f, { 0.0f, h + 0.12f, 0.0f }, look.accent, 0.15f);
            part({ 0.08f * bloom, 0.06f * bloom, 0.08f * bloom }, 0.0f, { 0.0f, h + 0.2f, 0.0f }, { look.accent.x * 0.8f, look.accent.y * 0.8f, look.accent.z * 0.8f }, 0.1f);
        } else if (look.shape == Shape::SUNFLOWER) { // plato oscuro rodeado de pétalos amarillos: el girasol mira siempre al este (+x)
            const float r = 0.5f * bloom;
            const XMMATRIX head = XMMatrixTranslation(node.shakeOffset(), 0.0f, 0.0f) * XMMatrixRotationY(-1.5707963f) * XMMatrixTranslation(p.x, p.y, p.z);
            draw(head, { r * 0.55f, r * 0.55f, 0.07f }, 0.0f, { 0.0f, h, 0.0f }, { 0.28f, 0.17f, 0.07f }, 0.0f);
            draw(head, { r * 1.3f, r * 0.22f, 0.04f }, 0.0f, { 0.0f, h, -0.03f }, look.accent, 0.2f);
            draw(head, { r * 0.22f, r * 1.3f, 0.04f }, 0.0f, { 0.0f, h, -0.03f }, look.accent, 0.2f);
            draw(head, { r * 1.0f, r * 0.2f, 0.04f }, 0.0f, { 0.0f, h, -0.035f }, look.accent, 0.2f);
            draw(head, { r * 0.2f, r * 1.0f, 0.04f }, 0.785f, { 0.0f, h, -0.035f }, look.accent, 0.2f);
        } else { // margarita / amapola: pétalos en cruz y centro amarillo
            const float s = 0.30f * bloom;
            part({ s, 0.03f, s * 0.4f }, 0.0f, { 0.0f, h + 0.02f, 0.0f }, look.accent, 0.15f);
            part({ s * 0.4f, 0.03f, s }, 0.0f, { 0.0f, h + 0.025f, 0.0f }, look.accent, 0.15f);
            part({ s * 0.8f, 0.03f, s * 0.35f }, 0.785f, { 0.0f, h + 0.022f, 0.0f }, look.accent, 0.15f);
            part({ s * 0.35f, 0.03f, s * 0.8f }, 0.785f, { 0.0f, h + 0.028f, 0.0f }, look.accent, 0.15f);
            part({ s * 0.38f, 0.05f, s * 0.38f }, 0.0f, { 0.0f, h + 0.045f, 0.0f }, look.shape == Shape::FLOWER && look.accent.x > 0.9f && look.accent.y > 0.9f ? XMFLOAT3{ 0.99f, 0.85f, 0.22f } : XMFLOAT3{ 0.12f, 0.08f, 0.06f }, 0.2f);
        }
        return;
    }

    if (look.shape == Shape::CORAL) { // ramas de coral de colores sobre una base
        const float k = std::clamp(0.3f + 0.7f * g, 0.0f, 1.0f);
        part({ 0.9f * k, 0.25f * k, 0.9f * k }, 0.3f, { 0.0f, 0.12f * k, 0.0f }, look.body, 0.0f);
        static const float AT[][3] = { { 0.0f, 0.0f, 1.0f }, { 0.3f, 0.2f, 0.7f }, { -0.3f, 0.15f, 0.8f }, { 0.1f, -0.3f, 0.6f }, { -0.25f, -0.2f, 0.5f } };
        for (int i = 0; i < 5; ++i) {
            const float h = 0.75f * AT[i][2] * k;
            const XMFLOAT3& c = (i % 2) ? look.accent : look.body;
            part({ 0.16f, h, 0.16f }, 0.0f, { AT[i][0], 0.2f + h * 0.5f, AT[i][1] }, c, 0.1f);
            part({ 0.11f, h * 0.45f, 0.11f }, 0.7f, { AT[i][0] + 0.1f, 0.2f + h * 0.85f, AT[i][1] }, c, 0.1f);
        }
        return;
    }

    if (look.shape == Shape::KELP) { // frondas largas que ondulan con la corriente
        const float k = std::clamp(0.3f + 0.7f * g, 0.0f, 1.0f);
        static const float AT[][2] = { { 0.0f, 0.0f }, { 0.3f, 0.15f }, { -0.25f, 0.2f }, { 0.1f, -0.3f } };
        for (int i = 0; i < 4; ++i) {
            const float h = look.height * k * (0.7f + 0.1f * i);
            constexpr int SEGMENTS = 4;
            for (int j = 0; j < SEGMENTS; ++j) {
                const float t = static_cast<float>(j) / SEGMENTS, sway = 0.18f * t * std::sin(m_clock * 1.3f + i * 1.7f + t * 2.0f);
                part({ 0.09f, h / SEGMENTS, 0.05f }, 0.0f, { AT[i][0] + sway, h * (t + 0.5f / SEGMENTS), AT[i][1] }, (j % 2) ? look.accent : look.body, 0.0f);
            }
        }
        return;
    }

    if (look.shape == Shape::CROP) { // cultivo: crece desde brotes hasta su tamaño; al madurar enseña lo que se recoge
        if (const Plantable* plant = m_stageData ? m_stageData->plantable(node.typeId()) : nullptr; plant && plant->stages > 0) {
            const int stages = plant->stages; // modelo .glb por etapa de crecimiento (assets/models/crops/<nodo>_<etapa>.glb)
            const int stage = (std::min)(stages - 1, static_cast<int>(g * stages));
            if (const RenderModel* model = m_models.get(m_device, "crops/" + std::to_string(node.typeId()) + "_" + std::to_string(stage + 1), false)) {
                const XMFLOAT3 c = model->center();
                addModel(*model, XMMatrixTranslation(-c.x, 0.12f - model->boundsMin.y, -c.z) * base, { 1.0f, 1.0f, 1.0f, 0.0f }, ModelPose()); // sobre el bancal (0,12 de alto)
            }
            return;
        }
        const float k = std::clamp(0.2f + 0.8f * g, 0.0f, 1.0f), ripe = std::clamp((g - 0.7f) / 0.3f, 0.0f, 1.0f);
        if (node.typeId() == 26) { // trigo: espigas que pasan de verde a doradas
            const XMFLOAT3 stalk = { look.body.x + (look.accent.x - look.body.x) * ripe, look.body.y + (look.accent.y - look.body.y) * ripe, look.body.z + (look.accent.z - look.body.z) * ripe };
            for (int i = 0; i < 9; ++i) {
                const float ox = ((i % 3) - 1) * 0.28f + 0.05f * (i % 2), oz = ((i / 3) - 1) * 0.28f - 0.04f * (i % 3), h = look.height * k * (0.85f + 0.15f * ((i * 7) % 3) / 2.0f);
                part({ 0.035f, h, 0.035f }, 0.0f, { ox, h * 0.5f, oz }, stalk, 0.0f);
                if (ripe > 0.0f) part({ 0.07f, 0.2f * ripe, 0.07f }, 0.0f, { ox, h + 0.05f, oz }, look.accent, 0.1f);
            }
            return;
        }
        const bool carrot = node.typeId() == 24 || node.typeId() == 27; // raíces: la hoja arriba y el producto asoma de la tierra
        const int leaves = carrot ? 6 : 5;
        for (int i = 0; i < leaves; ++i) { // hojas en abanico
            const float a = static_cast<float>(i) * 6.2831853f / leaves, h = (carrot ? 0.42f : 0.2f) * k;
            part({ carrot ? 0.04f : 0.2f * k, h, carrot ? 0.04f : 0.14f * k }, a, { std::cos(a) * 0.12f * k, h * 0.5f + 0.03f, std::sin(a) * 0.12f * k }, look.body, 0.0f);
        }
        if (ripe > 0.0f) {
            if (carrot) part({ 0.14f * ripe, 0.1f * ripe, 0.14f * ripe }, 0.0f, { 0.0f, 0.04f, 0.0f }, look.accent, 0.2f); // la zanahoria asoma de la tierra
            else for (int i = 0; i < 4; ++i) {
                const float a = static_cast<float>(i) * 1.5708f + 0.4f, f = 0.11f * ripe;
                part({ f, f * 1.2f, f }, a, { std::cos(a) * 0.22f, 0.08f, std::sin(a) * 0.22f }, look.accent, 0.3f); // fresas rojas entre las hojas
            }
        }
        return;
    }

    if (look.shape == Shape::BUSH) {
        part({ 1.0f, 0.6f, 1.0f }, 0.3f, { 0.0f, 0.3f, 0.0f }, look.body, 0.0f);
        part({ 0.7f, 0.5f, 0.7f }, 0.9f, { 0.15f, 0.65f, -0.1f }, look.body, 0.0f);
        const float fruit = std::clamp((g - 0.35f) / 0.65f, 0.0f, 1.0f); // los frutos van saliendo y creciendo
        if (fruit > 0.0f) {
            const float f = 0.2f * fruit;
            part({ f, f, f }, 0.4f, { 0.45f, 0.45f, 0.2f }, look.accent, 0.3f);
            part({ f, f, f }, 0.2f, { -0.3f, 0.5f, 0.4f }, look.accent, 0.3f);
            part({ f, f, f }, 0.7f, { 0.2f, 0.85f, 0.3f }, look.accent, 0.3f);
            part({ f, f, f }, 0.1f, { -0.4f, 0.35f, -0.3f }, look.accent, 0.3f);
        }
        return;
    }

    if (node.vein()) { // veta incrustada en la pared: pegotes de mineral a ras de roca; al extraerse queda solo el hueco oscuro
        static const float BLOB[][3] = { { -0.32f, 0.22f, 0.2f }, { -0.05f, 0.30f, 0.17f }, { 0.28f, 0.12f, 0.2f }, { -0.18f, -0.05f, 0.24f }, { 0.12f, -0.12f, 0.21f },
                                         { 0.36f, -0.30f, 0.16f }, { -0.38f, -0.28f, 0.18f }, { 0.0f, -0.40f, 0.15f }, { 0.04f, 0.04f, 0.14f } };
        constexpr float SURFACE = 0.18f; // la pared está a esta distancia por delante del centro del nodo
        const bool ready = g >= 1.0f;
        const float rise = ready ? 1.0f : 0.0f;
        for (int i = 0; i < 9; ++i) {
            const float size = BLOB[i][2];
            if (ready) {
                const XMFLOAT3 tint = (i % 3 == 0) ? XMFLOAT3{ look.accent.x * 0.8f, look.accent.y * 0.8f, look.accent.z * 0.8f } : look.accent;
                part({ size, size, 0.07f }, 0.0f, { BLOB[i][0], BLOB[i][1], SURFACE + 0.02f }, tint, 0.45f * rise);
            } else if (i < 6) { // el hueco: manchas más oscuras que la pared
                part({ size * 0.85f, size * 0.85f, 0.04f }, 0.0f, { BLOB[i][0], BLOB[i][1], SURFACE + 0.005f }, { 0.07f, 0.07f, 0.08f }, 0.0f);
            }
        }
        return;
    }

    // Roca: el cuerpo es una roca común (que se regenera entera) o la base de una mena (que regenera sus vetas).
    const float body = ResourceStyle::rockScale(look, g);
    const XMMATRIX rock = XMMatrixScaling(body, body, body) * base;
    draw(rock, { 1.6f, 0.95f, 1.4f }, 0.4f, { 0.0f, 0.475f, 0.0f }, look.body, 0.0f);
    draw(rock, { 0.9f, 0.75f, 0.9f }, 1.1f, { 0.5f, 0.375f, -0.3f }, look.body, 0.0f);
    draw(rock, { 0.7f, 0.6f, 0.7f }, 0.3f, { -0.55f, 0.3f, 0.4f }, look.body, 0.0f);
    if (look.specks && g > 0.05f) {
        const float v = g; // vetas: crecen con el avance
        part({ 0.3f * v, 0.3f * v, 0.3f * v }, 0.6f, { 0.2f, 0.95f, 0.1f }, look.accent, 0.35f);
        part({ 0.28f * v, 0.28f * v, 0.28f * v }, 0.2f, { 0.85f, 0.45f, 0.1f }, look.accent, 0.35f);
        part({ 0.3f * v, 0.3f * v, 0.3f * v }, 0.9f, { -0.15f, 0.5f, 0.7f }, look.accent, 0.35f);
        part({ 0.26f * v, 0.26f * v, 0.26f * v }, 0.4f, { 0.5f, 0.75f, -0.3f }, look.accent, 0.35f);
    }
}

// Objeto suelto: semiesfera blanca que brilla y late. No proyecta sombra.
// Fruto caído: coco (esfera marrón con tres "ojos"), plátano (media luna amarilla) o cereza (pareja roja); gira al rodar.
namespace {
constexpr const char* COCONUT_MODEL = "fruits/coconut"; // assets/models/fruits/coconut.glb
constexpr const char* BANANA_MODEL = "fruits/banana_bunch"; // assets/models/fruits/banana_bunch.glb
}

void Renderer3D::addFruit(const Fruit& fruit) {
    const float k = fruit.scale();
    if (k <= 0.001f) return;
    const XMFLOAT3& p = fruit.body.position;
    const float r = Fruit::RADIUS * k;
    if (fruit.kind() == Fruit::Kind::COCONUT) {
        // assets/models/fruits/coconut.glb: dos nodos, mitad_a y mitad_b (juntos forman el coco entero). Sin archivo queda la esfera marrón.
        const RenderModel* model = m_models.get(m_device, COCONUT_MODEL, false);
        if (model && fruit.half()) { // mitad suelta: tumbada con la parte abierta hacia arriba, girada según el coco
            const int index = model->part(fruit.part() == Fruit::Part::HALF_A ? "mitad_a" : "mitad_b");
            if (index >= 0) {
                const float s = k; // el modelo ya viene a su tamaño: k solo anima aparecer/desaparecer
                const XMMATRIX flip = fruit.part() == Fruit::Part::HALF_B ? XMMatrixRotationX(3.14159265f) : XMMatrixIdentity(); // la tapa se da la vuelta: queda como un cuenco
                add(model->parts[static_cast<size_t>(index)].mesh, XMMatrixScaling(s, s, s) * flip * XMMatrixRotationY(fruit.yaw()) * XMMatrixTranslation(p.x, p.y, p.z),
                    { 1.0f, 1.0f, 1.0f, 0.0f }, true, DrawKind::MODEL, model->texture.Get());
                return;
            }
        }
        if (model && !fruit.half()) {
            const XMFLOAT3 c = model->center();
            const float s = k;
            addModel(*model, XMMatrixTranslation(-c.x, -c.y, -c.z) * XMMatrixScaling(s, s, s) * XMMatrixRotationX(fruit.spin()) * XMMatrixTranslation(p.x, p.y, p.z), { 1.0f, 1.0f, 1.0f, 0.0f }, ModelPose());
            return;
        }
        if (fruit.half()) return;
        const XMMATRIX at = XMMatrixRotationX(fruit.spin()) * XMMatrixTranslation(p.x, p.y, p.z);
        add(m_sphere, XMMatrixScaling(r, r, r) * at, { 0.36f, 0.24f, 0.12f, 0.0f });
        add(m_cube, XMMatrixScaling(r * 0.35f, r * 0.35f, r * 0.2f) * XMMatrixTranslation(0.0f, r * 0.55f, r * 0.8f) * at, { 0.12f, 0.08f, 0.05f, 0.0f }, false);
    } else if (fruit.kind() == Fruit::Kind::CHERRY) { // modelo cherry.glb (a la misma escala que el cerezo); sin archivo, pareja de esferas
        if (const RenderModel* model = m_models.get(m_device, CHERRY_MODEL, false)) {
            const XMFLOAT3 c = model->center();
            const float s = k * CHERRY_FRUIT_SCALE;
            addModel(*model, XMMatrixTranslation(-c.x, -c.y, -c.z) * XMMatrixScaling(s, s, s) * XMMatrixRotationY(fruit.yaw()) * XMMatrixRotationX(fruit.spin()) * XMMatrixTranslation(p.x, p.y, p.z), { 1.0f, 1.0f, 1.0f, 0.0f }, ModelPose());
            return;
        }
        const XMMATRIX at = XMMatrixRotationY(static_cast<float>(fruit.id()) * 1.7f) * XMMatrixTranslation(p.x, p.y - Fruit::RADIUS * 0.3f * k, p.z);
        const float c = r * 0.7f;
        add(m_sphere, XMMatrixScaling(c, c, c) * XMMatrixTranslation(-c * 0.9f, 0.0f, 0.0f) * at, { 0.85f, 0.05f, 0.12f, 0.0f });
        add(m_sphere, XMMatrixScaling(c, c, c) * XMMatrixTranslation(c * 0.9f, 0.0f, c * 0.3f) * at, { 0.85f, 0.05f, 0.12f, 0.0f });
        add(m_cube, XMMatrixScaling(r * 0.1f, r * 1.1f, r * 0.1f) * XMMatrixTranslation(0.0f, c * 1.4f, 0.0f) * at, { 0.20f, 0.45f, 0.15f, 0.0f }, false);
    } else if (fruit.kind() == Fruit::Kind::APPLE) { // modelo apple.glb; sin archivo, esfera roja
        if (const RenderModel* model = m_models.get(m_device, APPLE_MODEL, false)) {
            const XMFLOAT3 c = model->center();
            const float s = k * APPLE_FRUIT_SCALE;
            addModel(*model, XMMatrixTranslation(-c.x, -c.y, -c.z) * XMMatrixScaling(s, s, s) * XMMatrixRotationY(fruit.yaw()) * XMMatrixRotationX(fruit.spin()) * XMMatrixTranslation(p.x, p.y, p.z), { 1.0f, 1.0f, 1.0f, 0.0f }, ModelPose());
            return;
        }
        add(m_sphere, XMMatrixScaling(r, r, r) * XMMatrixTranslation(p.x, p.y, p.z), { 0.82f, 0.10f, 0.12f, 0.0f });
    } else if (const RenderModel* bananas = m_models.get(m_device, BANANA_MODEL, false); bananas && (fruit.piece() || fruit.bunch())) {
        // assets/models/fruits/banana_bunch.glb: nodos corona y platano_1..5. El racimo dibuja solo los plátanos que le quedan; uno suelto es su nodo, tumbado.
        const XMMATRIX spin = XMMatrixScaling(k, k, k) * XMMatrixRotationY(fruit.yaw()) * XMMatrixTranslation(p.x, p.y, p.z);
        if (fruit.piece()) {
            const int index = bananas->part("platano_" + std::to_string(fruit.variant() + 1));
            if (index >= 0) add(bananas->parts[static_cast<size_t>(index)].mesh, spin, { 1.0f, 1.0f, 1.0f, 0.0f }, true, DrawKind::MODEL, bananas->texture.Get());
            return;
        }
        const XMFLOAT3 c = bananas->center();
        const XMMATRIX world = XMMatrixTranslation(-c.x, -c.y, -c.z) * spin;
        for (size_t i = 0; i < bananas->parts.size(); ++i) {
            const std::string& name = bananas->parts[i].name;
            if (name.rfind("platano_", 0) == 0) {
                const int n = std::atoi(name.c_str() + 8) - 1;
                if (n < 0 || n >= Fruit::BUNCH_SIZE || !fruit.hasBanana(n)) continue;
            } else if (name != "corona") continue;
            add(bananas->parts[i].mesh, bananas->partMatrix(static_cast<int>(i), 0.0f) * world, { 1.0f, 1.0f, 1.0f, 0.0f }, true, DrawKind::MODEL, bananas->texture.Get());
        }
    } else {
        const XMMATRIX at = XMMatrixRotationY(static_cast<float>(fruit.id()) * 1.7f) * XMMatrixTranslation(p.x, p.y - Fruit::RADIUS * 0.4f * k, p.z);
        add(m_cube, XMMatrixScaling(r * 0.7f, r * 0.7f, r * 2.2f) * at, { 0.97f, 0.84f, 0.18f, 0.0f });
        add(m_cube, XMMatrixScaling(r * 0.4f, r * 0.4f, r * 0.5f) * XMMatrixTranslation(0.0f, r * 0.1f, r * 1.2f) * at, { 0.35f, 0.25f, 0.10f, 0.0f }, false);
    }
}

// Huellas en la arena: pocos cubos planos por huella, solo las cercanas; se encogen y se hunden al borrarse.
void Renderer3D::addFootprints(const Scene& scene) {
    using Shape = Footprints::Shape;
    const XMFLOAT3& you = scene.player.body.position;
    static const XMFLOAT4 dent = { 0.52f, 0.43f, 0.28f, 0.0f };
    for (const Footprints::Print& print : scene.footprints.prints()) {
        if (!Footprints::alive(print)) continue;
        const float dx = print.x - you.x, dz = print.z - you.z;
        if (dx * dx + dz * dz > 80.0f * 80.0f) continue;
        const float k = Footprints::strength(print);
        if (k <= 0.01f) continue;
        const float s = print.size * (0.7f + 0.3f * k), h = 0.012f;
        const XMMATRIX at = XMMatrixRotationY(print.yaw) * XMMatrixTranslation(print.x, print.y, print.z);
        const auto part = [&](float w, float l, float x, float z, float yaw = 0.0f) {
            add(m_cube, XMMatrixScaling(w, h, l) * XMMatrixRotationY(yaw) * XMMatrixTranslation(x, 0.0f, z) * at, dent, false);
        };
        switch (print.shape) {
            case Shape::BOOT: part(0.16f * s, 0.30f * s, 0.0f, 0.0f); part(0.14f * s, 0.10f * s, 0.0f, -0.22f * s); break;
            case Shape::PAW:  part(0.34f * s, 0.30f * s, 0.0f, -0.05f * s); part(0.10f * s, 0.12f * s, -0.16f * s, 0.20f * s); part(0.10f * s, 0.12f * s, 0.0f, 0.26f * s); part(0.10f * s, 0.12f * s, 0.16f * s, 0.20f * s); break;
            case Shape::BIRD: part(0.07f * s, 0.34f * s, 0.0f, 0.12f * s); part(0.07f * s, 0.30f * s, -0.12f * s, 0.08f * s, 0.6f); part(0.07f * s, 0.30f * s, 0.12f * s, 0.08f * s, -0.6f); part(0.06f * s, 0.14f * s, 0.0f, -0.12f * s); break;
            case Shape::HOOF: part(0.14f * s, 0.30f * s, -0.09f * s, 0.0f); part(0.14f * s, 0.30f * s, 0.09f * s, 0.0f); break;
            case Shape::ROUND: part(0.20f * s, 0.20f * s, 0.0f, 0.0f); break;
        }
    }
}

namespace {
constexpr const char* GROUND_ITEM_MODEL = "ground/item"; // assets/models/ground/item.glb
}

void Renderer3D::addGroundItem(const GroundItem& item) {
    const XMFLOAT3& p = item.body.position;
    const float k = item.scale();
    if (k <= 0.001f) return;

    // Objeto del suelo: el modelo assets/models/ground/item.glb tal cual (ya tiene sus medidas), apoyado en el suelo. Solo si falta el archivo se usa la cúpula.
    if (const RenderModel* bag = m_models.get(m_device, GROUND_ITEM_MODEL, false)) {
        const XMFLOAT3 c = bag->center();
        addModel(*bag, XMMatrixTranslation(-c.x, -bag->boundsMin.y, -c.z) * XMMatrixScaling(k, k, k) * XMMatrixRotationY(p.x * 3.1f) * XMMatrixTranslation(p.x, p.y, p.z), { 1.0f, 1.0f, 1.0f, 0.0f }, ModelPose());
        return;
    }
    const float r = GroundItem::RADIUS * k;
    add(m_dome, XMMatrixScaling(r, r, r) * XMMatrixTranslation(p.x, p.y, p.z), { 1.0f, 1.0f, 1.0f, item.glow() }, false);
}

// Máquina de investigación: cuerpo metálico con una pantalla que brilla, un panel y una antena.
// Profesor Oak: bata blanca, pantalón oscuro y pelo canoso; se vuelve hacia el jugador.
void Renderer3D::addProfessor(const Scene& scene) {
    const XMFLOAT3& p = Professor::POSITION;
    const XMFLOAT3& you = scene.player.body.position;
    const XMMATRIX place = XMMatrixRotationY(Professor::yawToward(you.x, you.z)) * XMMatrixTranslation(p.x, p.y, p.z);
    const auto part = [&](const XMFLOAT3& size, const XMFLOAT3& at, const XMFLOAT3& color) {
        add(m_cube, XMMatrixScaling(size.x, size.y, size.z) * XMMatrixTranslation(at.x, at.y, at.z) * place, { color.x, color.y, color.z, 0.0f });
    };
    const XMFLOAT3 coat = { 0.93f, 0.93f, 0.95f }, skin = { 0.93f, 0.76f, 0.60f }, hair = { 0.62f, 0.60f, 0.58f }, pants = { 0.30f, 0.27f, 0.24f }, shirt = { 0.40f, 0.30f, 0.55f };
    part({ 0.17f, 0.80f, 0.20f }, { 0.12f, 0.40f, 0.0f }, pants);                  // piernas
    part({ 0.17f, 0.80f, 0.20f }, { -0.12f, 0.40f, 0.0f }, pants);
    part({ 0.52f, 0.70f, 0.30f }, { 0.0f, 1.15f, 0.0f }, coat);                    // bata
    part({ 0.20f, 0.60f, 0.05f }, { 0.0f, 1.20f, 0.16f }, shirt);                  // camisa bajo la bata
    part({ 0.14f, 0.62f, 0.16f }, { 0.34f, 1.12f, 0.0f }, coat);                   // brazos
    part({ 0.14f, 0.62f, 0.16f }, { -0.34f, 1.12f, 0.0f }, coat);
    part({ 0.30f, 0.30f, 0.30f }, { 0.0f, 1.65f, 0.0f }, skin);                    // cabeza
    part({ 0.33f, 0.12f, 0.33f }, { 0.0f, 1.83f, -0.02f }, hair);                  // pelo
}

// Un personaje de cubos (como el profesor): piernas, chaqueta del color dado, cabeza y gorra. 'yaw' = hacia dónde mira. 'phase' = fase del paso (rad), 'walking' 0..1 = cuánto
// se mueve (piernas y brazos oscilan en sentidos contrarios y el cuerpo sube y baja un poco), 'reach' 0..1 = brazo derecho extendido al frente (coger algo).
void Renderer3D::addPerson(const XMFLOAT3& p, float yaw, const XMFLOAT3& outfit, float phase, float walking, float reach) {
    const float swing = std::sin(phase) * 0.7f * walking, bob = std::abs(std::cos(phase)) * 0.04f * walking;
    const XMMATRIX place = XMMatrixRotationY(yaw) * XMMatrixTranslation(p.x, p.y + bob, p.z);
    const auto part = [&](const XMFLOAT3& size, const XMFLOAT3& at, const XMFLOAT3& color) {
        add(m_cube, XMMatrixScaling(size.x, size.y, size.z) * XMMatrixTranslation(at.x, at.y, at.z) * place, { color.x, color.y, color.z, 0.0f });
    };
    // extremidad que gira desde su extremo superior (cadera u hombro)
    const auto limb = [&](const XMFLOAT3& size, const XMFLOAT3& at, const XMFLOAT3& color, float angle) {
        add(m_cube, XMMatrixScaling(size.x, size.y, size.z) * XMMatrixTranslation(0.0f, -size.y * 0.5f, 0.0f) * XMMatrixRotationX(angle) * XMMatrixTranslation(at.x, at.y + size.y * 0.5f, at.z) * place, { color.x, color.y, color.z, 0.0f });
    };
    const XMFLOAT3 skin = { 0.93f, 0.76f, 0.60f }, pants = { 0.22f, 0.24f, 0.32f }, hat = { outfit.x * 0.7f, outfit.y * 0.7f, outfit.z * 0.7f };
    limb({ 0.17f, 0.80f, 0.20f }, { 0.12f, 0.40f, 0.0f }, pants, swing);
    limb({ 0.17f, 0.80f, 0.20f }, { -0.12f, 0.40f, 0.0f }, pants, -swing);
    part({ 0.50f, 0.66f, 0.28f }, { 0.0f, 1.13f, 0.0f }, outfit);          // chaqueta
    limb({ 0.14f, 0.60f, 0.16f }, { 0.33f, 1.10f, 0.0f }, outfit, -swing - reach * 1.4f); // brazos
    limb({ 0.14f, 0.60f, 0.16f }, { -0.33f, 1.10f, 0.0f }, outfit, swing);
    part({ 0.30f, 0.30f, 0.30f }, { 0.0f, 1.63f, 0.0f }, skin);             // cabeza
    part({ 0.34f, 0.12f, 0.34f }, { 0.0f, 1.82f, 0.0f }, hat);              // gorra
    part({ 0.34f, 0.05f, 0.16f }, { 0.0f, 1.76f, 0.22f }, hat);             // visera
}

// Entrenadores de prueba: siempre mirando al jugador.
void Renderer3D::addTrainers(const Scene& scene) {
    const XMFLOAT3& you = scene.player.body.position;
    for (const Trainer& trainer : scene.trainers) addPerson(trainer.body.position, trainer.yawToward(you.x, you.z), trainer.outfit);
}

// Máquina de iniciales del punto de partida: plataforma redonda con una cúpula de cristal y una starterball (modelo real) por cada inicial que queda, apoyada en su
// peana sin tocar a las demás. Las de reserva suben desde un compartimento secreto del centro. Más los entrenadores que van llegando a coger la suya.
void Renderer3D::addStarterMachine(const Scene& scene) {
    const StarterMachine& machine = scene.starterMachine;
    if (!machine.open && machine.balls.empty()) return;
    const XMFLOAT3& p = StarterMachine::POSITION;
    const XMMATRIX place = XMMatrixTranslation(p.x, p.y, p.z); // la máquina es redonda y no gira hacia nadie
    const float deckR = machine.deckRadius(), domeR = machine.domeRadius(), deck = StarterMachine::DECK_HEIGHT;
    const auto cylinder = [&](float radius, float y0, float height, const XMFLOAT4& color) { add(m_cylinder, XMMatrixScaling(radius, height, radius) * XMMatrixTranslation(0.0f, y0, 0.0f) * place, color); };
    const auto box = [&](const XMFLOAT3& size, const XMFLOAT3& at, const XMFLOAT4& color) { add(m_cube, XMMatrixScaling(size.x, size.y, size.z) * XMMatrixTranslation(at.x, at.y, at.z) * place, color); };
    const XMFLOAT4 dark = { 0.20f, 0.22f, 0.28f, 0.0f }, steel = { 0.78f, 0.80f, 0.85f, 0.0f }, trim = { 0.90f, 0.20f, 0.18f, 0.0f };
    const float hatch = machine.hatchRadius();
    // El cuerpo, la franja y la plataforma son tubos con el agujero de la compuerta de verdad: lo que sale del compartimento sube por dentro, no atraviesa la chapa.
    const auto tube = [&](float radius, float y0, float height, const XMFLOAT4& color) { add(ring(hatch / radius), XMMatrixScaling(radius, height, radius) * XMMatrixTranslation(0.0f, y0, 0.0f) * place, color); };
    cylinder(deckR + 0.25f, 0.0f, 0.22f, dark);                       // zócalo (también es el fondo del compartimento)
    tube(deckR, 0.22f, deck - 0.22f - 0.10f, steel);                  // cuerpo
    tube(deckR + 0.06f, deck - 0.30f, 0.07f, trim);                   // franja roja
    tube(deckR + 0.04f, deck - 0.10f, 0.10f, dark);                   // plataforma
    // pantallas en el cuerpo
    for (int i = 0; i < 4; ++i) {
        const float a = XM_PIDIV2 * static_cast<float>(i) + XM_PIDIV4;
        add(m_cube, XMMatrixScaling(0.7f, 0.22f, 0.05f) * XMMatrixRotationY(a) * XMMatrixTranslation(std::sin(a) * (deckR + 0.01f), 0.62f, std::cos(a) * (deckR + 0.01f)) * place, { 0.35f, 0.75f, 1.0f, 1.0f });
    }

    // compartimento secreto del centro: compuerta circular con una tapa en forma de iris que se cierra sobre sí misma al abrirse y deja ver el hueco
    const float opening = machine.refilled ? (std::min)(1.0f, machine.emerge * 3.0f) : 0.0f; // se abre en el primer tercio; luego suben las pokéballs
    add(ring(hatch / (hatch + 0.035f)), XMMatrixScaling(hatch + 0.035f, 0.008f, hatch + 0.035f) * XMMatrixTranslation(0.0f, deck + 0.0f, 0.0f) * place, { 0.95f, 0.78f, 0.22f, 0.5f }); // aro dorado: sobresale 8 mm de la plataforma (sin z-fighting)
    if (opening < 0.995f) {   // la tapa va al ras de la plataforma y se encoge hacia el centro al abrirse
        const float lid = hatch * (1.0f - opening);
        cylinder(lid, deck - 0.04f, 0.05f, { 0.55f, 0.58f, 0.64f, 0.0f });                // la tapa queda 1 cm por encima de la plataforma
        cylinder(lid * 0.45f, deck + 0.010f, 0.006f, { 0.95f, 0.78f, 0.22f, 0.0f });      // sello dorado en el centro de la tapa (sobre ella, no coplanar)
    }

    // starterballs: cada una sobre su peana, en su hueco (la disposición garantiza que no se tocan)
    static_assert(StarterMachine::BALL_RADIUS == Pokeball::RADIUS, "la starterball se dibuja a su tamaño nativo");
    for (const int id : machine.shown()) {
        const XMFLOAT2 slot = machine.slotOf(id);
        const bool reserve = machine.refilled;
        const float rise = reserve ? (std::max)(0.0f, (machine.emerge - 0.33f) / 0.67f) : 1.0f; // sube cuando el compartimento ya está abierto
        const float baseY = deck + 0.05f, hidden = deck - 0.45f; // la peana de reserva empieza escondida bajo la plataforma y sube hasta quedar a la altura de las demás
        const float pedestalTop = reserve ? hidden + (baseY - hidden) * rise : baseY;
        const float y = pedestalTop + StarterMachine::BALL_RADIUS;
        const XMFLOAT4 padColor = { 0.30f, 0.32f, 0.38f, 0.0f };
        if (!reserve) add(m_cylinder, XMMatrixScaling(StarterMachine::BALL_RADIUS * 1.15f, 0.05f, StarterMachine::BALL_RADIUS * 1.15f) * XMMatrixTranslation(slot.x, deck + 0.0f, slot.y) * place, padColor);
        else {   // columna de soporte: sube desde el compartimento empujando la starterball; su tapa es igual que las peanas de las otras
            const float bottom = deck - 1.05f, capHeight = 0.05f; // la base queda hundida en el zócalo (nunca coplanar con su suelo)
            add(m_cylinder, XMMatrixScaling(StarterMachine::BALL_RADIUS * 0.85f, (std::max)(0.01f, pedestalTop - capHeight - bottom + 0.01f), StarterMachine::BALL_RADIUS * 0.85f) * XMMatrixTranslation(slot.x, bottom, slot.y) * place, { 0.78f, 0.80f, 0.85f, 0.0f });
            add(m_cylinder, XMMatrixScaling(StarterMachine::BALL_RADIUS * 1.0f, 0.03f, StarterMachine::BALL_RADIUS * 1.0f) * XMMatrixTranslation(slot.x, pedestalTop - capHeight - 0.02f, slot.y) * place, { 0.90f, 0.20f, 0.18f, 0.0f }); // anillo rojo como la franja de la máquina
            add(m_cylinder, XMMatrixScaling(StarterMachine::BALL_RADIUS * 1.15f, capHeight, StarterMachine::BALL_RADIUS * 1.15f) * XMMatrixTranslation(slot.x, pedestalTop - capHeight, slot.y) * place, padColor);
        }
        addBall(4, { p.x + slot.x, p.y + y, p.z + slot.y }, (std::abs(slot.x) + std::abs(slot.y) > 0.01f ? std::atan2(slot.x, slot.y) : 0.0f), 0.0f, 0.0f, 0.0f, 1.0f, 0.0f);
    }

    // cúpula de cristal: solo cristal (brillo aditivo, deja ver lo de dentro)
    add(m_dome, XMMatrixScaling(domeR, domeR * 0.75f, domeR) * XMMatrixTranslation(0.0f, deck + 0.02f, 0.0f) * place, { 0.55f, 0.85f, 1.0f, 0.22f }, false, DrawKind::GLOW);

    for (const StarterMachine::Visitor& v : machine.visitors) {
        addPerson(v.pos, v.yaw, v.outfit, v.phase, v.walking(), v.reach);
        if (v.pet >= 0 && v.petOut) addCreature({ v.petPos.x, v.petPos.y + Companion::SIZE * 0.5f + 0.04f * std::abs(std::sin(v.petPhase)), v.petPos.z }, Companion::SIZE, v.petYaw, v.pet, false);
    }
}

// Combate por turnos: los dos pokémon frente a frente (con la embestida del que ataca, el temblor del que recibe y el destello del golpe).
void Renderer3D::addBattle(const Scene& scene) {
    CRASH_SCOPE();
    const Battle& battle = *scene.battle;
    const float size = Companion::SIZE * 1.15f;
    const Scene::BattleFx& animFx = scene.battleFx;
    const Battle::Message* current = battle.hasMessage() ? &battle.front() : nullptr;
    for (int slot = 0; slot < Battle::SLOTS; ++slot) {
        const bool exists = current ? current->speciesId[slot] >= 0 : battle.occupied(slot);
        if (!exists) continue;
        const int hp = current ? current->hp[slot] : battle.fighter(slot).hp;
        const int species = current ? current->speciesId[slot] : battle.fighter(slot).speciesId;
        const bool shiny = current ? current->shiny[slot] : battle.fighter(slot).shiny;
        const bool onField = current ? current->onField[slot] : true;
        const int anim = current && current->animSide == slot ? current->animKind : 0;
        const float t = animFx.time;
        const XMFLOAT3 spot = scene.battleSpot(slot), off = scene.battleOffset(slot);
        const BallTransfer* transfer = scene.battleBall(slot);
        float scale = 1.0f, sink = 0.0f;
        XMFLOAT3 center = { spot.x + off.x, spot.y + size * 0.5f, spot.z + off.z };
        if (transfer && transfer->active()) { // sale de su pokéball o vuelve a ella: las mismas que usa el acompañante (BallTransfer)
            scale = transfer->emerge();
            center = transfer->creatureCenter(center);
            addTransfer(*transfer, center, size * (std::max)(scale, 0.3f));
            if (scale <= 0.01f) continue;
        } else if (!onField) continue;
        else if (hp <= 0) { // debilitado: se hunde y se desvanece (si la animación ya acabó, no se dibuja)
            if (anim != 3) continue;
            const float k = (std::min)(t / 0.8f, 1.0f);
            scale = 1.0f - k;
            sink = k * size * 0.5f;
            add(m_sphere, XMMatrixScaling(size, size, size) * XMMatrixTranslation(spot.x, spot.y + size * 0.5f, spot.z), { 1.0f, 0.2f, 0.2f, 0.5f * (1.0f - k) }, false, DrawKind::GLOW);
        }
        if (scale <= 0.01f) continue;
        const float yaw = scene.battleYaw() + (Battle::sideOf(slot) == 0 ? 0.0f : 3.14159265f);
        addCreature({ center.x, center.y - size * 0.5f * (1.0f - scale) - sink, center.z }, size * scale, yaw, species, shiny);
    }
    const Scene::BattleFx& fx = scene.battleFx;
    if (fx.attacker >= 0 && fx.target >= 0 && fx.hit && fx.time > 0.2f && fx.time < 0.6f) {
        const int defender = fx.target;
        int r = 255, g = 255, b = 255;
        if (battle.hasMessage() && battle.front().moveType >= 0) PokemonStyle::typeRgb(battle.front().moveType, r, g, b);
        const float t = (fx.time - 0.2f) / 0.4f, k = size * (0.6f + 1.4f * t), fade = 1.0f - t;
        const XMFLOAT3 at = scene.battleSpot(defender);
        add(m_sphere, XMMatrixScaling(k, k, k) * XMMatrixTranslation(at.x, at.y + size * 0.5f, at.z), { r / 255.0f, g / 255.0f, b / 255.0f, 1.0f * fade }, false, DrawKind::GLOW);
    }

    // Subida/bajada de estadísticas y habilidades: aros luminosos que suben (verde) o bajan (rojo) alrededor del pokémon; la habilidad es un destello dorado.
    if (battle.hasMessage() && battle.front().fxKind != 0 && battle.front().fxSide >= 0 && fx.time < 1.3f) {
        const Battle::Message& m = battle.front();
        const XMFLOAT3 at = scene.battleSpot(m.fxSide);
        const float t = fx.time / 1.3f;
        if (m.fxKind == 3) {
            const float k = size * (0.5f + 1.2f * t);
            add(m_sphere, XMMatrixScaling(k, k, k) * XMMatrixTranslation(at.x, at.y + size * 0.5f, at.z), { 1.0f, 0.85f, 0.3f, 0.7f * (1.0f - t) }, false, DrawKind::GLOW);
        } else {
            const bool up = m.fxKind == 1;
            const int rings = (std::min)(3, 1 + std::abs(m.fxAmount));
            for (int i = 0; i < rings; ++i) {
                const float phase = std::fmod(t * 1.6f + static_cast<float>(i) / static_cast<float>(rings), 1.0f);
                const float y = up ? phase * size * 1.5f : (1.0f - phase) * size * 1.5f;
                const float k = size * 0.75f;
                add(m_sphere, XMMatrixScaling(k, k * 0.07f, k) * XMMatrixTranslation(at.x, at.y + y, at.z),
                    up ? XMFLOAT4{ 0.25f, 1.0f, 0.4f, 0.85f * (1.0f - phase) } : XMFLOAT4{ 1.0f, 0.25f, 0.25f, 0.85f * phase }, false, DrawKind::GLOW);
            }
        }
    }
}

// Zona de combate por turnos: un disco circular en el suelo (sin más marcas).
void Renderer3D::addArena(const Scene& scene) {
    const XMFLOAT3 c = scene.arenaCenter();
    constexpr float R = Scene::ARENA_RADIUS;
    add(m_sphere, XMMatrixScaling(R, 0.06f, R) * XMMatrixTranslation(c.x, c.y, c.z), { 0.58f, 0.62f, 0.68f, 0.0f }, false);
}

// Estatua de los legendarios: pedestal de piedra con una figura alada de piedra y una gema que brilla (más fuerte mientras hay un legendario invocado).
void Renderer3D::addStatue(const Scene& scene) {
    const XMFLOAT3 p = LegendFight::STATUE;
    const float h = LegendFight::STATUE_HALF;
    const float glow = scene.legend.active ? 0.9f : 0.35f + 0.15f * std::sin(m_clock * 2.0f);
    const auto part = [&](const XMFLOAT3& size, const XMFLOAT3& at, const XMFLOAT3& color, float shine) {
        add(m_cube, XMMatrixScaling(size.x, size.y, size.z) * XMMatrixTranslation(p.x + at.x, p.y + at.y, p.z + at.z), { color.x, color.y, color.z, shine }, true);
    };
    // Estatua fija: assets/models/world/statue.glb (pedestal, cuerpo, alas y cabeza); sin archivo se arma con cubos.
    if (const RenderModel* baked = m_models.get(m_device, "world/statue", false)) addModel(*baked, XMMatrixTranslation(p.x, p.y, p.z), { 1.0f, 1.0f, 1.0f, 0.0f }, ModelPose());
    else {
    part({ h * 2.0f, 0.35f, h * 2.0f }, { 0.0f, 0.175f, 0.0f }, { 0.46f, 0.47f, 0.52f }, 0.0f);          // base
    part({ h * 1.5f, 0.9f, h * 1.5f }, { 0.0f, 0.8f, 0.0f }, { 0.55f, 0.56f, 0.60f }, 0.0f);             // pedestal
    part({ 0.7f, 1.1f, 0.5f }, { 0.0f, 1.8f, 0.0f }, { 0.62f, 0.63f, 0.68f }, 0.0f);                     // cuerpo
    part({ 2.3f, 0.18f, 0.25f }, { 0.0f, 2.15f, -0.05f }, { 0.58f, 0.59f, 0.64f }, 0.0f);                // alas
    part({ 0.5f, 0.5f, 0.5f }, { 0.0f, 2.65f, 0.0f }, { 0.64f, 0.65f, 0.70f }, 0.0f);                    // cabeza
    }
    add(m_star, XMMatrixScaling(0.45f, 0.45f, 0.45f) * XMMatrixRotationY(m_clock * 1.4f) * XMMatrixTranslation(p.x, p.y + 3.5f + 0.1f * std::sin(m_clock * 2.0f), p.z), { 1.0f, 0.88f, 0.4f, 1.0f }, false, DrawKind::GLOW);
    add(m_sphere, XMMatrixScaling(0.22f, 0.22f, 0.22f) * XMMatrixTranslation(p.x, p.y + 1.85f, p.z + 0.27f), { 0.4f, 0.9f, 1.0f, glow }, false, DrawKind::GLOW); // gema del pecho
}

// Incubadora de huevos del inicio: una base con una pantalla de progreso y una cúpula de cristal con un hueco para cada huevo. Cada huevo se dibuja con el color de su
// rareza, brilla más cuanto más cerca de eclosionar y se agita al final.
void Renderer3D::addIncubator(const Scene& scene) {
    const EggIncubator& inc = scene.incubator;
    if (!inc.built) return;
    const XMFLOAT3& p = inc.position;
    const XMMATRIX place = XMMatrixRotationY(inc.yaw) * XMMatrixTranslation(p.x, p.y, p.z);
    const float W = EggIncubator::HALF;
    const auto part = [&](const XMFLOAT3& size, const XMFLOAT3& at, const XMFLOAT3& color, float glow) {
        add(m_cube, XMMatrixScaling(size.x, size.y, size.z) * XMMatrixTranslation(at.x, at.y, at.z) * place, { color.x, color.y, color.z, glow });
    };
    // Carcasa fija: assets/models/world/incubator.glb; los huecos, pantallas, huevos y la cúpula siguen siendo dinámicos.
    if (const RenderModel* baked = m_models.get(m_device, "world/incubator", false)) addModel(*baked, place, { 1.0f, 1.0f, 1.0f, 0.0f }, ModelPose());
    else {
    part({ W * 2.0f, 0.3f, W * 2.0f }, { 0.0f, 0.15f, 0.0f }, { 0.22f, 0.24f, 0.30f }, 0.0f);                 // zócalo
    part({ W * 1.8f, 0.5f, W * 1.8f }, { 0.0f, 0.55f, 0.0f }, { 0.74f, 0.76f, 0.82f }, 0.0f);                // cuerpo
    part({ W * 1.84f, 0.06f, W * 1.84f }, { 0.0f, 0.83f, 0.0f }, { 0.90f, 0.20f, 0.18f }, 0.0f);             // franja roja
    part({ W * 1.5f, 0.05f, W * 1.5f }, { 0.0f, 0.88f, 0.0f }, { 0.16f, 0.18f, 0.24f }, 0.0f);               // bandeja
    }
    static const XMFLOAT3 RARITY[8] = { { 0.7f, 0.7f, 0.7f }, { 0.78f, 0.86f, 0.72f }, { 0.45f, 0.80f, 0.45f }, { 0.35f, 0.62f, 0.95f }, { 0.70f, 0.42f, 0.92f }, { 0.95f, 0.78f, 0.25f }, { 0.95f, 0.42f, 0.30f }, { 1.0f, 0.2f, 0.2f } };
    for (int i = 0; i < EggIncubator::SLOTS; ++i) {
        const EggIncubator::Slot& slot = inc.slots[static_cast<size_t>(i)];
        const float x = (static_cast<float>(i) - 1.0f) * 0.62f * W;
        const XMFLOAT3 c = RARITY[(std::clamp)(slot.rarity, 0, 7)];
        // pantalla del frente: una barra por hueco que se llena con el progreso
        part({ 0.5f * W, 0.07f, 0.03f }, { x, 0.5f, W * 0.9f + 0.01f }, { 0.05f, 0.07f, 0.10f }, 0.0f);
        if (!slot.busy()) { // hueco libre: un cojín tenue
            add(m_cylinder, XMMatrixScaling(0.2f, 0.03f, 0.2f) * XMMatrixTranslation(x, 0.92f, 0.0f) * place, { 0.3f, 0.35f, 0.42f, 0.0f });
            continue;
        }
        const float k = slot.progress();
        part({ 0.5f * W * k, 0.07f, 0.04f }, { x - 0.25f * W * (1.0f - k), 0.5f, W * 0.9f + 0.015f }, { c.x, c.y, c.z }, 0.9f);
        const float shake = k > 0.7f ? std::sin(m_clock * 22.0f + static_cast<float>(i)) * 0.18f * (k - 0.7f) / 0.3f : 0.0f;
        const float glow = 0.15f + 0.6f * k;
        add(m_sphere, XMMatrixScaling(0.21f, 0.29f, 0.21f) * XMMatrixRotationZ(shake) * XMMatrixTranslation(x, 1.2f, 0.0f) * place, { c.x, c.y, c.z, glow });
        add(m_sphere, XMMatrixScaling(0.07f, 0.07f, 0.07f) * XMMatrixTranslation(x + 0.07f, 1.26f, 0.19f) * place, { c.x * 0.6f, c.y * 0.6f, c.z * 0.6f, 0.0f }); // mancha del huevo
        add(m_cylinder, XMMatrixScaling(0.22f, 0.03f, 0.22f) * XMMatrixTranslation(x, 0.93f, 0.0f) * place, { c.x, c.y, c.z, 0.5f + 0.5f * k }, false, DrawKind::GLOW); // halo bajo el huevo
    }
    add(m_dome, XMMatrixScaling(W * 1.55f, 0.85f, W * 1.55f) * XMMatrixTranslation(0.0f, 0.9f, 0.0f) * place, { 0.55f, 0.85f, 1.0f, 0.18f }, false, DrawKind::GLOW); // cúpula de cristal
}

// Zonas de ataque del legendario: avisan en el suelo (contorno tenue y relleno que crece) hasta que golpean.
void Renderer3D::addLegendZones(const Scene& scene) {
    if (!scene.legend.active) return;
    for (const LegendFight::Zone& zone : scene.legend.zones) {
        const float k = zone.progress();
        const float pulse = 0.75f + 0.25f * std::sin(m_clock * 18.0f * (0.4f + k));
        const float gy = scene.world.surfaceHeight(zone.center.x, zone.center.y) + 0.07f;
        if (zone.shape != LegendFight::Zone::Shape::BEAM) {
            const XMFLOAT3 c = zone.shape == LegendFight::Zone::Shape::NOVA ? XMFLOAT3{ 1.0f, 0.55f, 0.12f } : XMFLOAT3{ 1.0f, 0.2f, 0.14f };
            add(m_cylinder, XMMatrixScaling(zone.radius, 0.05f, zone.radius) * XMMatrixTranslation(zone.center.x, gy, zone.center.y), { c.x, c.y, c.z, 0.22f * pulse }, false, DrawKind::GLOW);
            const float r = zone.radius * k;
            add(m_cylinder, XMMatrixScaling(r, 0.06f, r) * XMMatrixTranslation(zone.center.x, gy + 0.02f, zone.center.y), { c.x, c.y, c.z, 0.55f * pulse }, false, DrawKind::GLOW);
        } else {
            const float yaw = std::atan2(zone.dir.x, zone.dir.y);
            const auto strip = [&](float width, float length, float alpha) {
                add(m_cube, XMMatrixScaling(width * 2.0f, 0.05f, length) * XMMatrixRotationY(yaw) *
                    XMMatrixTranslation(zone.center.x + zone.dir.x * length * 0.5f, gy, zone.center.y + zone.dir.y * length * 0.5f), { 1.0f, 0.25f, 0.15f, alpha * pulse }, false, DrawKind::GLOW);
            };
            strip(zone.radius, zone.length, 0.2f);
            strip(zone.radius * k, zone.length, 0.5f);
        }
    }
}

void Renderer3D::addMachine(const ResearchMachine& machine) {
    const XMMATRIX place = XMMatrixRotationY(machine.yaw) * XMMatrixTranslation(machine.position.x, machine.position.y, machine.position.z);
    const auto part = [&](const XMFLOAT3& size, const XMFLOAT3& at, const XMFLOAT3& color, float glow) {
        add(m_cube, XMMatrixScaling(size.x, size.y, size.z) * XMMatrixTranslation(at.x, at.y, at.z) * place, { color.x, color.y, color.z, glow });
    };
    constexpr float W = ResearchMachine::WIDTH, D = ResearchMachine::DEPTH, H = ResearchMachine::HEIGHT;
    // Carcasa fija: assets/models/world/research_machine.glb (cuerpo, cabezal y antena); pantalla y franja siguen brillando aparte.
    const RenderModel* baked = m_models.get(m_device, "world/research_machine", false);
    if (baked) addModel(*baked, place, { 1.0f, 1.0f, 1.0f, 0.0f }, ModelPose());
    else {
    part({ W, H * 0.62f, D }, { 0.0f, H * 0.31f, 0.0f }, { 0.34f, 0.38f, 0.46f }, 0.0f);                 // cuerpo
    part({ W * 0.9f, H * 0.34f, D * 0.8f }, { 0.0f, H * 0.62f + H * 0.17f, -D * 0.05f }, { 0.26f, 0.29f, 0.36f }, 0.0f); // cabezal
    part({ 0.08f, 0.5f, 0.08f }, { W * 0.3f, H + 0.25f, 0.0f }, { 0.7f, 0.7f, 0.75f }, 0.0f);            // antena
    }
    part({ W * 0.7f, H * 0.2f, 0.06f }, { 0.0f, H * 0.8f, D * 0.36f }, { 0.35f, 0.85f, 0.95f }, 0.9f);   // pantalla
    part({ W * 0.6f, 0.08f, 0.06f }, { 0.0f, H * 0.45f, D * 0.5f }, { 0.95f, 0.78f, 0.22f }, 0.5f);      // franja de luz
}

// Portal: dos pilares y un dintel sobre una base, con un velo de luz que gira dentro (el color lo da el destino).
void Renderer3D::addPortal(const Portal& portal, const XMFLOAT3& accent) {
    const XMMATRIX place = XMMatrixRotationY(portal.yaw) * XMMatrixTranslation(portal.body.position.x, portal.body.position.y, portal.body.position.z);
    const auto part = [&](const XMFLOAT3& size, const XMFLOAT3& at, const XMFLOAT3& color, float glow, float yaw = 0.0f) {
        add(m_cube, XMMatrixScaling(size.x, size.y, size.z) * XMMatrixRotationY(yaw) * XMMatrixTranslation(at.x, at.y, at.z) * place, { color.x, color.y, color.z, glow });
    };
    constexpr float W = Portal::WIDTH, H = Portal::HEIGHT;
    const XMFLOAT3 stone = { 0.30f, 0.32f, 0.40f };
    // Marco fijo: assets/models/world/portal.glb (base, pilares y dintel); runas y velo de luz se dibujan aparte.
    if (const RenderModel* baked = m_models.get(m_device, "world/portal", false)) addModel(*baked, place, { 1.0f, 1.0f, 1.0f, 0.0f }, ModelPose());
    else {
    part({ W, 0.16f, W }, { 0.0f, 0.08f, 0.0f }, { 0.22f, 0.24f, 0.30f }, 0.0f);              // base
    part({ 0.28f, H, 0.28f }, { -W * 0.5f + 0.14f, H * 0.5f, 0.0f }, stone, 0.0f);            // pilares
    part({ 0.28f, H, 0.28f }, { W * 0.5f - 0.14f, H * 0.5f, 0.0f }, stone, 0.0f);
    part({ W, 0.28f, 0.28f }, { 0.0f, H - 0.14f, 0.0f }, stone, 0.0f);                         // dintel
    }
    part({ 0.12f, 0.12f, 0.30f }, { -W * 0.5f + 0.14f, H * 0.6f, 0.0f }, accent, 0.9f);       // runas
    part({ 0.12f, 0.12f, 0.30f }, { W * 0.5f - 0.14f, H * 0.4f, 0.0f }, accent, 0.9f);
    const float pulse = 0.75f + 0.25f * std::sin(m_clock * 3.0f);
    part({ W - 0.56f, H - 0.44f, 0.05f }, { 0.0f, 0.16f + (H - 0.44f) * 0.5f, 0.0f }, { accent.x * pulse, accent.y * pulse, accent.z * pulse }, 1.0f); // velo de luz
    for (int i = 0; i < 4; ++i) { // chispas que suben por el velo
        const float t = std::fmod(m_clock * 0.4f + i * 0.25f, 1.0f), a = m_clock * 1.7f + i * 1.6f;
        const float size = 0.10f * (1.0f - t);
        add(m_star, XMMatrixScaling(size, size, size) * XMMatrixRotationY(m_clock * 2.0f + i) * XMMatrixTranslation(std::cos(a) * (W * 0.3f), 0.3f + t * (H - 0.6f), 0.0f) * place,
            { accent.x * 0.5f + 0.5f, accent.y * 0.5f + 0.5f, accent.z * 0.5f + 0.5f, 1.0f }, false);
    }
}

// Tubo hueco: radio exterior 1, altura 1 (se escala al dibujar), con tapa, base, pared exterior y pared interior. Sirve para agujeros redondos de verdad.
Renderer3D::Mesh Renderer3D::createRing(ID3D11Device* device, float innerRatio) {
    constexpr int SEGMENTS = 48;
    constexpr float PI = 3.14159265f;
    std::vector<Vertex> vertices;
    std::vector<uint16_t> indices;
    const XMFLOAT4 color = { 1.0f, 1.0f, 1.0f, 1.0f };
    const auto point = [&](float radius, float y, float angle, const XMFLOAT3& normal) {
        vertices.push_back({ { std::cos(angle) * radius, y, std::sin(angle) * radius }, normal, color });
        return static_cast<int>(vertices.size()) - 1;
    };
    for (int i = 0; i < SEGMENTS; ++i) {
        const float a0 = 2.0f * PI * static_cast<float>(i) / SEGMENTS, a1 = 2.0f * PI * static_cast<float>(i + 1) / SEGMENTS, mid = 0.5f * (a0 + a1);
        const float cx = std::cos(mid), cz = std::sin(mid);
        const auto quad = [&](int a, int b, int c, int d, const XMFLOAT3& reference) { addOutward(indices, vertices, a, b, c, reference); addOutward(indices, vertices, a, c, d, reference); };
        const XMFLOAT3 up = { 0.0f, 1.0f, 0.0f }, down = { 0.0f, -1.0f, 0.0f };
        { // tapa
            const int a = point(innerRatio, 1.0f, a0, up), b = point(1.0f, 1.0f, a0, up), c = point(1.0f, 1.0f, a1, up), d = point(innerRatio, 1.0f, a1, up);
            quad(a, b, c, d, { 0.0f, -5.0f, 0.0f });
        }
        { // base
            const int a = point(innerRatio, 0.0f, a0, down), b = point(1.0f, 0.0f, a0, down), c = point(1.0f, 0.0f, a1, down), d = point(innerRatio, 0.0f, a1, down);
            quad(a, b, c, d, { 0.0f, 5.0f, 0.0f });
        }
        { // pared exterior
            const XMFLOAT3 n = { cx, 0.0f, cz };
            const int a = point(1.0f, 0.0f, a0, n), b = point(1.0f, 1.0f, a0, n), c = point(1.0f, 1.0f, a1, n), d = point(1.0f, 0.0f, a1, n);
            quad(a, b, c, d, { 0.0f, 0.5f, 0.0f });
        }
        { // pared interior: mira hacia el eje
            const XMFLOAT3 n = { -cx, 0.0f, -cz };
            const int a = point(innerRatio, 0.0f, a0, n), b = point(innerRatio, 1.0f, a0, n), c = point(innerRatio, 1.0f, a1, n), d = point(innerRatio, 0.0f, a1, n);
            quad(a, b, c, d, { cx * 3.0f, 0.5f, cz * 3.0f });
        }
    }
    return createMesh(device, vertices.data(), static_cast<UINT>(vertices.size()), sizeof(Vertex), indices);
}

const Renderer3D::Mesh& Renderer3D::ring(float innerRatio) {
    const int key = static_cast<int>(innerRatio * 1000.0f + 0.5f);
    auto found = m_rings.find(key);
    if (found == m_rings.end()) found = m_rings.emplace(key, createRing(m_device, static_cast<float>(key) / 1000.0f)).first;
    return found->second;
}

// La granja: una malla plana, sin grosor, con el contorno redondeado y abstracto de una isla (ver Physics::World::Flat). Los cultivos van encima.
void Renderer3D::addFarm(const Scene& scene) {
    const Physics::World::Flat& flat = scene.world.flat;
    if (!flat.active) return;
    const float dx = scene.player.body.position.x - flat.x, dz = scene.player.body.position.z - flat.z;
    if (std::fabs(dx) > flat.half * 1.3f + 160.0f || std::fabs(dz) > flat.half * 1.3f + 160.0f) return; // lejos: ni se ve
    add(m_island, XMMatrixScaling(flat.half, 1.0f, flat.half) * XMMatrixTranslation(flat.x, flat.y, flat.z), { 0.30f, 0.64f, 0.27f, 0.0f });
    if (!scene.atFarm()) return;
    // Los pokémon que trabajan en la granja: caminan a su parcela, trabajan (se balancean) y descansan.
    const std::vector<FarmWork::Worker>& crew = scene.farmWork.workers();
    for (size_t i = 0; i < crew.size() && i < scene.storage.farm().size(); ++i) {
        const FarmWork::Worker& w = crew[i];
        const OwnedPokemon& owned = scene.storage.farm()[i];
        const float bob = w.working ? std::sin(m_clock * 14.0f + static_cast<float>(i)) * 0.07f : 0.0f;
        addCreature({ w.x, flat.y + FarmWork::SIZE * 0.5f + bob, w.z }, FarmWork::SIZE, w.yaw, owned.speciesId, owned.shiny);
    }
    // Los constructores: junto a la obra martillean (sacudida rápida); sin obra esperan en la base.
    const std::vector<FarmWork::Worker>& builders = scene.farmWork.builders();
    for (size_t i = 0; i < builders.size() && i < scene.storage.builders().size(); ++i) {
        const FarmWork::Worker& w = builders[i];
        const OwnedPokemon& owned = scene.storage.builders()[i];
        const float hit = w.working ? std::fabs(std::sin(m_clock * 9.0f + static_cast<float>(i) * 1.7f)) * 0.16f : 0.0f;
        addCreature({ w.x, flat.y + FarmWork::SIZE * 0.5f + hit, w.z }, FarmWork::SIZE, w.yaw + (w.working ? std::sin(m_clock * 9.0f) * 0.12f : 0.0f), owned.speciesId, owned.shiny);
    }
}

// Malla de la isla de la granja: un abanico plano de radio medio 1 (se escala al dibujar) con el contorno de Flat::edgeAt.
Renderer3D::Mesh Renderer3D::createIsland(ID3D11Device* device) {
    constexpr int SEGMENTS = 96;
    constexpr float PI = 3.14159265f;
    std::vector<Vertex> vertices;
    std::vector<uint16_t> indices;
    const XMFLOAT4 color = { 1.0f, 1.0f, 1.0f, 1.0f };
    vertices.push_back({ { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, color });
    for (int i = 0; i < SEGMENTS; ++i) {
        const float angle = 2.0f * PI * static_cast<float>(i) / static_cast<float>(SEGMENTS);
        const float r = Physics::World::Flat::edgeAt(1.0f, angle);
        vertices.push_back({ { std::cos(angle) * r, 0.0f, std::sin(angle) * r }, { 0.0f, 1.0f, 0.0f }, color });
    }
    const XMFLOAT3 below = { 0.0f, -5.0f, 0.0f }; // el lado de abajo: las caras miran hacia arriba
    for (int i = 0; i < SEGMENTS; ++i) addOutward(indices, vertices, 0, 1 + i, 1 + (i + 1) % SEGMENTS, below);
    return createMesh(device, vertices.data(), static_cast<UINT>(vertices.size()), sizeof(Vertex), indices);
}

// Cofre: cuerpo, cerradura y tapa con bisagra atrás; al abrirse suelta chispas del color de su rareza.
// Tierra labrada de un hueco de planta: un cuadrado oscuro con surcos más claros. 'size' = lado del hueco (tabla station_type).
void Renderer3D::addPlot(const Crops::Plot& plot, float size) {
    const XMMATRIX at = XMMatrixRotationY(plot.yaw) * XMMatrixTranslation(plot.position.x, plot.position.y, plot.position.z);
    add(m_cube, XMMatrixScaling(size, 0.12f, size) * XMMatrixTranslation(0.0f, 0.06f, 0.0f) * at, { 0.30f, 0.19f, 0.11f, 0.0f });
    const int rows = (std::max)(1, static_cast<int>(size / 0.5f * 0.5f));
    for (int i = -rows; i <= rows; ++i) add(m_cube, XMMatrixScaling(size * 0.92f, 0.03f, 0.1f) * XMMatrixTranslation(0.0f, 0.125f, i * 0.42f) * at, { 0.40f, 0.27f, 0.16f, 0.0f });
}

// Estación de la base: pedestal con una pantalla azul y una luz amarilla por cada nivel de la base.
void Renderer3D::addStation(const Scene& scene) {
    const XMFLOAT3 p = scene.stationPos();
    const XMMATRIX at = XMMatrixTranslation(p.x, p.y, p.z);
    if (const RenderModel* baked = m_models.get(m_device, "world/base_terminal", false)) addModel(*baked, at, { 1.0f, 1.0f, 1.0f, 0.0f }, ModelPose()); // assets/models/world/base_terminal.glb
    else {
    add(m_cube, XMMatrixScaling(1.9f, 0.25f, 1.4f) * XMMatrixTranslation(0.0f, 0.125f, 0.0f) * at, { 0.32f, 0.32f, 0.36f, 0.0f });
    add(m_cube, XMMatrixScaling(1.3f, 1.2f, 0.8f) * XMMatrixTranslation(0.0f, 0.85f, 0.0f) * at, { 0.55f, 0.57f, 0.62f, 0.0f });
    add(m_cube, XMMatrixScaling(1.5f, 0.1f, 0.95f) * XMMatrixTranslation(0.0f, 1.5f, 0.0f) * at, { 0.22f, 0.24f, 0.30f, 0.0f });
    }
    add(m_cube, XMMatrixScaling(1.0f, 0.62f, 0.05f) * XMMatrixRotationX(-0.45f) * XMMatrixTranslation(0.0f, 1.25f, 0.42f) * at, { 0.35f, 0.75f, 1.0f, 1.0f }); // pantalla
    const int levels = (std::max)(1, scene.data().maxBaseLevel());
    for (int i = 0; i < levels; ++i) { // una luz por nivel (la del nivel 0 siempre apagada: la base empieza sin nada)
        const bool lit = i < scene.baseLevel();
        add(m_cube, XMMatrixScaling(0.16f, 0.16f, 0.1f) * XMMatrixTranslation((-0.5f + 1.0f * (static_cast<float>(i) + 0.5f) / static_cast<float>(levels)), 1.62f, 0.0f) * at, lit ? XMFLOAT4{ 1.0f, 0.85f, 0.25f, 1.0f } : XMFLOAT4{ 0.25f, 0.22f, 0.12f, 0.0f });
    }
}

// Tablón de encargos de la base: dos postes, un panel de madera y papeles clavados (más papeles cuantos más encargos hay).
void Renderer3D::addBoard(const Scene& scene) {
    const XMFLOAT3 p = scene.boardPos;
    const XMMATRIX at = XMMatrixTranslation(p.x, p.y, p.z);
    const XMFLOAT4 wood = { 0.42f, 0.28f, 0.14f, 0.0f }, plank = { 0.58f, 0.40f, 0.22f, 0.0f };
    for (const float sx : { -0.8f, 0.8f }) add(m_cube, XMMatrixScaling(0.14f, 2.1f, 0.14f) * XMMatrixTranslation(sx, 1.05f, 0.0f) * at, wood);
    add(m_cube, XMMatrixScaling(1.9f, 1.1f, 0.1f) * XMMatrixTranslation(0.0f, 1.55f, 0.0f) * at, plank);
    add(m_cube, XMMatrixScaling(2.0f, 0.1f, 0.16f) * XMMatrixTranslation(0.0f, 2.15f, 0.0f) * at, wood);
    const int notes = static_cast<int>(scene.orders.size());
    for (int i = 0; i < notes; ++i) {
        const float x = -0.55f + 0.55f * static_cast<float>(i);
        add(m_cube, XMMatrixScaling(0.42f, 0.55f, 0.03f) * XMMatrixRotationZ(0.08f * static_cast<float>(i - 1)) * XMMatrixTranslation(x, 1.55f, 0.07f) * at, { 0.95f, 0.92f, 0.78f, 0.0f });
        add(m_cube, XMMatrixScaling(0.07f, 0.07f, 0.04f) * XMMatrixTranslation(x, 1.78f, 0.1f) * at, { 0.85f, 0.2f, 0.2f, 0.0f });
    }
}

// Mesas de trabajo construidas (tabla station_type): según su oficio una parcela (tierra y huecos) o una mina (grava, marco de madera y rocas), con una luz por nivel.
void Renderer3D::addWorkTables(const Scene& scene) {
    for (const Base::Station& st : scene.home.stations) {
        if (!st.built) continue;
        const StationType* type = scene.data().station(st.typeId);
        if (!type || type->role == StationType::Role::INCUBATOR) continue;
        const XMMATRIX at = XMMatrixRotationY(st.yaw) * XMMatrixTranslation(st.position.x, st.position.y, st.position.z);
        const float half = type->size * 0.5f;
        if (st.buildLeft > 0.0f) { // obra en marcha: andamio de madera y una barra de progreso
            const XMFLOAT4 wood = { 0.45f, 0.30f, 0.16f, 0.0f };
            for (int cx = -1; cx <= 1; cx += 2) for (int cz = -1; cz <= 1; cz += 2) add(m_cube, XMMatrixScaling(0.12f, 1.6f, 0.12f) * XMMatrixTranslation(cx * half, 0.8f, cz * half) * at, wood);
            add(m_cube, XMMatrixScaling(type->size, 0.1f, 0.1f) * XMMatrixTranslation(0.0f, 1.6f, half) * at, wood);
            add(m_cube, XMMatrixScaling(type->size, 0.1f, 0.1f) * XMMatrixTranslation(0.0f, 1.6f, -half) * at, wood);
            add(m_cube, XMMatrixScaling(type->size, 0.06f, type->size) * XMMatrixTranslation(0.0f, 0.03f, 0.0f) * at, { 0.35f, 0.32f, 0.28f, 0.0f });
            continue;
        }
        // Estructura fija de la mesa: assets/models/world/station_<id>.glb (a su tamaño); sin archivo se arma con cubos.
        if (const RenderModel* baked = m_models.get(m_device, "world/station_" + std::to_string(type->id), false)) addModel(*baked, at, { 1.0f, 1.0f, 1.0f, 0.0f }, ModelPose());
        else {
        if (type->plants()) {
            add(m_cube, XMMatrixScaling(type->size, 0.08f, type->size) * XMMatrixTranslation(0.0f, 0.04f, 0.0f) * at, type->role == StationType::Role::TREE ? XMFLOAT4{ 0.22f, 0.32f, 0.16f, 0.0f } : XMFLOAT4{ 0.24f, 0.16f, 0.09f, 0.0f });
            for (const float sx : { -1.0f, 1.0f }) { // vallado de madera
                add(m_cube, XMMatrixScaling(type->size, 0.22f, 0.12f) * XMMatrixTranslation(0.0f, 0.11f, sx * half) * at, { 0.45f, 0.30f, 0.16f, 0.0f });
                add(m_cube, XMMatrixScaling(0.12f, 0.22f, type->size) * XMMatrixTranslation(sx * half, 0.11f, 0.0f) * at, { 0.45f, 0.30f, 0.16f, 0.0f });
            }
        } else {
            add(m_cube, XMMatrixScaling(type->size, 0.14f, type->size) * XMMatrixTranslation(0.0f, 0.07f, 0.0f) * at, { 0.36f, 0.34f, 0.32f, 0.0f });
            for (const float sx : { -1.0f, 1.0f }) add(m_cube, XMMatrixScaling(0.2f, 1.8f, 0.2f) * XMMatrixTranslation(sx * (half - 0.1f), 0.9f, half - 0.1f) * at, { 0.42f, 0.28f, 0.14f, 0.0f });
            add(m_cube, XMMatrixScaling(type->size, 0.22f, 0.22f) * XMMatrixTranslation(0.0f, 1.8f, half - 0.1f) * at, { 0.50f, 0.34f, 0.18f, 0.0f });
            add(m_cube, XMMatrixScaling(2.6f, 1.1f, 1.0f) * XMMatrixRotationY(0.15f) * XMMatrixTranslation(0.0f, 0.65f, -half + 0.6f) * at, { 0.45f, 0.44f, 0.46f, 0.0f });
            add(m_cube, XMMatrixScaling(1.6f, 0.9f, 0.8f) * XMMatrixRotationY(-0.2f) * XMMatrixTranslation(-0.3f, 1.55f, -half + 0.6f) * at, { 0.52f, 0.51f, 0.53f, 0.0f });
        }
        }
        for (int i = 0; i < type->maxLevel(); ++i) // una luz por nivel de la mesa
            add(m_cube, XMMatrixScaling(0.18f, 0.18f, 0.18f) * XMMatrixTranslation(-half + 0.35f + 0.3f * static_cast<float>(i), type->plants() ? 0.34f : 2.05f, -half + 0.15f) * at, i < st.level ? XMFLOAT4{ 1.0f, 0.85f, 0.25f, 1.0f } : XMFLOAT4{ 0.25f, 0.22f, 0.12f, 0.0f });
    }
    for (const Crops::Plot& plot : scene.plots) {
        if (!plot.built || plot.ore) continue;
        if (const StationType* type = scene.data().station(plot.type)) addPlot(plot, type->slotSize);
    }
}

// Modo construcción: la pieza elegida sobre el suelo (verde = se puede colocar, rojo = no) o, al retirar, la construcción señalada.
void Renderer3D::addBuildGhost(const Scene& scene) {
    const Base::BuildState& build = scene.build;
    if (!build.active || !build.hasGhost) return;
    const float y = Physics::World::START_HEIGHT;
    const XMFLOAT4 color = build.valid ? XMFLOAT4{ 0.25f, 1.0f, 0.35f, 1.0f } : XMFLOAT4{ 1.0f, 0.3f, 0.25f, 1.0f };
    if (build.tool >= static_cast<int>(scene.data().stations.size()) && !(build.tool == static_cast<int>(scene.data().stations.size()) + 1 && build.carry >= 0)) { // retirar / elegir la que se mueve
        if (build.target < 0) return;
        const Base::Station& st = scene.home.stations[static_cast<size_t>(build.target)];
        const StationType* type = scene.data().station(st.typeId);
        const XMFLOAT2 h = type ? scene.footprintHalf(*type, st.yaw) : XMFLOAT2{ 1.0f, 1.0f };
        add(m_cube, XMMatrixScaling(h.x * 2.0f + 0.1f, 0.2f, h.y * 2.0f + 0.1f) * XMMatrixTranslation(st.position.x, y + 0.1f, st.position.z), color, false);
        return;
    }
    // Una sola cuadrícula cuadrada sobre toda la zona construible (las piezas se encajan en ella).
    const float cell = scene.gridCell();
    const Scene::BuildZone zone = scene.buildZone();
    const float cx = (zone.minX + zone.maxX) * 0.5f, cz = (zone.minZ + zone.maxZ) * 0.5f, w = zone.maxX - zone.minX, d = zone.maxZ - zone.minZ;
    const XMFLOAT4 line = { 0.55f, 0.72f, 0.85f, 1.0f }, edge = { 0.85f, 0.95f, 1.0f, 1.0f };
    for (int i = 0; i <= zone.cellsX; ++i) add(m_cube, XMMatrixScaling(i == 0 || i == zone.cellsX ? 0.09f : 0.04f, 0.03f, d) * XMMatrixTranslation(zone.minX + i * cell, y + 0.03f, cz), i == 0 || i == zone.cellsX ? edge : line, false);
    for (int j = 0; j <= zone.cellsZ; ++j) add(m_cube, XMMatrixScaling(w, 0.03f, j == 0 || j == zone.cellsZ ? 0.09f : 0.04f) * XMMatrixTranslation(cx, y + 0.03f, zone.minZ + j * cell), j == 0 || j == zone.cellsZ ? edge : line, false);
    // La pieza: el rectángulo exacto de casillas que ocupará (verde = se puede, rojo = no).
    const XMMATRIX at = XMMatrixTranslation(build.ghostX, y, build.ghostZ);
    add(m_cube, XMMatrixScaling(build.ghostHalfX * 2.0f, 0.12f, build.ghostHalfZ * 2.0f) * XMMatrixTranslation(0.0f, 0.06f, 0.0f) * at, color, false);
    add(m_cube, XMMatrixScaling(0.16f, 1.2f, 0.16f) * XMMatrixTranslation(build.ghostHalfX, 0.6f, build.ghostHalfZ) * at, color, false); // esquina de referencia
}

void Renderer3D::addChest(const Chest& chest) {
    const ChestStyle::Look look = ChestStyle::look(chest.rarity());
    const float baseH = Chest::HEIGHT * Chest::BASE_RATIO;
    const float lidH = Chest::HEIGHT - baseH;
    const XMFLOAT3& p = chest.body.position;
    const float s = chest.scale();
    const XMMATRIX place = XMMatrixScaling(s, s, s) * XMMatrixRotationY(chest.yaw()) * XMMatrixTranslation(p.x, p.y, p.z);

    // Modelo .glb del cofre (base "fixed" y tapa "movable" con su bisagra): ajustado al tamaño de la física, apoyado en el suelo. Sin archivo, cubos.
    const ChestModel& model = chestModel(look.model);
    if (model.model) {
        const XMFLOAT3 c = model.model->center();
        const float k = 1.0f; // el modelo ya viene a su tamaño
        ModelPose pose;
        pose.set(model.lid, chest.lidAngle() / Chest::LID_ANGLE);
        addModel(*model.model, XMMatrixTranslation(-c.x, -model.model->boundsMin.y, -c.z) * XMMatrixScaling(k, k, k) * place, { 1.0f, 1.0f, 1.0f, look.glow * 0.5f }, pose);
    } else {
    add(m_cube, XMMatrixScaling(Chest::WIDTH, baseH, Chest::DEPTH) * XMMatrixTranslation(0.0f, baseH * 0.5f, 0.0f) * place,
        { ChestStyle::BODY.x, ChestStyle::BODY.y, ChestStyle::BODY.z, 0.0f });
    add(m_cube, XMMatrixScaling(0.16f, 0.2f, 0.06f) * XMMatrixTranslation(0.0f, baseH, Chest::DEPTH * 0.5f) * place,
        { ChestStyle::LOCK.x, ChestStyle::LOCK.y, ChestStyle::LOCK.z, 0.0f });

    // La tapa gira alrededor de su borde trasero superior (bisagra).
    add(m_cube, XMMatrixScaling(Chest::WIDTH, lidH, Chest::DEPTH) * XMMatrixTranslation(0.0f, lidH * 0.5f, Chest::DEPTH * 0.5f) *
        XMMatrixRotationX(-chest.lidAngle()) * XMMatrixTranslation(0.0f, baseH, -Chest::DEPTH * 0.5f) * place,
        { look.lid.x, look.lid.y, look.lid.z, look.glow });
    }

    for (int i = 0; i < look.sparkles; ++i) {
        XMFLOAT3 position;
        float size, spin;
        chest.sparkle(i, look.sparkles, position, size, spin);
        if (size > 0.001f) {
            add(m_star, XMMatrixScaling(size, size, size) * XMMatrixRotationY(spin) * XMMatrixTranslation(position.x, position.y, position.z),
                { look.lid.x * 0.5f + 0.5f, look.lid.y * 0.5f + 0.5f, look.lid.z * 0.5f + 0.5f, 1.0f }, false);
        }
    }
}

// Modelo de un cofre (ChestStyle::look): se carga una vez; model = nullptr si falta el archivo.
const Renderer3D::ChestModel& Renderer3D::chestModel(const char* name) {
    const auto found = m_chestModels.find(name);
    if (found != m_chestModels.end()) return found->second;
    ChestModel entry;
    entry.model = m_models.get(m_device, name, false);
    entry.lid = entry.model ? entry.model->part(ChestStyle::LID_PART) : -1;
    return m_chestModels[name] = entry;
}

// Modelo de la pokéball de un tipo: el de su aspecto (PokeballStyle::look), o el de la Poké Ball si falta el archivo. Se carga una vez.
const Renderer3D::BallModel& Renderer3D::ballModel(int ballType) {
    const PokeballStyle::Look& look = PokeballStyle::look(ballType);
    const auto found = m_ballModels.find(look.model);
    if (found != m_ballModels.end()) return found->second;
    BallModel entry;
    entry.model = m_models.get(m_device, look.model, look.tintable);
    if (!entry.model && std::string(look.model) != PokeballStyle::DEFAULT_MODEL) return ballModel(-1); // sin su archivo, la de siempre
    entry.lid = entry.model ? entry.model->part(PokeballStyle::LID_PART) : -1;
    return m_ballModels[look.model] = entry;
}

// Pokéball del tipo dado: su modelo .glb (o una esfera si no se pudo cargar), centrado en 'position', del tamaño de la física, orientado
// según yaw (hacia dónde mira el botón), spin (rodando o inclinada), roll (giro sobre el eje del botón) y con la tapa abierta 'lid' (0..1).
void Renderer3D::addBall(int ballType, const XMFLOAT3& position, float yaw, float spin, float roll, float lid, float scale, float glow) {
    if (scale <= 0.001f) return;
    const PokeballStyle::Look& look = PokeballStyle::look(ballType);
    const XMFLOAT3& color = look.color;
    const XMMATRIX orient = XMMatrixRotationZ(roll) * XMMatrixRotationX(spin) * XMMatrixRotationY(yaw + look.frontYaw) * XMMatrixTranslation(position.x, position.y, position.z);
    const BallModel& ball = ballModel(ballType);
    if (!ball.model) {
        const float r = Pokeball::RADIUS * scale;
        add(m_sphere, XMMatrixScaling(r, r, r) * orient, { color.x, color.y, color.z, glow });
        return;
    }
    const XMFLOAT3 c = ball.model->center();
    const float s = Pokeball::RADIUS * 2.0f * scale / ball.model->height();
    ModelPose pose;
    pose.set(ball.lid, lid);
    const XMFLOAT4 tint = look.tintable ? XMFLOAT4{ color.x, color.y, color.z, glow } : XMFLOAT4{ 1.0f, 1.0f, 1.0f, glow };
    addModel(*ball.model, XMMatrixTranslation(-c.x, -c.y, -c.z) * XMMatrixScaling(s, s, s) * orient, tint, pose);
}

// Sacar o guardar a un pokémon: la bola con su tapa, el rayo rojo y la silueta roja del pokémon mientras entra o sale.
void Renderer3D::addTransfer(const BallTransfer& transfer, const XMFLOAT3& creature, float creatureSize) {
    static const XMFLOAT3 red = { 1.0f, 0.16f, 0.10f };
    const BallTransfer::Pose pose = transfer.pose();
    addBall(transfer.ballType(), pose.position, pose.yaw, 0.0f, 0.0f, pose.lid, pose.scale, pose.glow);
    const BallTransfer::Beam beam = transfer.beam(creature, creatureSize);
    if (!beam.active || beam.intensity <= 0.01f) return;
    addGlowBetween(beam.from, beam.to, beam.width, { red.x, red.y, red.z, 0.9f * beam.intensity });
    const float k = creatureSize * 1.05f;
    add(m_cube, XMMatrixScaling(k, k, k) * XMMatrixTranslation(creature.x, creature.y, creature.z), { red.x, red.y, red.z, 1.0f * beam.intensity }, false, DrawKind::GLOW);
}

// Segmento entre dos puntos como cubo largo y fino orientado (el hilo de la caña) o, con GLOW, el rayo de la captura.
void Renderer3D::addGlowBetween(const XMFLOAT3& from, const XMFLOAT3& to, float width, const XMFLOAT4& tint) {
    const XMFLOAT3 d = { to.x - from.x, to.y - from.y, to.z - from.z };
    const float length = (std::max)(std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z), 0.01f);
    const float yaw = std::atan2(d.x, d.z), pitch = -std::asin((std::clamp)(d.y / length, -1.0f, 1.0f));
    add(m_beam, XMMatrixScaling(width, width, length) * XMMatrixRotationX(pitch) * XMMatrixRotationY(yaw) * XMMatrixTranslation(from.x, from.y, from.z), tint, false, DrawKind::GLOW);
}

// Todo lo que se ve de una captura: la bola con su tapa, el rayo rojo, la silueta del pokémon, destellos y partículas.
void Renderer3D::addCapture(const CaptureSequence& sequence) {
    const CaptureSequence::BallPose pose = sequence.ballPose();
    addBall(sequence.ball().typeId, pose.position, pose.yaw, pose.spin, pose.roll, pose.lid, pose.scale, pose.glow);

    static const XMFLOAT3 red = { 1.0f, 0.16f, 0.10f };
    const CaptureSequence::Beam beam = sequence.beam();
    if (beam.active && beam.intensity > 0.01f) addGlowBetween(beam.from, beam.to, beam.width, { red.x, red.y, red.z, 0.9f * beam.intensity });
    const CaptureSequence::Silhouette silhouette = sequence.silhouette();
    if (silhouette.active && silhouette.size > 0.01f) {
        const float k = silhouette.size;
        add(m_cube, XMMatrixScaling(k, k, k) * XMMatrixTranslation(silhouette.center.x, silhouette.center.y, silhouette.center.z),
            { red.x, red.y, red.z, 1.1f * silhouette.intensity }, false, DrawKind::GLOW);
    }
    const CaptureSequence::Flash flash = sequence.flash();
    if (flash.active) {
        const float r = flash.radius;
        add(m_sphere, XMMatrixScaling(r, r, r) * XMMatrixTranslation(flash.center.x, flash.center.y, flash.center.z),
            { flash.color.x, flash.color.y, flash.color.z, 1.4f * flash.intensity }, false, DrawKind::GLOW);
    }
    for (const Anim::Particle& p : sequence.particles().particles()) {
        const float size = p.size();
        if (size <= 0.001f) continue;
        const XMFLOAT3 color = p.color();
        const XMMATRIX place = XMMatrixTranslation(p.position.x, p.position.y, p.position.z);
        if (p.shape == Anim::Shape::STAR) add(m_star, XMMatrixScaling(size, size, size) * XMMatrixRotationY(p.angle) * place, { color.x, color.y, color.z, 1.0f }, false);
        else add(m_cube, XMMatrixScaling(size, size, size) * XMMatrixRotationY(p.angle) * XMMatrixRotationX(p.angle * 0.7f) * place, { color.x, color.y, color.z, 1.0f }, false);
    }
}

void Renderer3D::setObject(ID3D11DeviceContext* context, CXMMATRIX world, CXMMATRIX worldViewProj, const XMFLOAT4& tint, float fade, bool fadeInvert, float soft) const {
    ObjectConstants cb;
    cb.fade = { fade, fadeInvert ? 1.0f : 0.0f, soft, 0.0f };
    XMStoreFloat4x4(&cb.worldViewProj, XMMatrixTranspose(worldViewProj));
    XMStoreFloat4x4(&cb.world, XMMatrixTranspose(world));
    cb.tint = tint;
    context->UpdateSubresource(m_objectBuffer.Get(), 0, nullptr, &cb, 0, 0);
}

void Renderer3D::drawIndexed(ID3D11DeviceContext* context, const Mesh& mesh) const {
    ID3D11Buffer* vb = mesh.vertices.Get();
    const UINT offset = 0;
    context->IASetVertexBuffers(0, 1, &vb, &mesh.stride, &offset);
    context->IASetIndexBuffer(mesh.indices.Get(), mesh.indexFormat, 0);
    context->DrawIndexed(mesh.indexCount, 0, 0);
}

// Dibuja todos los objetos del mundo con la cámara dada (la de la luz o la del jugador). Solo lo que cae dentro del volumen de visión;
// la lista llega ordenada por malla, así que no se repiten los cambios de buffers y de shader.
void Renderer3D::drawAll(ID3D11DeviceContext* context, CXMMATRIX viewProj, bool shadowPass) const {
    const Frustum frustum = Frustum::make(viewProj);
    DrawKind bound = DrawKind::SOLID; // shader de píxeles activo (la pasada de sombras no usa ninguno)
    const Mesh* last = nullptr;
    ID3D11ShaderResourceView* lastTexture = nullptr;
    for (const Draw& draw : m_draws) {
        if (draw.kind == DrawKind::GLOW) continue;
        if (shadowPass ? !draw.castsShadow : !draw.visible) continue;
        if (shadowPass && m_shadowSkip.w > 0.0f && draw.sphere.w >= 0.0f && draw.sphere.w < 3.0f) { // el cristal o la lámpara que da la luz no se tapa a sí mismo
            const float ex = draw.sphere.x - m_shadowSkip.x, ey = draw.sphere.y - m_shadowSkip.y, ez = draw.sphere.z - m_shadowSkip.z;
            if (ex * ex + ey * ey + ez * ez < (draw.sphere.w + 0.4f) * (draw.sphere.w + 0.4f)) continue;
        }
        if (draw.sphere.w >= 0.0f && !frustum.sees({ draw.sphere.x, draw.sphere.y, draw.sphere.z }, draw.sphere.w)) { ++m_cullCount; continue; }
        if (!shadowPass) {
            if (draw.kind != bound) {
                context->PSSetShader(draw.kind == DrawKind::MODEL ? m_modelPixelShader.Get() : m_pixelShader.Get(), nullptr, 0);
                bound = draw.kind;
            }
            if (draw.kind == DrawKind::MODEL && draw.texture != lastTexture) {
                ID3D11ShaderResourceView* texture = draw.texture;
                context->PSSetShaderResources(1, 1, &texture);
                lastTexture = draw.texture;
            }
        }
        const XMMATRIX world = XMLoadFloat4x4(&draw.world);
        setObject(context, world, world * viewProj, draw.tint, shadowPass ? 1.0f : draw.fade.x, !shadowPass && draw.fade.y > 0.5f, shadowPass ? 0.0f : draw.soft);
        if (draw.mesh != last) {
            ID3D11Buffer* vb = draw.mesh->vertices.Get();
            const UINT offset = 0;
            context->IASetVertexBuffers(0, 1, &vb, &draw.mesh->stride, &offset);
            context->IASetIndexBuffer(draw.mesh->indices.Get(), draw.mesh->indexFormat, 0);
            last = draw.mesh;
        }
        context->DrawIndexed(draw.mesh->indexCount, 0, 0);
        ++m_drawCount;
        m_triCount += draw.mesh->indexCount / 3;
    }
    if (!shadowPass && bound != DrawKind::SOLID) context->PSSetShader(m_pixelShader.Get(), nullptr, 0);
}

// Rayos, siluetas y destellos: se suman al color de lo que hay detrás.
void Renderer3D::drawGlow(ID3D11DeviceContext* context, CXMMATRIX viewProj) const {
    const float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    context->OMSetBlendState(m_additiveBlend.Get(), blendFactor, 0xFFFFFFFF);
    context->OMSetDepthStencilState(m_waterDepth.Get(), 0);
    context->RSSetState(m_noCull.Get());
    context->VSSetShader(m_vertexShader.Get(), nullptr, 0);
    context->PSSetShader(m_glowPixelShader.Get(), nullptr, 0);
    for (const Draw& draw : m_draws) {
        if (draw.kind != DrawKind::GLOW) continue;
        const XMMATRIX world = XMLoadFloat4x4(&draw.world);
        setObject(context, world, world * viewProj, draw.tint);
        drawIndexed(context, *draw.mesh);
    }
    context->OMSetBlendState(nullptr, blendFactor, 0xFFFFFFFF);
    context->OMSetDepthStencilState(nullptr, 0);
    context->RSSetState(nullptr);
}

// Pasada de profundidad desde la luz. El suelo no proyecta sombra (solo la recibe).
void Renderer3D::renderShadowMap(ID3D11DeviceContext* context, CXMMATRIX lightViewProj, UINT x, UINT size, bool clear) const {
    ID3D11DepthStencilView* target = m_shadowDsv.Get();
    ComPtr<ID3D11RenderTargetView> rtv;
    ComPtr<ID3D11DepthStencilView> dsv;
    context->OMGetRenderTargets(1, rtv.GetAddressOf(), dsv.GetAddressOf());
    UINT viewportCount = 1;
    D3D11_VIEWPORT viewport = {};
    context->RSGetViewports(&viewportCount, &viewport);

    ID3D11ShaderResourceView* none = nullptr;
    context->PSSetShaderResources(0, 1, &none); // el mapa no puede estar a la vez como entrada y como destino

    const D3D11_VIEWPORT shadowViewport = { static_cast<float>(x), 0.0f, static_cast<float>(size), static_cast<float>(size), 0.0f, 1.0f };
    context->OMSetRenderTargets(0, nullptr, target);
    if (clear) context->ClearDepthStencilView(target, D3D11_CLEAR_DEPTH, 1.0f, 0);
    context->RSSetViewports(1, &shadowViewport);
    context->RSSetState(m_shadowRaster.Get());

    context->IASetInputLayout(m_inputLayout.Get());
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(m_shadowVertexShader.Get(), nullptr, 0);
    context->PSSetShader(nullptr, nullptr, 0);
    drawAll(context, lightViewProj, true);
    drawShadowTerrain(context, lightViewProj); // el relieve también tapa la luz: lo que queda bajo el suelo no recibe sol ni sombras de la superficie

    context->RSSetState(nullptr);
    context->RSSetViewports(1, &viewport);
    context->OMSetRenderTargets(1, rtv.GetAddressOf(), dsv.Get());
}

// Dibuja los trozos de malla cuya esfera envolvente cae a menos de kTerrainDrawRange de la cámara.
void Renderer3D::drawChunks(ID3D11DeviceContext* context, const std::vector<Chunk>& chunks, CXMMATRIX viewProj, float range) const {
    setObject(context, XMMatrixIdentity(), viewProj, kWhite);
    const Frustum frustum = Frustum::make(viewProj);
    for (const Chunk& chunk : chunks) {
        if (!frustum.sees(chunk.center, chunk.radius)) { ++m_cullCount; continue; }
        const float dx = chunk.center.x - m_eye.x, dy = chunk.center.y - m_eye.y, dz = chunk.center.z - m_eye.z;
        const float reach = range + chunk.radius;
        if (dx * dx + dy * dy + dz * dz > reach * reach) continue;
        drawIndexed(context, chunk.mesh);
    }
}

// El agua translúcida, después de todo lo opaco: se ve lo que hay debajo según su profundidad.
void Renderer3D::drawWater(ID3D11DeviceContext* context, CXMMATRIX viewProj) const {
    const float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    context->OMSetBlendState(m_waterBlend.Get(), blendFactor, 0xFFFFFFFF);
    context->OMSetDepthStencilState(m_waterDepth.Get(), 0);
    context->RSSetState(m_noCull.Get());
    context->VSSetShader(m_waterVertexShader.Get(), nullptr, 0);
    context->PSSetShader(m_waterPixelShader.Get(), nullptr, 0);

    drawChunks(context, m_water, viewProj, kTerrainDrawRange);
    drawChunks(context, m_caveWater, viewProj, kCaveDrawRange);
    drawIndexed(context, m_ocean);

    context->OMSetBlendState(nullptr, blendFactor, 0xFFFFFFFF);
    context->OMSetDepthStencilState(nullptr, 0);
    context->RSSetState(nullptr);
}

// El relieve y las galerías también tapan la luz (la pasada ya tiene el shader de profundidad y los buffers de vértices del terreno).
void Renderer3D::drawShadowTerrain(ID3D11DeviceContext* context, CXMMATRIX lightViewProj) const {
    const float range = kShadowHalfExtent * 1.3f;
    drawChunks(context, m_terrain, lightViewProj, range);
    drawChunks(context, m_cave, lightViewProj, range);
}

void Renderer3D::updateFrame(ID3D11DeviceContext* context, const DayCycle::Lighting& light, CXMMATRIX view, CXMMATRIX lightViewProj, const Environment& env, const XMFLOAT4& keyPos) {
    XMMATRIX viewRotation = view;
    viewRotation.r[3] = g_XMIdentityR3; // el cielo no se mueve con la posición de la cámara
    const XMMATRIX inverse = XMMatrixInverse(nullptr, viewRotation * XMLoadFloat4x4(&m_proj));

    FrameConstants fc;
    XMStoreFloat4x4(&fc.invSky, XMMatrixTranspose(inverse));
    XMStoreFloat4x4(&fc.lightViewProj, XMMatrixTranspose(lightViewProj));
    fc.lightDir = { light.lightDir.x, light.lightDir.y, light.lightDir.z, 0.0f };
    fc.lightColor = { light.lightColor.x, light.lightColor.y, light.lightColor.z, 0.0f };
    fc.ambientSky = { light.ambientSky.x, light.ambientSky.y, light.ambientSky.z, 0.0f };
    fc.ambientGround = { light.ambientGround.x, light.ambientGround.y, light.ambientGround.z, 0.0f };
    fc.sunDir = { light.sunDir.x, light.sunDir.y, light.sunDir.z, 0.0f };
    fc.moonDir = { light.moonDir.x, light.moonDir.y, light.moonDir.z, 0.0f };
    fc.skyZenith = { light.skyZenith.x, light.skyZenith.y, light.skyZenith.z, 0.0f };
    fc.skyHorizon = { light.skyHorizon.x, light.skyHorizon.y, light.skyHorizon.z, 0.0f };
    fc.skyParams = { light.starVisibility, light.warm, light.angle, light.time };
    fc.shadowParams = { 1.0f / static_cast<float>(kShadowMapSize), kShadowNormalOffset, kShadowDepthBias, static_cast<float>(kShadowMapSize) / static_cast<float>(kLampMapSize) };
    {
        const float atlasW = static_cast<float>(kShadowMapSize + kLampMapSize), atlasH = static_cast<float>(kShadowMapSize);
        fc.shadowAtlas = { static_cast<float>(kShadowMapSize) / atlasW, static_cast<float>(kLampMapSize) / atlasW, static_cast<float>(kLampMapSize) / atlasH, static_cast<float>(kShadowMapSize) / atlasW };
    }
    fc.cameraPos = { env.eye.x, env.eye.y, env.eye.z, env.tide };
    const float day = (std::min)(1.0f, 0.25f + light.ambientSky.y * 1.2f); // el agua turbia y la niebla se oscurecen de noche
    const XMFLOAT3 fog = env.underwater ? XMFLOAT3{ 0.04f * day, 0.22f * day, 0.36f * day } : XMFLOAT3{ light.skyHorizon.x, light.skyHorizon.y, light.skyHorizon.z };
    fc.env = { env.darkness, env.underwater ? kWaterFogDensity : (env.darkness > 0.5f ? 0.0f : kFogDensity), env.underwater ? 1.0f : 0.0f, env.worldRadius };
    fc.fogColor = { fog.x * (1.0f - env.darkness), fog.y * (1.0f - env.darkness), fog.z * (1.0f - env.darkness), 0.0f };
    for (int i = 0; i < kLamps; ++i) {
        const bool used = i < static_cast<int>(m_lamps.size());
        fc.lampPos[i] = used ? XMFLOAT4{ m_lamps[i].position.x, m_lamps[i].position.y, m_lamps[i].position.z, m_lamps[i].reach } : XMFLOAT4{ 0.0f, 0.0f, 0.0f, 0.0f };
        fc.lampColor[i] = used ? XMFLOAT4{ m_lamps[i].color.x, m_lamps[i].color.y, m_lamps[i].color.z, m_lamps[i].aura ? 1.0f : 0.0f } : XMFLOAT4{ 0.0f, 0.0f, 0.0f, 0.0f };
    }
    fc.keyPos = keyPos;
    XMStoreFloat4x4(&fc.lampViewProj, XMMatrixTranspose(XMLoadFloat4x4(&m_lampMatrix)));
    fc.lampLight = m_lampLightValue;
    fc.lampSource = m_lampSourceValue;
    context->UpdateSubresource(m_frameBuffer.Get(), 0, nullptr, &fc, 0, 0);
}

void Renderer3D::render(ID3D11DeviceContext* context, const Scene& scene, int width, int height) {
    CRASH_SCOPE();
    if (width <= 0 || height <= 0) return;
    m_context = context; // los modelos con huesos reescriben sus vértices al colocarlos (collect)

    if (!m_worldBuilt || m_worldSeed != scene.habitats.seed()) {
        m_terrain = createTerrain(m_device, scene.habitats, scene.world, scene.data());
        m_water = createWater(m_device, scene.habitats, scene.world);
        m_cave = createUnderground(m_device, scene.habitats, scene.data());
        m_caveWater = createCaveWater(m_device, scene.habitats);
        m_skyBase = createSkyBase(m_device, scene.habitats);
        m_worldSeed = scene.habitats.seed();
        m_worldBuilt = true;
        for (const int id : { 1, 8, 9, 10, 11, 14, 28, 29 }) { // los árboles se cargan ahora (pantalla de carga) y no al verlos por primera vez, que provocaba tirones
            if (!hasTreeModel(id)) continue;
            for (int stage = 1; stage <= 3; ++stage) for (int level = 0; level <= (stage >= 2 ? 3 : 0); ++level) treeModel(id, stage, level);
        }
    }

    const float aspect = static_cast<float>(width) / height;
    const float fov = scene.camera.fov();
    if (aspect != m_aspect || fov != m_fov) {
        m_aspect = aspect;
        m_fov = fov;
        XMStoreFloat4x4(&m_proj, XMMatrixPerspectiveFovLH(fov, aspect, 0.1f, kFarPlane));
    }

    // Entorno: dónde está la cámara, si está bajo el agua o en una cueva (la oscuridad entra y sale poco a poco).
    const XMFLOAT3& player = scene.player.body.position;
    Environment env;
    env.eye = scene.camera.eye(player);
    env.focus = scene.camera.free() ? scene.camera.focus(player) : player; // en el modo construcción las sombras siguen a la cámara
    env.tide = scene.world.tide;
    env.underwater = scene.player.diving() && env.eye.y < scene.world.waterLevel(env.eye.x, env.eye.z, scene.player.body.feet());
    env.worldRadius = scene.habitats.radius();
    m_darkness += (scene.habitats.darkness(player.x, player.z, scene.player.body.feet()) - m_darkness) * 0.08f;
    env.darkness = m_darkness;
    m_eye = env.eye;
    m_focus = env.focus;

    DayCycle::Lighting light = scene.dayCycle.lighting();
    m_inCave = scene.player.body.underground;
    {   // Bioluminiscencia: solo brilla donde hay muy poca luz (cuevas, de noche cerrada o en lo hondo del agua) y se enciende y apaga poco a poco
        const float night = (std::clamp)((0.30f - light.ambientSky.y) / 0.25f, 0.0f, 1.0f);
        const float deep = env.underwater ? (std::clamp)((scene.world.waterLevel(env.eye.x, env.eye.z, scene.player.body.feet()) - env.eye.y - 3.0f) / 8.0f, 0.0f, 1.0f) : 0.0f;
        const float gloom = (std::max)({ env.darkness, night, deep });
        const float goal = scene.companionGlows() ? (std::clamp)((gloom - 0.55f) / 0.35f, 0.0f, 1.0f) : 0.0f;
        m_glow += (goal - m_glow) * 0.06f;
    }
    const XMMATRIX view = scene.getViewMatrix();
    const XMMATRIX viewProj = view * XMLoadFloat4x4(&m_proj);
    using PerfClock = std::chrono::steady_clock;
    const auto perfStart = PerfClock::now();
    const auto perfMs = [](PerfClock::time_point from, PerfClock::time_point to) { return std::chrono::duration<double, std::milli>(to - from).count(); };
    CrashUtil::stage("dibujo: recoger objetos");
    collect(scene);
    std::sort(m_draws.begin(), m_draws.end(), [](const Draw& a, const Draw& b) { // por clase, textura y malla: menos cambios de estado
        if (a.kind != b.kind) return a.kind < b.kind;
        if (a.texture != b.texture) return a.texture < b.texture;
        return a.mesh < b.mesh;
    });
    const auto perfCollected = PerfClock::now();
    m_drawCount = m_triCount = m_cullCount = 0;

    // Una sola regla de luz para todo el mundo: cada luz tiene su propio mapa de sombras y todo lo que hay en el mundo (relieve incluido) es obstáculo para todas.
    // El sol (o la luna) es direccional y está siempre: el suelo le tapa el paso, así que bajo tierra no llega y nada de la superficie atraviesa el suelo.
    // Bajo tierra, además, la lámpara o el cristal más cercano es una luz puntual de verdad: su sombra sale de su posición, no de donde esté el jugador.
    // Al cambiar de lámpara, la anterior se apaga y la nueva se enciende (unos instantes).
    const Lamp* want = nullptr;
    if (m_inCave) {
        const Lamp* nearest = nullptr;
        const Lamp* current = nullptr;
        for (const Lamp& lamp : m_lamps) {
            if (lamp.aura) continue;
            if (!nearest) nearest = &lamp;
            if (m_keyValid && std::fabs(lamp.position.x - m_keyPos.x) + std::fabs(lamp.position.y - m_keyPos.y) + std::fabs(lamp.position.z - m_keyPos.z) < 0.05f) current = &lamp;
        }
        want = nearest;
        if (current && nearest && current->distance <= nearest->distance * 1.3f + 1.5f) want = current; // no cambia de lámpara por una diferencia pequeña
    }
    constexpr float kLevelStep = 0.12f;
    if (want) {
        const bool same = m_keyValid && std::fabs(want->position.x - m_keyPos.x) + std::fabs(want->position.y - m_keyPos.y) + std::fabs(want->position.z - m_keyPos.z) < 0.05f;
        if (!m_keyValid) { m_keyPos = want->position; m_keyValid = true; }
        if (!same) {
            m_lampLevel -= kLevelStep;
            if (m_lampLevel <= 0.0f) { m_lampLevel = 0.0f; m_keyPos = want->position; }
        } else m_lampLevel += kLevelStep;
        if (m_keyPos.x == want->position.x && m_keyPos.y == want->position.y && m_keyPos.z == want->position.z) { m_keyReach = want->reach; m_keyColor = want->color; }
    } else m_lampLevel -= kLevelStep;
    m_lampLevel = (std::clamp)(m_lampLevel, 0.0f, 1.0f);
    m_caveBlend += ((want ? 1.0f : 0.0f) - m_caveBlend) * 0.10f;
    const bool lampMode = m_keyValid && m_lampLevel > 0.0f;
    const XMFLOAT4 keyPos = { 0.0f, 0.0f, 0.0f, 0.0f };
    m_shadowSkip = { 0.0f, 0.0f, 0.0f, -1.0f };
    {
        const float k = m_caveBlend;
        light.ambientSky = { light.ambientSky.x + (0.34f - light.ambientSky.x) * k, light.ambientSky.y + (0.33f - light.ambientSky.y) * k, light.ambientSky.z + (0.31f - light.ambientSky.z) * k };
        light.ambientGround = { light.ambientGround.x + (0.20f - light.ambientGround.x) * k, light.ambientGround.y + (0.19f - light.ambientGround.y) * k, light.ambientGround.z + (0.18f - light.ambientGround.z) * k };
    }
    const XMMATRIX lightMatrix = lightViewProj(light.lightDir, env.focus);
    const float lampReach = (std::max)(m_keyReach, 4.0f);
    m_lampLightValue = { 0.0f, 0.0f, 0.0f, 0.0f };
    if (lampMode) {
        const float cr = 0.5f + 0.5f * (std::min)(1.0f, m_keyColor.x), cg = 0.5f + 0.5f * (std::min)(1.0f, m_keyColor.y), cb = 0.5f + 0.5f * (std::min)(1.0f, m_keyColor.z);
        m_lampLightValue = { 0.95f * cr * m_lampLevel, 0.90f * cg * m_lampLevel, 0.80f * cb * m_lampLevel, lampReach };
        m_lampSourceValue = { m_keyPos.x, m_keyPos.y, m_keyPos.z, 1.0f };
        XMStoreFloat4x4(&m_lampMatrix, lampViewProj(m_keyPos, lampReach));
    }
    if (m_glow > 0.01f) { // la luz del pokémon con Bioluminiscencia (el acompañante) entra en las lámparas del shader
        const XMFLOAT3 glowAt = scene.companionLightPoint();
        m_lamps.insert(m_lamps.begin(), Lamp{ { glowAt.x, glowAt.y, glowAt.z }, 30.0f, { 1.00f * m_glow, 0.93f * m_glow, 0.80f * m_glow }, 0.0f, true });
        if (m_lamps.size() > static_cast<size_t>(kLamps)) m_lamps.resize(kLamps);
    }
    CrashUtil::stage("dibujo: constantes");
    updateFrame(context, light, view, lightMatrix, env, keyPos);

    ID3D11Buffer* buffers[2] = { m_objectBuffer.Get(), m_frameBuffer.Get() };
    context->VSSetConstantBuffers(0, 2, buffers);
    context->PSSetConstantBuffers(0, 2, buffers);

    CrashUtil::stage("dibujo: sombras");
    // 1. Mapa de sombras del sol o la luna, y el de la lámpara de la cueva cuando hay una: las dos luces ven todo lo cercano, relieve incluido.
    m_shadowSkip = { 0.0f, 0.0f, 0.0f, -1.0f };
    renderShadowMap(context, lightMatrix, 0, kShadowMapSize, true);
    if (lampMode) {
        m_shadowSkip = { m_keyPos.x, m_keyPos.y, m_keyPos.z, 1.0f }; // el cristal o la lámpara que da la luz no se tapa a sí mismo
        renderShadowMap(context, XMLoadFloat4x4(&m_lampMatrix), kShadowMapSize, kLampMapSize, false);
        m_shadowSkip = { 0.0f, 0.0f, 0.0f, -1.0f };
    }
    const auto perfShadow = PerfClock::now();
    const long long shadowDraws = m_drawCount, shadowTris = m_triCount;
    m_drawCount = m_triCount = 0;

    // 2. Cielo (cubre toda la pantalla; no usa la profundidad).
    context->IASetInputLayout(nullptr);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(m_skyVertexShader.Get(), nullptr, 0);
    context->PSSetShader(m_skyPixelShader.Get(), nullptr, 0);
    context->OMSetDepthStencilState(m_skyDepth.Get(), 0);
    context->Draw(3, 0);
    context->OMSetDepthStencilState(nullptr, 0);

    // 3. Relieve y objetos, iluminados por el sol o la luna y con las sombras del mapa.
    ID3D11ShaderResourceView* shadowSrv = m_shadowSrv.Get();
    ID3D11SamplerState* shadowSampler = m_shadowSampler.Get();
    context->PSSetShaderResources(0, 1, &shadowSrv);
    ID3D11SamplerState* modelSampler = m_modelSampler.Get();
    context->PSSetSamplers(0, 1, &shadowSampler);
    context->PSSetSamplers(1, 1, &modelSampler);
    context->IASetInputLayout(m_inputLayout.Get());
    context->VSSetShader(m_vertexShader.Get(), nullptr, 0);
    context->PSSetShader(m_pixelShader.Get(), nullptr, 0);

    CrashUtil::stage("dibujo: relieve");
    drawChunks(context, m_terrain, viewProj, kTerrainDrawRange);
    CrashUtil::stage("dibujo: galerías");
    drawChunks(context, m_cave, viewProj, kCaveDrawRange);
    drawChunks(context, m_skyBase, viewProj, kTerrainDrawRange);
    CrashUtil::stage("dibujo: objetos");
    drawAll(context, viewProj, false);

    CrashUtil::stage("dibujo: agua");
    // 4. El agua, translúcida, encima de todo lo anterior.
    drawWater(context, viewProj);

    CrashUtil::stage("dibujo: brillos");
    // 5. Brillos aditivos (rayo de captura, destellos).
    drawGlow(context, viewProj);

    // Medidas: cada 5 s una línea [PERF] en app.log (fps, tiempos de CPU de cada fase, dibujos y triángulos enviados, descartes).
    const auto perfEnd = PerfClock::now();
    const double now = std::chrono::duration<double>(perfEnd.time_since_epoch()).count();
    PerfStats& perf = m_perf;
    if (perf.lastFrame > 0.0) { const double frame = (now - perf.lastFrame) * 1000.0; perf.frameSum += frame; perf.frameMax = (std::max)(perf.frameMax, frame); }
    perf.lastFrame = now;
    ++perf.frames;
    perf.collectSum += perfMs(perfStart, perfCollected);
    perf.shadowSum += perfMs(perfCollected, perfShadow);
    perf.mainSum += perfMs(perfShadow, perfEnd);
    perf.collected += static_cast<long long>(m_draws.size());
    perf.shadowDraws += shadowDraws; perf.shadowTris += shadowTris;
    perf.mainDraws += m_drawCount; perf.mainTris += m_triCount; perf.culled += m_cullCount;
    perf.nodes += static_cast<long long>(scene.nodes.size());
    if (perf.lastLog == 0.0) perf.lastLog = now;
    if (now - perf.lastLog >= 5.0 && perf.frames > 1) {
        const double n = static_cast<double>(perf.frames);
        char text[512];
        std::snprintf(text, sizeof(text),
            "fps=%.1f frame=%.1fms (max %.1f) | cpu: recoger=%.2f sombras=%.2f pantalla=%.2f ms | por frame: lista=%lld sombras=%lld dib/%lldk tri, pantalla=%lld dib/%lldk tri, descartes=%lld | nodos=%lld",
            n / (now - perf.lastLog), perf.frameSum / (n - 1.0), perf.frameMax, perf.collectSum / n, perf.shadowSum / n, perf.mainSum / n,
            static_cast<long long>(perf.collected / perf.frames), static_cast<long long>(perf.shadowDraws / perf.frames), static_cast<long long>(perf.shadowTris / perf.frames / 1000),
            static_cast<long long>(perf.mainDraws / perf.frames), static_cast<long long>(perf.mainTris / perf.frames / 1000), static_cast<long long>(perf.culled / perf.frames),
            static_cast<long long>(perf.nodes / perf.frames));
        Logger::logInfo("PERF", text);
        perf = PerfStats();
        perf.lastFrame = now;
        perf.lastLog = now;
    }
}

void Renderer3D::cleanup() {
    m_draws.clear();
    m_models.clear();
    m_ballModels.clear();
    m_chestModels.clear();
    m_beam = {};
    m_modelSampler.Reset();
    m_additiveBlend.Reset();
    m_glowPixelShader.Reset();
    m_modelPixelShader.Reset();
    m_noCull.Reset();
    m_waterDepth.Reset();
    m_waterBlend.Reset();
    m_waterPixelShader.Reset();
    m_waterVertexShader.Reset();
    m_shadowRaster.Reset();
    m_shadowSampler.Reset();
    m_shadowSrv.Reset();
    m_shadowDsv.Reset();
    m_skyDepth.Reset();
    m_frameBuffer.Reset();
    m_objectBuffer.Reset();
    m_skyPixelShader.Reset();
    m_skyVertexShader.Reset();
    m_shadowVertexShader.Reset();
    m_inputLayout.Reset();
    m_pixelShader.Reset();
    m_vertexShader.Reset();
    m_sphere = {};
    m_dome = {};
    m_star = {};
    m_cube = {};
    m_island = {};
    m_rings.clear();
    m_cone = {};
    m_cylinder = {};
    m_ocean = {};
    m_water.clear();
    m_terrain.clear();
    m_cave.clear();
    m_caveWater.clear();
    m_worldBuilt = false;
}

// Poción que el jugador usa sobre su acompañante: el frasco (su modelo 3D) en la mano, el spray hacia el pokémon (que brilla mientras lo recibe) y el frasco
// que se encoge hasta desaparecer. 'hand' es el marco de la mano derecha del jugador (ver addPlayer).
void Renderer3D::addPotionFx(const Scene& scene, CXMMATRIX hand) {
    const Scene::PotionFx& fx = scene.potionFx;
    if (fx.time < 0.0f) return;
    const Companion& pet = scene.companion;
    const float t = fx.time / Scene::POTION_FX_TIME; // 0..1
    const float appear = (std::min)(t / 0.12f, 1.0f), vanish = (std::min)((1.0f - t) / 0.15f, 1.0f);
    const float fade = (std::min)(appear, vanish);   // el frasco crece al sacarlo y se encoge al guardarlo

    XMFLOAT3 grip;
    XMStoreFloat3(&grip, XMVector3TransformCoord(XMVectorZero(), hand));
    const float facing = scene.player.facing();
    const float sinF = std::sin(facing), cosF = std::cos(facing);
    const XMFLOAT3 nozzle = { grip.x + sinF * 0.14f, grip.y + 0.22f, grip.z + cosF * 0.14f }; // la boquilla, delante y arriba del puño

    if (fx.give) { // revivir: el objeto viaja de la mano al pokémon y desaparece al recibirlo (sin spray)
        const float tg = (fx.time - Scene::GIVE_FROM) / (Scene::GIVE_TO - Scene::GIVE_FROM);
        const XMFLOAT3 target = pet.center();
        const XMFLOAT3 start = { grip.x, grip.y + 0.12f, grip.z };
        const float f = (std::clamp)(tg, 0.0f, 1.0f), e = f * f * (3.0f - 2.0f * f);
        const float size = (fx.time < Scene::GIVE_TO ? (tg < 0.0f ? appear : 1.0f - 0.85f * e) : 0.0f);
        if (const RenderModel* model = m_models.get(m_device, fx.model); model && size > 0.01f) {
            const XMFLOAT3 c = model->center();
            const float k = ItemStyle::MEDICINE_HELD_HEIGHT * size / model->height();
            const XMFLOAT3 p = { start.x + (target.x - start.x) * e, start.y + (target.y - start.y) * e + 0.35f * std::sin(3.14159265f * e), start.z + (target.z - start.z) * e };
            const XMMATRIX world = XMMatrixTranslation(-c.x, -c.y, -c.z) * XMMatrixScaling(k, k, k) * XMMatrixRotationY(facing + ItemStyle::MEDICINE_FRONT_YAW + 6.0f * e) * XMMatrixTranslation(p.x, p.y, p.z);
            addModel(*model, world, { 1.0f, 1.0f, 1.0f, 0.0f }, ModelPose{}, false);
        }
        const float since = fx.time - Scene::GIVE_TO;
        if (since < 0.0f || since > 0.9f) return;
        const float env = 1.0f - since / 0.9f;
        const float g = Companion::SIZE * (1.0f + 0.15f * std::sin(fx.time * 14.0f));
        add(m_sphere, XMMatrixScaling(g, g, g) * XMMatrixTranslation(target.x, target.y, target.z), { fx.tint.x, fx.tint.y, fx.tint.z, 0.35f * env }, false, DrawKind::GLOW);
        for (int i = 0; i < 6; ++i) {
            const float h = std::fmod(since * 1.3f + static_cast<float>(i) / 6.0f, 1.0f), a = static_cast<float>(i) * 1.047f + fx.time, r = 0.04f * (1.0f - h);
            add(m_sphere, XMMatrixScaling(r, r, r) * XMMatrixTranslation(target.x + std::cos(a) * 0.35f, target.y - 0.2f + h * 0.8f, target.z + std::sin(a) * 0.35f), { fx.tint.x, fx.tint.y, fx.tint.z, 0.9f * env }, false, DrawKind::GLOW);
        }
        return;
    }

    if (const RenderModel* model = m_models.get(m_device, fx.model); model && fade > 0.01f) {
        const XMFLOAT3 c = model->center();
        const float k = ItemStyle::MEDICINE_HELD_HEIGHT * fade / model->height();
        const XMMATRIX world = XMMatrixTranslation(-c.x, -c.y, -c.z) * XMMatrixScaling(k, k, k) * XMMatrixRotationY(facing + ItemStyle::MEDICINE_FRONT_YAW) *
                               XMMatrixTranslation(grip.x, grip.y + 0.12f, grip.z);
        addModel(*model, world, { 1.0f, 1.0f, 1.0f, 0.0f }, ModelPose{}, false);
    }

    const float from = Scene::POTION_SPRAY_FROM / Scene::POTION_FX_TIME, to = Scene::POTION_SPRAY_TO / Scene::POTION_FX_TIME;
    if (t < from || t > to + 0.1f) return;
    const float envelope = (std::min)((t - from) / 0.08f, 1.0f) * (std::min)((to + 0.1f - t) / 0.1f, 1.0f); // el chorro arranca y se corta suave
    const XMFLOAT3 target = pet.center();
    const XMFLOAT3 tint = fx.tint;
    constexpr int PUFFS = 18;
    for (int i = 0; i < PUFFS; ++i) { // niebla del spray: gotas que salen de la boquilla y se abren hacia el pokémon
        const float f = std::fmod(fx.time * 2.4f + static_cast<float>(i) / PUFFS, 1.0f);
        const float a = static_cast<float>(i) * 2.399963f, spread = 0.16f * f;
        const float r = 0.03f + 0.07f * f;
        const XMFLOAT3 p = { nozzle.x + (target.x - nozzle.x) * f + std::cos(a) * spread, nozzle.y + (target.y - nozzle.y) * f + std::sin(a * 1.7f) * spread, nozzle.z + (target.z - nozzle.z) * f + std::sin(a) * spread };
        add(m_sphere, XMMatrixScaling(r, r, r) * XMMatrixTranslation(p.x, p.y, p.z), { tint.x, tint.y, tint.z, 0.75f * (1.0f - f) * envelope }, false, DrawKind::GLOW);
    }
    const float g = Companion::SIZE * (1.0f + 0.15f * std::sin(fx.time * 14.0f));
    add(m_sphere, XMMatrixScaling(g, g, g) * XMMatrixTranslation(target.x, target.y, target.z), { 0.4f, 1.0f, 0.6f, 0.30f * envelope }, false, DrawKind::GLOW); // el pokémon se cura
    for (int i = 0; i < 6; ++i) { // chispas verdes que suben
        const float f = std::fmod(fx.time * 1.3f + static_cast<float>(i) / 6.0f, 1.0f), a = static_cast<float>(i) * 1.047f + fx.time;
        const float r = 0.04f * (1.0f - f);
        add(m_sphere, XMMatrixScaling(r, r, r) * XMMatrixTranslation(target.x + std::cos(a) * 0.35f, target.y - 0.2f + f * 0.8f, target.z + std::sin(a) * 0.35f), { 0.5f, 1.0f, 0.65f, 0.9f * envelope }, false, DrawKind::GLOW);
    }
}
