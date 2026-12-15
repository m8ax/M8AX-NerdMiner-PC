// M8AX - SHA-256 SIMD Generico ( SSE2 x4 / AVX2 x8 ). Intrinsecos: Generan PADDD/PXOR/PSRLD/PSLLD...,
// Las Mismas Instrucciones Que El Asm A Mano, Pero El Mismo Fuente Compila En Visual Studio En 32 Y 64 Bits.
#pragma once
#include "engines_internal.hpp"
#include <immintrin.h>

namespace m8ax
{
    namespace detail
    {

        // ---------- Operaciones Vectoriales Genericas ( 128/256 Bits ) ----------
        static inline __m128i vadd(__m128i a, __m128i b) { return _mm_add_epi32(a, b); }
#if defined(__AVX2__) || defined(M8AX_SIMD256)
        static inline __m256i vadd(__m256i a, __m256i b) { return _mm256_add_epi32(a, b); }
#endif
        static inline __m128i vand(__m128i a, __m128i b) { return _mm_and_si128(a, b); }
#if defined(__AVX2__) || defined(M8AX_SIMD256)
        static inline __m256i vand(__m256i a, __m256i b) { return _mm256_and_si256(a, b); }
#endif
        static inline __m128i vor(__m128i a, __m128i b) { return _mm_or_si128(a, b); }
#if defined(__AVX2__) || defined(M8AX_SIMD256)
        static inline __m256i vor(__m256i a, __m256i b) { return _mm256_or_si256(a, b); }
#endif
        static inline __m128i vxor(__m128i a, __m128i b) { return _mm_xor_si128(a, b); }
#if defined(__AVX2__) || defined(M8AX_SIMD256)
        static inline __m256i vxor(__m256i a, __m256i b) { return _mm256_xor_si256(a, b); }
#endif
        static inline __m128i vandnot(__m128i a, __m128i b) { return _mm_andnot_si128(a, b); }
#if defined(__AVX2__) || defined(M8AX_SIMD256)
        static inline __m256i vandnot(__m256i a, __m256i b) { return _mm256_andnot_si256(a, b); }
#endif
        template <int N>
        static inline __m128i vsrli(__m128i a) { return _mm_srli_epi32(a, N); }
#if defined(__AVX2__) || defined(M8AX_SIMD256)
        template <int N>
        static inline __m256i vsrli(__m256i a) { return _mm256_srli_epi32(a, N); }
#endif
        template <int N>
        static inline __m128i vslli(__m128i a) { return _mm_slli_epi32(a, N); }
#if defined(__AVX2__) || defined(M8AX_SIMD256)
        template <int N>
        static inline __m256i vslli(__m256i a) { return _mm256_slli_epi32(a, N); }
#endif
        static inline __m128i vbroadcast(uint32_t x) { return _mm_set1_epi32(int(x)); }
#if defined(__AVX2__) || defined(M8AX_SIMD256)
        static inline __m256i vbroadcast256(uint32_t x) { return _mm256_set1_epi32(int(x)); }
#endif

        template <typename V>
        static inline V vrotr(V x) = delete;
#define M8AX_ROTR(N)                               \
    template <typename V>                          \
    static inline V rotr##N(V x)                   \
    {                                              \
        return vor(vsrli<N>(x), vslli<32 - N>(x)); \
    }
        M8AX_ROTR(2)
        M8AX_ROTR(6) M8AX_ROTR(7) M8AX_ROTR(11) M8AX_ROTR(13)
            M8AX_ROTR(17) M8AX_ROTR(18) M8AX_ROTR(19) M8AX_ROTR(22) M8AX_ROTR(25)
#undef M8AX_ROTR

