#pragma once
// Portación a C++ de los shaders HLSL de renderer3D.cpp (kShaderCode). Misma matemática, mismos registros de constantes y mismos
// nombres de punto de entrada. SI SE CAMBIA EL HLSL, HAY QUE CAMBIAR AQUÍ TAMBIÉN (lo vigila tools/check_shaders.py en CI).
//
// Cbuffer Object (b0, 40 floats):  WorldViewProj 0, World 16, Tint 32, Fade 36
// Cbuffer Frame  (b1, 152 floats): InvSky 0, LightViewProj 16, LightDir 32, LightColor 36, AmbientSky 40, AmbientGround 44, SunDir 48,
//   MoonDir 52, SkyZenith 56, SkyHorizon 60, SkyParams 64, ShadowParams 68, CameraPos 72, Env 76, FogColor 80, LampPos[8] 84, LampColor[8] 116, KeyPos 148
// Las matrices llegan transpuestas: mul(v, M) = producto escalar de v con cada grupo de 4 floats.
#include <cmath>
#include <cstdint>
#include <cstring>
#include "softTypes.hpp"
#include "softVec.hpp"

namespace SoftShaders {
    using namespace SoftMath;

    namespace Obj { constexpr int WVP = 0, WORLD = 16, TINT = 32, FADE = 36, FLOATS = 40; }
    namespace Frm {
        constexpr int INV_SKY = 0, LIGHT_VP = 16, LIGHT_DIR = 32, LIGHT_COLOR = 36, AMBIENT_SKY = 40, AMBIENT_GROUND = 44, SUN_DIR = 48, MOON_DIR = 52,
                      SKY_ZENITH = 56, SKY_HORIZON = 60, SKY_PARAMS = 64, SHADOW_PARAMS = 68, CAMERA_POS = 72, ENV = 76, FOG_COLOR = 80, LAMP_POS = 84,
                      LAMP_COLOR = 116, KEY_POS = 148, LAMP_VP = 152, LAMP_LIGHT = 168, LAMP_SRC = 172, ATLAS = 176, FLOATS = 180;
    }
    constexpr int MODEL_UV_VARYING = 6; // col.xy dentro de los varying de los objetos iluminados

    inline void mulRow(const float* m, float x, float y, float z, float w, float* out) {
        for (int i = 0; i < 4; ++i) out[i] = x * m[4 * i] + y * m[4 * i + 1] + z * m[4 * i + 2] + w * m[4 * i + 3];
    }
    inline V3 mul3(const float* m, V3 v) {
        return { v.x * m[0] + v.y * m[1] + v.z * m[2], v.x * m[4] + v.y * m[5] + v.z * m[6], v.x * m[8] + v.y * m[9] + v.z * m[10] };
    }
    inline V3 f3(const float* f, int o) { return { f[o], f[o + 1], f[o + 2] }; }

    // ---- texturas ------------------------------------------------------------------------------------------------------------------
    inline void sampleTexture(const Env& e, float u, float v, float* rgb) {
        const SoftTexture& t = *e.texture;
        const int level = static_cast<int>(clampf(std::floor(e.lod + 0.5f), 0.0f, static_cast<float>(t.mips.size() - 1)));
        const int w = (std::max)(1, t.width >> level), h = (std::max)(1, t.height >> level);
        const uint32_t* px = t.mips[level].data();
        const float fx = u * w - 0.5f, fy = v * h - 0.5f;
        const int x0 = static_cast<int>(std::floor(fx)), y0 = static_cast<int>(std::floor(fy));
        const float ax = fx - x0, ay = fy - y0;
        auto addr = [&](int i, int n) { return e.wrap ? ((i % n) + n) % n : (i < 0 ? 0 : (i >= n ? n - 1 : i)); };
        const int xs[2] = { addr(x0, w), addr(x0 + 1, w) }, ys[2] = { addr(y0, h), addr(y0 + 1, h) };
        const uint32_t c[4] = { px[ys[0] * w + xs[0]], px[ys[0] * w + xs[1]], px[ys[1] * w + xs[0]], px[ys[1] * w + xs[1]] };
        const float wt[4] = { (1 - ax) * (1 - ay), ax * (1 - ay), (1 - ax) * ay, ax * ay };
        for (int ch = 0; ch < 3; ++ch) {
            const int s = ch * 8;
            rgb[ch] = (((c[0] >> s) & 255) * wt[0] + ((c[1] >> s) & 255) * wt[1] + ((c[2] >> s) & 255) * wt[2] + ((c[3] >> s) & 255) * wt[3]) * (1.0f / 255.0f);
        }
    }

