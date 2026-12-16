// M8AX - Motor AVX2. Este Fichero Lleva /arch:AVX2 Desde El CMake Y Solo Lo
// Llamo Si CPUID Y El SO Dicen Que Hay AVX2.
#include "engines_internal.hpp"
#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
#define M8AX_SIMD256 1
#include "simdsha.hpp"

namespace m8ax
{
    namespace detail
    {

        // Cargo Los 8 Nonces De Golpe Y Con Un Shuffle Les Doy La Vuelta A Los Bytes.
        static __m256i nonceVec8(const uint32_t *n)
        {
            __m256i v = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(n));
            __m256i mascara = _mm256_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4,
                                               11, 10, 9, 8, 15, 14, 13, 12,
                                               3, 2, 1, 0, 7, 6, 5, 4,
                                               11, 10, 9, 8, 15, 14, 13, 12);
            return _mm256_shuffle_epi8(v, mascara);
        }
        void hashAvx2x8(const MinerJobCore &core, const uint32_t *nonces,
                        uint8_t out[][32])
        {
            hashSimd<__m256i, 8>(core, nonces, out, &nonceVec8);
        }
        void hashAvx2x16(const MinerJobCore &core, const uint32_t *nonces,
                         uint8_t out[][32])
        {
            hashSimd2<__m256i, 8>(core, nonces, out, &nonceVec8);
        }
    }
}
#endif