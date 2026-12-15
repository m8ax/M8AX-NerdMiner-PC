// M8AX - Motor AVX2 x8, 8 Nonces A La Vez. En Visual Studio Este Fichero Lleva /arch:AVX2 Desde
// El CMake. Solo Se Llama Si CPUID Y El SO Confirman AVX2.
#include "engines_internal.hpp"
#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
#define M8AX_SIMD256 1
#include "simdsha.hpp"

namespace m8ax
{
    namespace detail
    {

        static __m256i nonceVec8(const uint32_t *n)
        {
            return _mm256_set_epi32(int(bswap32(n[7])), int(bswap32(n[6])),
                                    int(bswap32(n[5])), int(bswap32(n[4])),
                                    int(bswap32(n[3])), int(bswap32(n[2])),
                                    int(bswap32(n[1])), int(bswap32(n[0])));
        }
        void hashAvx2x8(const MinerJobCore &core, const uint32_t *nonces,
                        uint8_t out[][32])
        {
            hashSimd<__m256i, 8>(core, nonces, out, &vbroadcast256, &nonceVec8);
        }

    } // Fin De Namespace Detail
} // Fin De Namespace M8ax
#endif