    // SampleCmpLevelZero con filtro bilineal: fracción de las 4 muestras más cercanas con (profundidad <= almacenada).
    inline float sampleShadow(const SoftDepthMap& m, float u, float v, float depth) {
        const float fx = u * m.width - 0.5f, fy = v * m.height - 0.5f;
        const int x0 = static_cast<int>(std::floor(fx)), y0 = static_cast<int>(std::floor(fy));
        const float ax = fx - x0, ay = fy - y0;
        const float a = depth <= m.at(x0, y0) ? 1.0f : 0.0f, b = depth <= m.at(x0 + 1, y0) ? 1.0f : 0.0f;
        const float c = depth <= m.at(x0, y0 + 1) ? 1.0f : 0.0f, d = depth <= m.at(x0 + 1, y0 + 1) ? 1.0f : 0.0f;
        return (a * (1 - ax) + b * ax) * (1 - ay) + (c * (1 - ax) + d * ax) * ay;
    }

    // Fracción de luz que llega a un punto desde una luz con su propio mapa de sombras. 'vp' = matriz de esa luz; 'point' = luz puntual (perspectiva).
    inline float shadowFrom(const SoftDepthMap* map, const float* f, const float* vp, bool point, V3 wpos, V3 n, float ndl) {
        const float* atlas = f + Frm::ATLAS; // un solo mapa con dos zonas: sol/luna a la izquierda, lámpara a la derecha
        const float sp[4] = { f[Frm::SHADOW_PARAMS], f[Frm::SHADOW_PARAMS + 1], f[Frm::SHADOW_PARAMS + 2], f[Frm::SHADOW_PARAMS + 3] };
        float lp[4];
        const float off = sp[1] * (1.0f + 3.0f * (1.0f - ndl)); // con luz rasante el desplazamiento por la normal crece
        mulRow(vp, wpos.x + n.x * off, wpos.y + n.y * off, wpos.z + n.z * off, 1.0f, lp);
        if (lp[3] <= 0.0001f) return 1.0f; // detrás de la luz puntual
        lp[0] /= lp[3]; lp[1] /= lp[3]; lp[2] /= lp[3]; // proyección en perspectiva (luz puntual); en la direccional w vale 1
        const float u = lp[0] * 0.5f + 0.5f, v = lp[1] * -0.5f + 0.5f;
        const float depth = lp[2] - sp[2] * (point ? 6.0f : 1.0f);
        if (u < 0.0f || u > 1.0f || v < 0.0f || v > 1.0f || lp[2] > 1.0f || !map) return 1.0f;
        const float texel = point ? sp[3] * sp[0] : sp[0];
        const float scaleU = point ? atlas[1] : atlas[0], offsetU = point ? atlas[3] : 0.0f, scaleV = point ? atlas[2] : 1.0f;
        float sum = 0.0f;
        for (int y = 0; y <= 1; ++y) // 2x2 lecturas separadas un texel (más ancho que el bilineal de una sola): penumbra suave sin dientes
            for (int x = 0; x <= 1; ++x) sum += sampleShadow(*map, (u + (x - 0.5f) * 2.0f * texel) * scaleU + offsetU, (v + (y - 0.5f) * 2.0f * texel) * scaleV, depth);
        const float edge = maxf(std::fabs(u * 2.0f - 1.0f), std::fabs(v * 2.0f - 1.0f));
        return lerp(sum * 0.25f, 1.0f, smoothstep(0.80f, 1.0f, edge)); // la sombra se funde hacia el borde del mapa
    }

    // El sol o la luna: luz direccional con su mapa. Bajo tierra el suelo la tapa solo.
    inline float shadowFactor(const Env& e, V3 wpos, V3 n, float ndl) { return shadowFrom(e.shadow, e.frame, e.frame + Frm::LIGHT_VP, false, wpos, n, ndl); }

