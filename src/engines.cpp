// M8AX - Motores SHA-256 x86 Con Intrinsecos. Ojo: Esto NO Es Asm Inline Escrito A Mano, Son
// Intrinsecos Del Compilador Que Generan Exactamente Las Mismas Instrucciones Maquina (
// SHA256RNDS2/SHA256MSG1/SHA256MSG2 En SHA-NI; PADDD/PXOR/PSRLD... En SSE2/AVX2 ). Se Hace Asi Porque
// El Asm Inline No Vale Igual En Cada Compilador; Con Intrinsecos El Mismo Fuente Compila
// En Visual Studio En 64 Y En 32 Bits ( Atom N270 Incluido ).
#include "engines.hpp"
#include "engines_internal.hpp"
#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
#include "simdsha.hpp"
#endif
#include <algorithm>
#include <cstring>

#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
#define M8AX_X86 1
#include <immintrin.h>
#if defined(_MSC_VER)
#include <intrin.h>
#else
#include <cpuid.h>
#endif
#else
#define M8AX_X86 0
#endif

namespace m8ax
{

    // ---------- Deteccion CPUID ----------
    CpuShaFeatures detectCpuShaFeatures()
    {
        CpuShaFeatures f;
#if M8AX_X86
        unsigned a = 0, b = 0, c = 0, d = 0;
#if defined(_MSC_VER)
        int regs[4];
        __cpuid(regs, 0);
        unsigned maxLeaf = unsigned(regs[0]);
        if (maxLeaf >= 1)
        {
            __cpuidex(regs, 1, 0);
            c = unsigned(regs[2]);
            d = unsigned(regs[3]);
        }
#else
        unsigned maxLeaf = __get_cpuid_max(0, nullptr);
        if (maxLeaf >= 1)
            __cpuid_count(1, 0, a, b, c, d);
#endif
        f.sse2 = (d & (1u << 26)) != 0;
        bool osxsave = (c & (1u << 27)) != 0;
        bool avx = (c & (1u << 28)) != 0;
        bool ssse3 = (c & (1u << 9)) != 0;
        bool sse41 = (c & (1u << 19)) != 0;
        bool osAvx = false;
        if (osxsave)
        {
#if defined(_MSC_VER)
            unsigned long long xcr0 = _xgetbv(0);
#else
            unsigned xlo = 0, xhi = 0;
            __asm__ volatile("xgetbv" : "=a"(xlo), "=d"(xhi) : "c"(0));
            unsigned long long xcr0 = xlo | (unsigned long long)(xhi) << 32;
#endif
            osAvx = (xcr0 & 0x6) == 0x6; // XMM E YMM Guardados Por El SO
        }
        if (maxLeaf >= 7)
        {
            unsigned a7 = 0, b7 = 0, c7 = 0, d7 = 0;
#if defined(_MSC_VER)
            int r7[4];
            __cpuidex(r7, 7, 0);
            b7 = unsigned(r7[1]);
            (void)a7;
            (void)c7;
            (void)d7;
#else
            __cpuid_count(7, 0, a7, b7, c7, d7);
#endif
            f.avx2 = avx && osAvx && ((b7 & (1u << 5)) != 0);
            f.shaNi = ssse3 && sse41 && ((b7 & (1u << 29)) != 0);
        }
#endif
        return f;
    }

    bool shaEngineAvailable(ShaEngine e, const CpuShaFeatures &cpu)
    {
        switch (e)
        {
        case ShaEngine::Scalar:
            return true;
        case ShaEngine::Sse2x4:
            return cpu.sse2;
        case ShaEngine::Avx2x8:
            return cpu.avx2;
        case ShaEngine::ShaNi:
            return cpu.shaNi;
        }
        return true;
    }

    ShaEngine selectShaEngine(const std::string &preference, const CpuShaFeatures &cpu)
    {
        std::string p = preference;
        std::transform(p.begin(), p.end(), p.begin(),
                       [](unsigned char ch)
                       { return char(std::tolower(ch)); });
        // Orden De Preferencia En Auto: SHA-NI, Luego AVX2 x8, Luego SSE2 x4 Y Al Final Escalar.
        ShaEngine want = ShaEngine::ShaNi;
        if (p == "escalar" || p == "scalar")
            want = ShaEngine::Scalar;
        else if (p == "sse2")
            want = ShaEngine::Sse2x4;
        else if (p == "avx2")
            want = ShaEngine::Avx2x8;
        else if (p == "shani" || p == "sha-ni" || p == "sha_ni")
            want = ShaEngine::ShaNi;
        // Cae Al Mejor Disponible Que No Supere Lo Pedido ( Auto Pide El Maximo ).
        const ShaEngine order[] = {ShaEngine::ShaNi, ShaEngine::Avx2x8,
                                   ShaEngine::Sse2x4, ShaEngine::Scalar};
        bool reached = false;
        for (ShaEngine e : order)
        {
            if (e == want)
                reached = true;
            if (reached && shaEngineAvailable(e, cpu))
                return e;
        }
        return ShaEngine::Scalar;
    }
    ShaEngine selectShaEngine(const std::string &preference)
    {
        return selectShaEngine(preference, detectCpuShaFeatures());
    }

    const char *shaEngineName(ShaEngine e)
    {
        switch (e)
        {
        case ShaEngine::ShaNi:
            return "SHA-NI";
        case ShaEngine::Avx2x8:
            return "AVX2 x8";
        case ShaEngine::Sse2x4:
            return "SSE2 x4";
        case ShaEngine::Scalar:
            return "escalar";
        }
        return "escalar";
    }
    int shaEngineLanes(ShaEngine e)
    {
        switch (e)
        {
        case ShaEngine::Avx2x8:
            return 8;
        case ShaEngine::Sse2x4:
            return 4;
        default:
            return 1;
        }
    }

#if M8AX_X86
    namespace detail
    {
        static __m128i nonceVec4(const uint32_t *n)
        {
            return _mm_set_epi32(int(bswap32(n[3])), int(bswap32(n[2])),
                                 int(bswap32(n[1])), int(bswap32(n[0])));
        }
        void hashSse2x4(const MinerJobCore &core, const uint32_t *nonces,
                        uint8_t out[][32])
        {
            hashSimd<__m128i, 4>(core, nonces, out, &vbroadcast, &nonceVec4);
        }

    } // Fin De Namespace Detail
#endif

    void hashHeaderNonces(ShaEngine e, const MinerJobCore &core,
                          const uint32_t *nonces, int count, uint8_t out[][32])
    {
        int i = 0;
#if M8AX_X86
        if (e == ShaEngine::Sse2x4)
        {
            for (; i + 4 <= count; i += 4)
                detail::hashSse2x4(core, nonces + i, out + i);
        }
        else if (e == ShaEngine::Avx2x8)
        {
            for (; i + 8 <= count; i += 8)
                detail::hashAvx2x8(core, nonces + i, out + i);
        }
        else if (e == ShaEngine::ShaNi)
        {
            for (; i + 2 <= count; i += 2)
                detail::hashShaNi2(core, nonces + i, out + i);
            if (i < count)
                detail::hashShaNi(core, nonces[i], out[i]);
            return;
        }
#endif
        for (; i < count; i++)
            hashHeaderNonce(core, nonces[i], out[i]);
    }

} // Fin De Namespace M8ax