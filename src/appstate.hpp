// M8AX - Estado Compartido Entre Ventana, Servidor Web Y Servicios. En El PC Hace Lo Que En El Firmware
// Hacen Las Variables Globales Que Comparten Web Y Pantallas.
#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <string>
#include <vector>

namespace m8ax
{

    struct AppState
    {
        std::atomic<int> screen{0};
        std::atomic<bool> autoMode{false};     // Modo Auto
        std::atomic<int> telegramMinutes{120}; // De 5 A 1440
        std::atomic<bool> telegramIntervalChanged{false};
        std::atomic<bool> screenOn{true};        // POST /l
        std::atomic<int64_t> blinkUntilEpoch{0}; // POST /p, 60 s
        std::atomic<bool> ledsOff{false};        // POST /led, El Indicador En PC
        std::atomic<int> nightMode{0};           // POST /n: 0 No, 1 Al 25%, 2 Apagada
        std::atomic<int> brightness{255};        // POST /b: De 10 A 255
        // Cartelito «Modo Auto On/Off» En El Medio Al Pulsar A O Cambiar El Modo Auto Desde La Web: Si No,
        // Pulsas Y No Sabes Si Ha Entrado. Dura 1,5 s Y Se Guarda Hasta Cuando ( Reloj Monotono, Que
        // No Salta Si Windows Ajusta La Hora ) Y Que Valor Hay Que Ensenar.
        std::atomic<int64_t> autoCartelHastaMs{0};
        std::atomic<bool> autoCartelOn{false};
        void avisaModoAuto(bool on)
        {
            autoCartelOn = on;
            autoCartelHastaMs =
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now().time_since_epoch())
                    .count() +
                1500;
        }
        bool cartelModoAutoVisible() const
        {
            return std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::steady_clock::now().time_since_epoch())
                       .count() < autoCartelHastaMs.load();
        }

        // RAM Del PC En MB, Para La Pantalla 1 Donde El Firmware Ponia El Heap Del ESP32 ( "Heap ---/---KB"
        // ): Libre O Disponible, Y Total. La Actualiza NetDataService Al Arrancar Y Cada 10 s Mas O Menos
        // Con GlobalMemoryStatusEx En Windows ( Respaldo Linux En netdata.cpp ). 0 = Aun Sin Leer. La
        // Pantalla 1 La Lee Como c.state->ramLibreMB.load() Y c.state->ramTotalMB.load().
        std::atomic<uint64_t> ramLibreMB{0};
        std::atomic<uint64_t> ramTotalMB{0};

        // Mensaje Dibujado Desde La Web ( Pantalla 48 ): 160x120, Paleta De 16
        static constexpr int MSG_W = 160, MSG_H = 120;
        std::mutex msgMutex;
        std::vector<uint8_t> msgPixels; // Indices 0..15, El 0 Es Vacio
        uint32_t msgBackground = 0x000000;
        bool msgHay = false;
        int msgPrevScreen = -1;
        bool msgPrevAuto = false;

        // Consola Web ( /consola Y /c ): Registro Circular De Eventos
        std::mutex consoleMutex;
        std::string consoleLog;
        uint64_t consolePos = 0; // Bytes Totales Escritos
        void log(const std::string &line)
        {
            // Marca De Hora, Para Que La Consola Web Se Lea Como Un Registro Y No Como Un Churro.
            char ts[16] = "";
            std::time_t t = std::time(nullptr);
            std::tm tm{};
#ifdef _WIN32
            localtime_s(&tm, &t);
#else
            localtime_r(&t, &tm);
#endif
            std::strftime(ts, sizeof ts, "[%H:%M:%S] ", &tm);
            std::string stamped = std::string(ts) + line;
            std::lock_guard<std::mutex> lk(consoleMutex);
            consoleLog += stamped;
            if (!line.empty() && line.back() != '\n')
                consoleLog += '\n';
            consolePos += stamped.size() + 1;
            if (consoleLog.size() > 200000)
                consoleLog.erase(0, consoleLog.size() - 100000);
        }
    };

    // RAM Libre O Disponible Y Total Del PC En MB ( 0 Si No Se Puede Leer ). Windows: GlobalMemoryStatusEx
    // ( ullAvailPhys/ullTotalPhys ). Linux: MemAvailable/MemTotal De /proc/meminfo, Con Sysinfo() De
    // Respaldo. Estan En netdata.cpp; Las Usa NetDataService Para Rellenar AppState::ramLibreMB/ramTotalMB
    // Y El Selftest Para Comprobarlas.
    uint64_t leerRamLibreMB();
    uint64_t leerRamTotalMB();

} // Fin De Namespace M8ax