    // La lámpara o el cristal más cercano (luz puntual con su propio mapa): luz que llega al punto.
    inline V3 lampLight(const Env& e, V3 wpos, V3 n) {
        const float* f = e.frame;
        const float reach = f[Frm::LAMP_LIGHT + 3];
        if (reach <= 0.0f) return { 0.0f, 0.0f, 0.0f };
        const V3 d = V3{ f[Frm::LAMP_SRC], f[Frm::LAMP_SRC + 1], f[Frm::LAMP_SRC + 2] } - wpos;
        const float dist = length(d);
        float strength = saturate(1.0f - dist / reach);
        strength *= strength;
        const float ndl = saturate(dot(n, d * (1.0f / maxf(dist, 0.001f))));
        if (ndl <= 0.0f || strength <= 0.0f) return { 0.0f, 0.0f, 0.0f };
        return f3(f, Frm::LAMP_LIGHT) * (ndl * strength * shadowFrom(e.shadow, f, f + Frm::LAMP_VP, true, wpos, n, ndl));
    }

    // Dirección hacia la luz que proyecta sombras y su fuerza: el sol y la luna son direccionales; una lámpara es puntual y se apaga con la distancia.
    inline V3 toLight(const Env& e, V3 wpos, float& strength) {
        const float* f = e.frame;
        strength = 1.0f;
        const float reach = f[Frm::KEY_POS + 3];
        if (reach <= 0.0f) return f3(f, Frm::LIGHT_DIR);
        const V3 d = V3{ f[Frm::KEY_POS], f[Frm::KEY_POS + 1], f[Frm::KEY_POS + 2] } - wpos;
        const float dist = length(d);
        strength = saturate(1.0f - dist / reach);
        strength *= strength;
        return d * (1.0f / maxf(dist, 0.001f));
    }

    inline V3 applyEnv(const Env& e, V3 color, V3 wpos) {
        const float* f = e.frame;
        const float dist = length(wpos - f3(f, Frm::CAMERA_POS));
        const float torch = saturate(1.0f - dist / 28.0f);
        V3 gain = V3{ 1, 1, 1 } * (torch * torch + 0.03f);
        V3 aura = { 0, 0, 0 };
        for (int i = 0; i < 8; ++i) {
            const float* lp = f + Frm::LAMP_POS + 4 * i;
            if (lp[3] <= 0.01f) continue;
            const float* lc = f + Frm::LAMP_COLOR + 4 * i;
            const float l = saturate(1.0f - length(wpos - V3{ lp[0], lp[1], lp[2] }) / maxf(lp[3], 0.01f));
            const V3 add = V3{ lc[0], lc[1], lc[2] } * (l * l);
            if (lc[3] > 0.5f) aura += add; else gain += add;
        }
        const float envX = f[Frm::ENV], envY = f[Frm::ENV + 1], envZ = f[Frm::ENV + 2];
        color *= lerp(V3{ 1, 1, 1 }, gain, envX);
        color += aura * (color * 2.0f + 0.22f);
        float fog = 1.0f - std::exp(-dist * envY);
        if (envZ > 0.5f) fog = maxf(fog, smoothstep(7.0f, 20.0f, dist));
        fog *= 1.0f - saturate(maxf(aura.x, maxf(aura.y, aura.z)) * 1.5f);
        return lerp(color, f3(f, Frm::FOG_COLOR), saturate(fog));
    }

    inline void put(float* out, V3 c, float a) { out[0] = c.x; out[1] = c.y; out[2] = c.z; out[3] = a; }

    // ---- objetos iluminados ---------------------------------------------------------------------------------------------------------
    inline void VS(const Env& e, const uint8_t* vtx, uint32_t, VsOut& o) {
        float v[10];
        std::memcpy(v, vtx, sizeof(v));
        mulRow(e.object + Obj::WVP, v[0], v[1], v[2], 1.0f, o.pos);
        float w[4];
        mulRow(e.object + Obj::WORLD, v[0], v[1], v[2], 1.0f, w);
        const V3 n = mul3(e.object + Obj::WORLD, { v[3], v[4], v[5] });
        o.var[0] = n.x; o.var[1] = n.y; o.var[2] = n.z;
        o.var[3] = w[0]; o.var[4] = w[1]; o.var[5] = w[2];
        o.var[6] = v[6]; o.var[7] = v[7]; o.var[8] = v[8]; o.var[9] = v[9];
    }

