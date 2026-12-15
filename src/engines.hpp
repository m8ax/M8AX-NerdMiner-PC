// M8AX - Motores SHA-256 De Bajo Nivel x86, El Equivalente En PC Del Ensamblador Del ESP32: SHA-NI Por
// Hardware, AVX2 x8, SSE2 x4 ( Vale Para El Atom N270 ) Y Escalar C++ De Respaldo. Se Elige Por CPUID
// En Tiempo De Ejecucion; El Binario No Exige Ninguna Instruccion Concreta Y Arranca Donde Sea.
#pragma once
#include "sha256.hpp"
#include <cstdint>
#include <string>

namespace m8ax
{

    enum class ShaEngine
    {
        Scalar,
        Sse2x4,
        Avx2x8,
        ShaNi
    };

    struct CpuShaFeatures
    {
        bool sse2 = false;
        bool avx2 = false;
        bool shaNi = false;
    };

    CpuShaFeatures detectCpuShaFeatures();

    // Preferencia: "Auto", "Escalar"/"Scalar", "Sse2", "Avx2", "Shani"/"Sha-Ni". Si Lo Pedido No Existe En
    // La CPU, Cae Al Mejor Disponible Por Debajo.
    ShaEngine selectShaEngine(const std::string &preference, const CpuShaFeatures &cpu);
    ShaEngine selectShaEngine(const std::string &preference); // Detecta La CPU Y Elige

    const char *shaEngineName(ShaEngine e); // "SHA-NI", "AVX2 x8", "SSE2 x4", "Escalar"
    int shaEngineLanes(ShaEngine e);        // Nonces Por Llamada: 1, 4, 8, 1
    bool shaEngineAvailable(ShaEngine e, const CpuShaFeatures &cpu);

    // Doble SHA-256 De La Cabecera Para Count Nonces ( Count >= 1 ). Out[I] Es El Hash Completo Del Nonce
    // Nonces[I], Identico Al Escalar. Los Motores SIMD Procesan En Grupos De Carriles Y El Resto Va
    // Escalar.
    void hashHeaderNonces(ShaEngine e, const MinerJobCore &core,
                          const uint32_t *nonces, int count, uint8_t out[][32]);

} // Fin De Namespace M8ax