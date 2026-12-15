// M8AX - Mensaje De Telegram Identico Al Del Firmware CYD ( recopilaTelegram() ): Mismo Formato,
// Campos, Orden Y Textos, Con Los Datos Equivalentes Del PC. Solo Envio Periodico: El Firmware No
// Recibe Comandos Y El Port Tampoco.
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace m8ax
{

    struct TelegramData
    {
        int64_t nowEpoch = 0;      // Hora Local Ya Aplicada Al Formatear
        int messageNumber = 1;     // Sumatele
        std::string mac4 = "PC00"; // Ultimos 4 Digitos Hex De La MAC Real
                                   // ( En PC, El Adaptador De Red Activo; "PC00" Si No Hay Ninguno )
        std::string city = "Quien Sabe Donde";
        std::string temperatureText; // Por Ejemplo "21.5C"; Vacio Si No Hay Clima, Sin Inventar
        std::string sunriseSunset;   // "Sol ^ - 08:01 | Sol V - 18:12" O Vacio
        int utcOffsetHours = 0;
        int64_t miningSeconds = 0;
        std::string hashrateText; // Adaptativo: "12.35 MH/s"
        std::string hashrateMaxText, hashrateMinText;
        // Sin Temperatura De CPU: En PC No Hay Un Sensor Fiable Que Leer Sin
        // Inventar, Y Un "--" En Cada Mensaje No Dice Nada. Fuera El Campo.
        std::string sdSpaceText;
        uint64_t templates = 0;
        uint64_t sharesSent = 0, sharesRejected = 0;
        std::string bestDiffText = "0";
        double totalKHashes = 0;
        std::string pool;
        int poolPort = 0;
        std::string wallet;
        std::string btcPriceText = "---$";       // "123456$"
        std::string variationWeek, variationDay; // "1.23%" O Vacio, Que Sale ERROR
        int64_t blockHeight = 0;
        std::string publicIp = "ERROR";
        std::string wifiText;                                     // Linea RSSI Equivalente En PC
        std::vector<std::pair<std::string, double>> cryptoPrices; // 18, En El Orden Del Firmware
        bool cryptoOk = false;
        int cryptoStaleMinutes = -1; // -1 = Binance Nunca Contesto
        bool blockMined = false;
        int telegramMinutes = 120;
        int64_t startEpoch = 0;
        uint32_t random1 = 0, random2 = 0, random3 = 0;
        int urlIndex = 0;
        // Contadores Del Juego De Cifras, Que Persisten Entre Mensajes
        int cifrasGame = 0, cifrasHits = 0, cifrasMisses = 0;
        uint32_t cifrasSeed = 1;
    };

    int clampTelegramMinutes(int minutes);             // 5..1440 ( 5 Min A 24 H )
    std::string telegramMinutesText(int minutes);      // "5 MIN", "2H", "1H30"...
    std::string buildTelegramMessage(TelegramData &d); // Actualiza Los Contadores De Cifras
    std::string romanNumerals(int num);
    std::string factorizeText(uint32_t n);

} // Fin De Namespace M8ax