    inline void VS_SHADOW(const Env& e, const uint8_t* vtx, uint32_t, VsOut& o) {
        float v[3];
        std::memcpy(v, vtx, sizeof(v));
        mulRow(e.object + Obj::WVP, v[0], v[1], v[2], 1.0f, o.pos);
    }

    inline bool PS(const Env& e, const float* in, float, float, float* out) {
        const float* f = e.frame; const float* ob = e.object;
        const V3 n = normalize({ in[0], in[1], in[2] });
        const V3 wpos = { in[3], in[4], in[5] };
        float strength;
        const float ndl = saturate(dot(n, toLight(e, wpos, strength)));
        const float diffuse = ndl * strength;
        const float lit = ndl > 0.0f ? shadowFactor(e, wpos, n, ndl) : 0.0f;
        const V3 ambient = lerp(f3(f, Frm::AMBIENT_GROUND), f3(f, Frm::AMBIENT_SKY), n.y * 0.5f + 0.5f);
        const V3 col = { in[6], in[7], in[8] };
        const V3 tint = f3(ob, Obj::TINT);
        const V3 albedo = lerp(col, col * tint, in[9]);
        const V3 shaded = albedo * (ambient + f3(f, Frm::LIGHT_COLOR) * (diffuse * lit) + lampLight(e, wpos, n));
        put(out, applyEnv(e, saturate(lerp(shaded, albedo, ob[Obj::TINT + 3])), wpos), 1.0f);
        return true;
    }

    inline bool PS_MODEL(const Env& e, const float* in, float fx, float fy, float* out) {
        const float* f = e.frame; const float* ob = e.object;
        const float fade = ob[Obj::FADE];
        if (fade < 0.999f) { // fundido entre niveles de detalle: trama de puntos ordenada
            const float t = frac(52.9829189f * frac(fx * 0.06711056f + fy * 0.00583715f));
            const float c = ob[Obj::FADE + 1] > 0.5f ? t - fade : fade - t;
            if (c < 0.0f) return false;
        }
        const V3 n = normalize({ in[0], in[1], in[2] });
        const V3 wpos = { in[3], in[4], in[5] };
        float strength;
        const float ndl = saturate(dot(n, toLight(e, wpos, strength)));
        const float diffuse = ndl * strength;
        const float lit = ndl > 0.0f ? shadowFactor(e, wpos, n, ndl) : 0.0f;
        const V3 ambient = lerp(f3(f, Frm::AMBIENT_GROUND), f3(f, Frm::AMBIENT_SKY), n.y * 0.5f + 0.5f);
        float t[3] = { 1, 1, 1 };
        if (e.texture) sampleTexture(e, in[6], in[7], t);
        const V3 tex = { t[0], t[1], t[2] };
        const float redness = saturate((tex.x - maxf(tex.y, tex.z)) * 3.0f) * in[8];
        const V3 tint = f3(ob, Obj::TINT);
        const V3 albedo = lerp(tex, tint * saturate(tex.x * 1.1f + 0.05f), redness);
        const V3 shaded = albedo * (ambient + f3(f, Frm::LIGHT_COLOR) * (diffuse * lit) + lampLight(e, wpos, n));
        put(out, applyEnv(e, saturate(lerp(shaded, albedo, ob[Obj::TINT + 3])), wpos), 1.0f);
        return true;
    }

    inline bool PS_GLOW(const Env& e, const float* in, float, float, float* out) {
        const V3 v = normalize(f3(e.frame, Frm::CAMERA_POS) - V3{ in[3], in[4], in[5] });
        const float rim = std::pow(1.0f - saturate(std::fabs(dot(normalize({ in[0], in[1], in[2] }), v))), 1.5f);
        const float k = in[6] * (0.55f + 0.9f * rim);
        const float* t = e.object + Obj::TINT;
        put(out, V3{ t[0], t[1], t[2] } * (t[3] * k), 1.0f);
        return true;
    }

