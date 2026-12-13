// División y resto de 128 bits para el PS4 (OpenOrbis).
// libc++.a del SDK (std::filesystem, std::chrono) llama a __divti3 y compañía, que vienen en compiler-rt y el SDK no enlaza.
// Se definen aquí con operaciones de suma, resta, desplazamiento y comparación (nunca con "/" ni "%" de 128 bits, para no llamarse a sí mismas).
// Solo en PS4: en Windows no se compila nada.
#if defined(__ORBIS__) || defined(POKEMON_EDGE_TEST_INT128)

namespace int128Support {
    typedef unsigned __int128 U128;
    typedef __int128 S128;

    inline U128 divmod(U128 n, U128 d, U128* rem) {
        if (d == 0) { if (rem) *rem = 0; return 0; }
        U128 q = 0, r = 0;
        for (int i = 127; i >= 0; --i) {
            r = (r << 1) | ((n >> i) & 1);
            if (r >= d) { r -= d; q |= (U128)1 << i; }
        }
        if (rem) *rem = r;
        return q;
    }
}

#ifdef POKEMON_EDGE_TEST_INT128
#define PE_I128(name) pe_##name
#define PE_WEAK
#else
#define PE_I128(name) name
#define PE_WEAK __attribute__((weak))
#endif

extern "C" {
    PE_WEAK __uint128_t PE_I128(__udivti3)(__uint128_t a, __uint128_t b) { return int128Support::divmod(a, b, 0); }
    PE_WEAK __uint128_t PE_I128(__umodti3)(__uint128_t a, __uint128_t b) { __uint128_t r; int128Support::divmod(a, b, &r); return r; }
    PE_WEAK __int128_t PE_I128(__divti3)(__int128_t a, __int128_t b) {
        const bool neg = (a < 0) != (b < 0);
        const __uint128_t ua = a < 0 ? (__uint128_t)0 - (__uint128_t)a : (__uint128_t)a;
        const __uint128_t ub = b < 0 ? (__uint128_t)0 - (__uint128_t)b : (__uint128_t)b;
        const __uint128_t q = int128Support::divmod(ua, ub, 0);
        return neg ? (__int128_t)((__uint128_t)0 - q) : (__int128_t)q;
    }
    PE_WEAK __int128_t PE_I128(__modti3)(__int128_t a, __int128_t b) {
        const __uint128_t ua = a < 0 ? (__uint128_t)0 - (__uint128_t)a : (__uint128_t)a;
        const __uint128_t ub = b < 0 ? (__uint128_t)0 - (__uint128_t)b : (__uint128_t)b;
        __uint128_t r; int128Support::divmod(ua, ub, &r);
        return a < 0 ? (__int128_t)((__uint128_t)0 - r) : (__int128_t)r;
    }
}
#endif