            // Compresion SHA-256 Sobre Vectores: Cada Carril Es Un Nonce Distinto.
            template <typename V>
            static inline void compressSimd(V state[8], const V wordsIn[16],
                                            V (*broadcast)(uint32_t))
        {
            V w[64];
            for (int i = 0; i < 16; i++)
                w[i] = wordsIn[i];
            for (int i = 16; i < 64; i++)
            {
                V s0 = vxor(vxor(rotr7(w[i - 15]), rotr18(w[i - 15])), vsrli<3>(w[i - 15]));
                V s1 = vxor(vxor(rotr17(w[i - 2]), rotr19(w[i - 2])), vsrli<10>(w[i - 2]));
                w[i] = vadd(vadd(w[i - 16], s0), vadd(w[i - 7], s1));
            }
            V a = state[0], b = state[1], c = state[2], d = state[3];
            V e = state[4], f = state[5], g = state[6], h = state[7];
            for (int i = 0; i < 64; i++)
            {
                V S1 = vxor(vxor(rotr6(e), rotr11(e)), rotr25(e));
                V ch = vxor(vand(e, f), vandnot(e, g));
                V t1 = vadd(vadd(vadd(h, S1), ch), vadd(broadcast(K256[i]), w[i]));
                V S0 = vxor(vxor(rotr2(a), rotr13(a)), rotr22(a));
                V mj = vxor(vxor(vand(a, b), vand(a, c)), vand(b, c));
                V t2 = vadd(S0, mj);
                h = g;
                g = f;
                f = e;
                e = vadd(d, t1);
                d = c;
                c = b;
                b = a;
                a = vadd(t1, t2);
            }
            state[0] = vadd(state[0], a);
            state[1] = vadd(state[1], b);
            state[2] = vadd(state[2], c);
            state[3] = vadd(state[3], d);
            state[4] = vadd(state[4], e);
            state[5] = vadd(state[5], f);
            state[6] = vadd(state[6], g);
            state[7] = vadd(state[7], h);
        }

        template <typename V, int LANES>
        static inline void hashSimd(const MinerJobCore &core, const uint32_t *nonces,
                                    uint8_t out[][32], V (*broadcast)(uint32_t),
                                    V (*nonceVec)(const uint32_t *))
        {
            uint32_t hw[16];
            headerWords(core, hw);
            // Primera Compresion: Midstate + Segundo Bloque ( W3 Es El Nonce ).
            V state[8], words[16];
            for (int i = 0; i < 8; i++)
                state[i] = broadcast(core.midstate.h[i]);
            for (int i = 0; i < 16; i++)
                words[i] = broadcast(hw[i]);
            words[3] = nonceVec(nonces);
            compressSimd<V>(state, words, broadcast);
            // Segunda Compresion: Estado Inicial + Hash Anterior Con Su Padding.
            Sha256State init = sha256Init();
            V state2[8], words2[16];
            for (int i = 0; i < 8; i++)
            {
                state2[i] = broadcast(init.h[i]);
                words2[i] = state[i];
            }
            words2[8] = broadcast(0x80000000u);
            for (int i = 9; i < 15; i++)
                words2[i] = broadcast(0);
            words2[15] = broadcast(256u);
            compressSimd<V>(state2, words2, broadcast);
            // Volcar Los Carriles A Hashes Big-Endian.
            alignas(32) uint32_t lanes[8][8];
            for (int i = 0; i < 8; i++)
            {
                if constexpr (LANES == 4)
                    _mm_store_si128(reinterpret_cast<__m128i *>(lanes[i]), state2[i]);
                else
                    _mm256_store_si256(reinterpret_cast<__m256i *>(lanes[i]), state2[i]);
            }
            for (int lane = 0; lane < LANES; lane++)
                for (int i = 0; i < 8; i++)
                {
                    uint32_t v = lanes[i][lane];
                    out[lane][i * 4] = uint8_t(v >> 24);
                    out[lane][i * 4 + 1] = uint8_t(v >> 16);
                    out[lane][i * 4 + 2] = uint8_t(v >> 8);
                    out[lane][i * 4 + 3] = uint8_t(v);
                }
        }

    } // Fin De Namespace Detail
} // Fin De Namespace M8ax