    // ---- cielo --------------------------------------------------------------------------------------------------------------------------
    inline void VS_SKY(const Env&, const uint8_t*, uint32_t id, VsOut& o) {
        const float x = id == 2 ? 3.0f : -1.0f, y = id == 1 ? 3.0f : -1.0f;
        o.pos[0] = x; o.pos[1] = y; o.pos[2] = 1.0f; o.pos[3] = 1.0f;
        o.var[0] = x; o.var[1] = y;
    }

    inline float hash21(V2 p) {
        p = frac(p * V2{ 123.34f, 456.21f });
        const float d = dot(p, p + 45.32f);
        p.x += d; p.y += d;
        return frac(p.x * p.y);
    }

    inline bool PS_SKY(const Env& e, const float* in, float, float, float* out) {
        const float* f = e.frame;
        float w[4];
        mulRow(f + Frm::INV_SKY, in[0], in[1], 1.0f, 1.0f, w);
        const V3 dir = normalize(V3{ w[0], w[1], w[2] } * (1.0f / w[3]));
        const float* sp = f + Frm::SKY_PARAMS;
        const float up = saturate(dir.y);
        V3 sky = lerp(f3(f, Frm::SKY_HORIZON), f3(f, Frm::SKY_ZENITH), std::pow(up, 0.55f));
        const V3 sun3 = f3(f, Frm::SUN_DIR);
        const float sunDot = dot(dir, sun3);
        sky += V3{ 0.95f, 0.42f, 0.12f } * (sp[1] * std::pow(saturate(sunDot), 5.0f) * (1.0f - up));

        const float stars = sp[0] * smoothstep(0.0f, 0.15f, dir.y);
        if (stars > 0.01f) {
            const V2 uv = V2{ atan2f(dir.y, dir.x) + sp[2], asinf(clampf(dir.z, -1.0f, 1.0f)) } * 70.0f;
            const V2 cell = floor2(uv);
            const V2 fr = frac(uv) - V2{ 0.5f, 0.5f };
            const float h = hash21(cell);
            if (h > 0.965f) {
                const V2 jitter = V2{ hash21(cell + 7.1f) - 0.5f, hash21(cell + 3.7f) - 0.5f } * 0.5f;
                const float size = lerp(0.10f, 0.22f, hash21(cell + 1.3f));
                const float star = 1.0f - smoothstep(0.0f, size, length(fr - jitter));
                const float twinkle = 0.75f + 0.25f * std::sin(sp[3] * 3.0f + h * 100.0f);
                sky += V3{ 0.95f, 0.97f, 1.0f } * (star * twinkle * stars);
            }
        }

        const float above = smoothstep(-0.02f, 0.03f, dir.y);
        const float sun = smoothstep(0.99880f, 0.99925f, sunDot);
        sky += V3{ 1.6f, 1.45f, 1.1f } * (above * sun);
        sky += V3{ 1.0f, 0.85f, 0.6f } * (above * std::pow(saturate(sunDot), 48.0f) * 0.30f * saturate(sun3.y * 4.0f + 0.4f));

        const V3 moon3 = f3(f, Frm::MOON_DIR);
        const float moonDot = dot(dir, moon3);
        const float moon = smoothstep(0.99900f, 0.99935f, moonDot);
        sky = lerp(sky, V3{ 0.92f, 0.94f, 1.0f }, above * moon * saturate(moon3.y * 6.0f + 0.5f));
        sky += V3{ 0.7f, 0.8f, 1.0f } * (above * std::pow(saturate(moonDot), 220.0f) * 0.25f * saturate(moon3.y * 4.0f));

        sky = lerp(sky, f3(f, Frm::FOG_COLOR), f[Frm::ENV + 2]);
        sky = sky * (1.0f - f[Frm::ENV] * 0.97f);
        put(out, saturate(sky), 1.0f);
        return true;
    }

