#pragma once
// Matemática mínima de vectores para los shaders portados a C++ (equivalente a float2/float3/float4 de HLSL).
#include <algorithm>
#include <cmath>

namespace SoftMath {
    struct V2 { float x, y; };
    struct V3 { float x, y, z; };
    struct V4 { float x, y, z, w; };

    inline V2 operator+(V2 a, V2 b) { return { a.x + b.x, a.y + b.y }; }
    inline V2 operator-(V2 a, V2 b) { return { a.x - b.x, a.y - b.y }; }
    inline V2 operator*(V2 a, float s) { return { a.x * s, a.y * s }; }
    inline V2 operator*(V2 a, V2 b) { return { a.x * b.x, a.y * b.y }; }
    inline V2 operator+(V2 a, float s) { return { a.x + s, a.y + s }; }
    inline V3 operator+(V3 a, V3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
    inline V3 operator-(V3 a, V3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
    inline V3 operator*(V3 a, V3 b) { return { a.x * b.x, a.y * b.y, a.z * b.z }; }
    inline V3 operator*(V3 a, float s) { return { a.x * s, a.y * s, a.z * s }; }
    inline V3 operator*(float s, V3 a) { return { a.x * s, a.y * s, a.z * s }; }
    inline V3 operator+(V3 a, float s) { return { a.x + s, a.y + s, a.z + s }; }
    inline V3 operator-(V3 a) { return { -a.x, -a.y, -a.z }; }
    inline V3& operator+=(V3& a, V3 b) { a = a + b; return a; }
    inline V3& operator*=(V3& a, V3 b) { a = a * b; return a; }

    inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
    inline float saturate(float v) { return clampf(v, 0.0f, 1.0f); }
    inline V3 saturate(V3 v) { return { saturate(v.x), saturate(v.y), saturate(v.z) }; }
    inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
    inline V3 lerp(V3 a, V3 b, float t) { return { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t }; }
    inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    inline float dot(V2 a, V2 b) { return a.x * b.x + a.y * b.y; }
    inline float length(V3 a) { return std::sqrt(dot(a, a)); }
    inline float length(V2 a) { return std::sqrt(dot(a, a)); }
    inline V3 normalize(V3 a) { const float l = length(a); return l > 0.0f ? a * (1.0f / l) : a; }
    inline float frac(float v) { return v - std::floor(v); }
    inline V2 frac(V2 v) { return { frac(v.x), frac(v.y) }; }
    inline V2 floor2(V2 v) { return { std::floor(v.x), std::floor(v.y) }; }
    inline float smoothstep(float a, float b, float x) { const float t = saturate((x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); }
    inline V3 reflect(V3 i, V3 n) { return i - n * (2.0f * dot(i, n)); }
    inline float maxf(float a, float b) { return a > b ? a : b; }
    inline float minf(float a, float b) { return a < b ? a : b; }
}
