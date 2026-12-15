// M8AX - Motor SHA-NI, SHA256RNDS2/MSG1/MSG2 Por Hardware. En Visual Studio Este Fichero Lleva
// /arch:AVX2 Desde El CMake. Solo Se Llama Si CPUID Lo
// Confirma. Se Entrelazan 2 Nonces A La Vez: Las Instrucciones SHA Tienen Latencia Y Con Un Solo Flujo
// La CPU Se Queda Esperando; Con Dos, Mientras Uno Espera El Otro Avanza. El Mismo Truco Que El Bucle
// Solapado Del ESP32-S3.
#include "engines_internal.hpp"
#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
#include <immintrin.h>
#include <cstring>

namespace m8ax
{
    namespace detail
    {

        struct ShaNiCtx
        {
            __m128i state0, state1; // ABEF / CDGH
            __m128i abefSave, cdghSave;
            __m128i msg[4];

            void init(const uint32_t state[8], const uint32_t words[16])
            {
                __m128i s0 = _mm_loadu_si128(reinterpret_cast<const __m128i *>(state));
                __m128i s1 = _mm_loadu_si128(reinterpret_cast<const __m128i *>(state + 4));
                __m128i tmp = _mm_shuffle_epi32(s0, 0xB1);
                s1 = _mm_shuffle_epi32(s1, 0x1B);
                state0 = _mm_alignr_epi8(tmp, s1, 8);    // Queda ABEF
                state1 = _mm_blend_epi16(s1, tmp, 0xF0); // Queda CDGH
                abefSave = state0;
                cdghSave = state1;
                for (int i = 0; i < 4; i++)
                    msg[i] = _mm_set_epi32(int(words[i * 4 + 3]), int(words[i * 4 + 2]),
                                           int(words[i * 4 + 1]), int(words[i * 4]));
            }
            void group(int g)
            { // 4 Rondas Y Expansion De Mensaje
                __m128i m = _mm_add_epi32(
                    msg[g & 3],
                    _mm_set_epi32(int(K256[g * 4 + 3]), int(K256[g * 4 + 2]),
                                  int(K256[g * 4 + 1]), int(K256[g * 4])));
                state1 = _mm_sha256rnds2_epu32(state1, state0, m);
                m = _mm_shuffle_epi32(m, 0x0E);
                state0 = _mm_sha256rnds2_epu32(state0, state1, m);
                if (g < 12)
                {
                    int i = g & 3;
                    __m128i next = _mm_sha256msg1_epu32(msg[i], msg[(i + 1) & 3]);
                    next = _mm_add_epi32(next, _mm_alignr_epi8(msg[(i + 3) & 3],
                                                               msg[(i + 2) & 3], 4));
                    msg[i] = _mm_sha256msg2_epu32(next, msg[(i + 3) & 3]);
                }
            }
            void finish(uint32_t state[8])
            {
                __m128i s0 = _mm_add_epi32(state0, abefSave);
                __m128i s1 = _mm_add_epi32(state1, cdghSave);
                __m128i tmp = _mm_shuffle_epi32(s0, 0x1B);
                s1 = _mm_shuffle_epi32(s1, 0xB1);
                __m128i out0 = _mm_alignr_epi8(s1, tmp, 8);
                __m128i out1 = _mm_blend_epi16(tmp, s1, 0xF0);
                _mm_storeu_si128(reinterpret_cast<__m128i *>(state), out1);     // ABCD
                _mm_storeu_si128(reinterpret_cast<__m128i *>(state + 4), out0); // EFGH
            }
        };

        static void storeHash(const uint32_t state[8], uint8_t out[32])
        {
            for (int i = 0; i < 8; i++)
            {
                out[i * 4] = uint8_t(state[i] >> 24);
                out[i * 4 + 1] = uint8_t(state[i] >> 16);
                out[i * 4 + 2] = uint8_t(state[i] >> 8);
                out[i * 4 + 3] = uint8_t(state[i]);
            }
        }

        void hashShaNi(const MinerJobCore &core, uint32_t nonce, uint8_t out[32])
        {
            uint32_t words[16];
            headerWords(core, words);
            words[3] = bswap32(nonce);
            ShaNiCtx ctx;
            ctx.init(core.midstate.h, words);
            for (int g = 0; g < 16; g++)
                ctx.group(g);
            uint32_t state[8];
            ctx.finish(state);
            uint32_t words2[16] = {0};
            memcpy(words2, state, 32);
            words2[8] = 0x80000000u;
            words2[15] = 256u;
            Sha256State init = sha256Init();
            ctx.init(init.h, words2);
            for (int g = 0; g < 16; g++)
                ctx.group(g);
            ctx.finish(state);
            storeHash(state, out);
        }

        // Dos Nonces Entrelazados, Por Lo De La Latencia De Arriba.
        void hashShaNi2(const MinerJobCore &core, const uint32_t nonces[2],
                        uint8_t out[2][32])
        {
            uint32_t words[2][16];
            headerWords(core, words[0]);
            memcpy(words[1], words[0], sizeof words[0]);
            words[0][3] = bswap32(nonces[0]);
            words[1][3] = bswap32(nonces[1]);
            ShaNiCtx a, b;
            a.init(core.midstate.h, words[0]);
            b.init(core.midstate.h, words[1]);
            for (int g = 0; g < 16; g++)
            {
                a.group(g);
                b.group(g);
            }
            uint32_t state[2][8];
            a.finish(state[0]);
            b.finish(state[1]);
            uint32_t words2[2][16] = {};
            for (int i = 0; i < 2; i++)
            {
                memcpy(words2[i], state[i], 32);
                words2[i][8] = 0x80000000u;
                words2[i][15] = 256u;
            }
            Sha256State init = sha256Init();
            a.init(init.h, words2[0]);
            b.init(init.h, words2[1]);
            for (int g = 0; g < 16; g++)
            {
                a.group(g);
                b.group(g);
            }
            a.finish(state[0]);
            b.finish(state[1]);
            storeHash(state[0], out[0]);
            storeHash(state[1], out[1]);
        }

    } // Fin De Namespace Detail
} // Fin De Namespace M8ax
#endif