    // ---- agua ---------------------------------------------------------------------------------------------------------------------------
    inline float waveHeight(V2 p, float kind, float t) {
        const float amp = kind > 7.5f ? 0.02f : kind < 0.5f ? 0.22f : kind < 1.5f ? 0.05f : kind < 2.5f ? 0.09f : kind < 3.5f ? 0.02f : 0.10f;
        const float h = std::sin(dot(p, V2{ 0.55f, 0.35f }) + t * 1.3f) * 0.6f + std::sin(dot(p, V2{ -0.31f, 0.72f }) + t * 1.7f) * 0.3f +
                        std::sin(dot(p, V2{ 1.10f, -0.40f }) + t * 2.3f) * 0.1f;
        return h * amp;
    }

    inline void VS_WATER(const Env& e, const uint8_t* vtx, uint32_t, VsOut& o) {
        float v[10];
        std::memcpy(v, vtx, sizeof(v));
        const float* f = e.frame;
        const float kind = std::floor(v[9] + 0.5f);
        const bool sea = kind < 0.5f || (kind > 4.5f && kind < 5.5f);
        const float tide = sea ? f[Frm::CAMERA_POS + 3] : 0.0f;
        float py = v[1] + tide + waveHeight({ v[0], v[2] }, kind > 5.5f ? 3.0f : kind > 4.5f ? 0.0f : kind, f[Frm::SKY_PARAMS + 3]);
        mulRow(e.object + Obj::WVP, v[0], py, v[2], 1.0f, o.pos);
        o.var[0] = v[0]; o.var[1] = py; o.var[2] = v[2];
        o.var[3] = v[3] + tide; o.var[4] = v[4]; o.var[5] = v[5];
        o.var[6] = kind;
    }

    inline float lavaHash(V2 p) { return frac(std::sin(dot(p, V2{ 127.1f, 311.7f })) * 43758.5453f); }
    inline float lavaNoise(V2 p) {
        const V2 i = floor2(p); V2 fr = frac(p);
        fr = fr * fr * V2{ 3.0f - 2.0f * fr.x, 3.0f - 2.0f * fr.y };
        const float a = lerp(lavaHash(i), lavaHash(i + V2{ 1, 0 }), fr.x), b = lerp(lavaHash(i + V2{ 0, 1 }), lavaHash(i + V2{ 1, 1 }), fr.x);
        return lerp(a, b, fr.y);
    }
    inline V2 lavaCells(V2 p) {
        const V2 i = floor2(p), fr = frac(p);
        float d1 = 8.0f, d2 = 8.0f;
        for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x) {
                const V2 g = { static_cast<float>(x), static_cast<float>(y) };
                const V2 o = { lavaHash(i + g), lavaHash(i + g + 17.31f) };
                const float d = length(g + o - fr);
                if (d < d1) { d2 = d1; d1 = d; } else if (d < d2) d2 = d;
            }
        return { d1, d2 - d1 };
    }
    inline V2 causticPoint(V2 cell, float t) {
        const V2 h = { lavaHash(cell), lavaHash(cell + 17.31f) };
        return { 0.5f + 0.38f * sinf(t * 0.55f + 6.2831f * h.x), 0.5f + 0.38f * sinf(t * 0.55f + 6.2831f * h.y) };
    }
    inline float caustic(V2 p, float t) {
        const V2 i = floor2(p), fr = frac(p);
        float d1 = 8.0f, d2 = 8.0f;
        for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x) {
                const V2 g = { static_cast<float>(x), static_cast<float>(y) };
                const float d = length(g + causticPoint(i + g, t) - fr);
                if (d < d1) { d2 = d1; d1 = d; } else if (d < d2) d2 = d;
            }
        return 1.0f - smoothstep(0.0f, 0.11f, d2 - d1);
    }

    inline bool PS_WATER(const Env& e, const float* in, float, float, float* out) {
        const float* f = e.frame;
        const V3 wpos = { in[0], in[1], in[2] };
        const float kind = in[6];
        const float k = std::floor(kind + 0.5f);
        const V2 pxz = { wpos.x, wpos.z };
        const bool open = k > 4.5f && k < 5.5f, cloud = k > 5.5f && k < 6.5f, lava = k > 6.5f && k < 7.5f, hot = k > 7.5f;
        if (open && length(pxz) - (f[Frm::ENV + 3] - 8.0f) < 0.0f) return false;
        const float t = f[Frm::SKY_PARAMS + 3];
        const float kk = (cloud || lava) ? 3.0f : open ? 0.0f : k;
        const float eps = 0.35f;
        const float h0 = waveHeight(pxz, kk, t), hx = waveHeight(pxz + V2{ eps, 0 }, kk, t), hz = waveHeight(pxz + V2{ 0, eps }, kk, t);
        const V3 n = normalize({ -(hx - h0) / eps * 2.5f, 1.0f, -(hz - h0) / eps * 2.5f });
        const V3 v = normalize(f3(f, Frm::CAMERA_POS) - wpos);
        const float depth = in[3];
        const V2 flow = { in[4], in[5] };
        const V3 lightDir = f3(f, Frm::LIGHT_DIR);

        if (lava) {
            const float cool = saturate((kind - 7.0f) / 0.45f);
            V2 q = pxz * 0.22f;
            const V2 warp = { lavaNoise(q * 0.7f + t * 0.03f) - 0.5f, lavaNoise(q * 0.7f + (31.0f - t * 0.03f)) - 0.5f };
            q = q + warp * 1.6f;
            const V2 cell = lavaCells(q * 1.1f);
            const float vein = 1.0f - smoothstep(0.02f, 0.20f + 0.10f * (1.0f - cool), cell.y);
            const float mottle = lavaNoise(q * 3.1f + 7.0f) * 0.6f + lavaNoise(q * 7.3f) * 0.4f;
            const float heat = saturate(vein * (0.65f + 0.55f * mottle) * (1.0f - 0.85f * cool) + (1.0f - cool) * 0.28f * smoothstep(0.45f, 0.9f, mottle));
            const V3 crust = lerp(V3{ 0.07f, 0.035f, 0.03f }, V3{ 0.20f, 0.06f, 0.03f }, mottle);
            V3 ember = lerp(V3{ 0.62f, 0.10f, 0.02f }, V3{ 0.98f, 0.38f, 0.05f }, smoothstep(0.2f, 0.6f, heat));
            ember = lerp(ember, V3{ 1.0f, 0.68f, 0.20f }, smoothstep(0.7f, 1.0f, heat));
            const V3 lc = lerp(crust, ember, smoothstep(0.08f, 0.5f, heat));
            const float glow = 0.55f + 0.9f * heat * (1.0f - 0.7f * cool) + 0.08f * std::sin(t * 1.3f + mottle * 9.0f);
            const float alpha = 1.0f - smoothstep(0.80f, 1.0f, cool);
            put(out, applyEnv(e, lc * 0.25f, wpos) + lc * glow, alpha);
            return true;
        }
        V3 shallow, deep; float full;
        if (hot)                    { shallow = { 0.58f, 0.90f, 0.86f }; deep = { 0.16f, 0.60f, 0.64f }; full = 2.0f; }
        else if (cloud)             { shallow = { 0.93f, 0.96f, 1.0f };  deep = { 0.60f, 0.73f, 0.95f }; full = 2.0f; }
        else if (k < 0.5f || open)  { shallow = { 0.30f, 0.80f, 0.84f }; deep = { 0.03f, 0.18f, 0.42f }; full = 7.0f; }
        else if (k < 1.5f)          { shallow = { 0.38f, 0.74f, 0.74f }; deep = { 0.10f, 0.36f, 0.52f }; full = 4.5f; }
        else if (k < 2.5f)          { shallow = { 0.30f, 0.68f, 0.74f }; deep = { 0.06f, 0.28f, 0.46f }; full = 8.0f; }
        else if (k < 3.5f)          { shallow = { 0.30f, 0.46f, 0.16f }; deep = { 0.10f, 0.24f, 0.10f }; full = 2.0f; }
        else                        { shallow = { 0.80f, 0.92f, 0.96f }; deep = { 0.45f, 0.70f, 0.85f }; full = 3.0f; }
        const float tdep = saturate(depth / full);
        const V3 base = lerp(shallow, deep, std::sqrt(tdep));
        float alpha = cloud ? lerp(0.55f, 0.88f, std::sqrt(tdep)) : (k > 2.5f && k < 3.5f) ? lerp(0.55f, 0.92f, tdep) : (k > 3.5f && k < 4.5f) ? 0.85f
                    : lerp(0.28f, 1.0f, smoothstep(0.0f, (k < 0.5f || open) ? 11.0f : 9.0f, depth));
        alpha *= smoothstep(0.0f, 0.25f, depth);
        if (open) alpha = 1.0f;

        const float diff = saturate(dot(n, lightDir));
        V3 color = base * (f3(f, Frm::AMBIENT_SKY) + f3(f, Frm::LIGHT_COLOR) * (diff * 0.8f));
        const float fres = 0.04f + 0.70f * std::pow(1.0f - saturate(dot(n, v)), 4.0f);
        color = lerp(color, f3(f, Frm::SKY_HORIZON) * 0.9f + f3(f, Frm::AMBIENT_SKY) * 0.2f, fres);
        const float spec = std::pow(saturate(dot(reflect(-lightDir, n), v)), 90.0f);
        color += f3(f, Frm::LIGHT_COLOR) * (spec * ((k > 2.5f && k < 3.5f) ? 0.2f : 1.2f));

        float foam = 0.0f;
        if (k < 2.5f) {
            const float edge = 1.0f - smoothstep(0.0f, 0.5f, depth);
            const float wob = 0.5f + 0.5f * std::sin(t * 1.8f + pxz.x * 0.9f + pxz.y * 0.7f);
            foam = edge * (0.4f + 0.6f * wob);
        }
        const float speed = length(flow);
        if (speed > 0.05f) {
            const V2 d = flow * (1.0f / speed);
            const float s = std::sin(dot(pxz, d) * 2.6f - t * speed * 4.0f + std::sin(dot(pxz, V2{ -d.y, d.x }) * 1.7f) * 1.3f);
            foam += saturate(s - 0.7f) * 0.5f * saturate(speed);
        }
        if (k > 3.5f && k < 4.5f) foam += 0.5f + 0.4f * std::sin(pxz.x * 2.1f + pxz.y * 3.0f - t * 9.0f);
        color = lerp(color, V3{ 0.95f, 0.98f, 1.0f }, saturate(foam) * 0.85f);
        alpha = saturate(alpha + foam * 0.5f + fres * 0.25f);
        if (!(k > 3.5f && k < 4.5f)) {
            const V2 cp = pxz * (cloud ? 0.18f : 0.32f) + V2{ sinf(t * 0.21f + pxz.y * 0.05f), cosf(t * 0.17f + pxz.x * 0.05f) } * 0.6f;
            const float ln = caustic(cp, t) * 0.7f + caustic(cp * 1.9f + 3.7f, t * 1.3f) * 0.3f;
            const float shine = saturate(dot(n, lightDir)) * 0.5f + 0.5f;
            const float k2 = ln * (cloud ? 0.25f : 0.5f) * shine * (1.0f - 0.5f * saturate(fres));
            color = lerp(color, V3{ 1, 1, 1 }, k2);
            alpha = saturate(alpha + k2 * 0.35f);
        }
        put(out, applyEnv(e, color, wpos), alpha);
        return true;
    }

    // ---- tablas de puntos de entrada -----------------------------------------------------------------------------------------------------
    struct VsEntry { const char* name; VsFn fn; };
    struct PsEntry { const char* name; PsFn fn; bool usesTexture; };

    inline const VsEntry* findVs(const char* name) {
        static const VsEntry table[] = { { "VS", &VS }, { "VS_SHADOW", &VS_SHADOW }, { "VS_SKY", &VS_SKY }, { "VS_WATER", &VS_WATER } };
        for (const VsEntry& e : table) if (std::strcmp(e.name, name) == 0) return &e;
        return nullptr;
    }
    inline const PsEntry* findPs(const char* name) {
        static const PsEntry table[] = { { "PS", &PS, false }, { "PS_MODEL", &PS_MODEL, true }, { "PS_GLOW", &PS_GLOW, false },
                                         { "PS_SKY", &PS_SKY, false }, { "PS_WATER", &PS_WATER, false } };
        for (const PsEntry& e : table) if (std::strcmp(e.name, name) == 0) return &e;
        return nullptr;
    }
}
