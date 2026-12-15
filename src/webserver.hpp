// M8AX - Servidor Web Local Como El Del Firmware CYD, Mismas Rutas Cortas:
//   /          Estado + Controles + Gestor Del SSD ( Disco )
//   /f?P=      Descargar O Ver Fichero Del SSD    /x  Borrar ( POST )
//   /u         Subir Fichero Al SSD ( POST )       /s?N=  Cambiar Pantalla ( POST )
//   /a         Modo Auto on/off ( POST )               /m?F=  Mensaje Dibujado, Pantalla 48
//   /e         Estado Corto                          /consola  Consola Web
//   /c?D=      Datos De La Consola                   /h  Hashrate, /estado Bloque De Estado
//   /t?V=      Minutos De Telegram
//   /l /p /led /n /b   Pantalla, Parpadeo, LEDs, Noche Y Brillo ( POST )
#pragma once
#include "appstate.hpp"
#include "config.hpp"
#include "miner.hpp"
#include "netdata.hpp"
#include "sdcard.hpp"
#include <atomic>
#include <thread>

namespace m8ax
{

    class WebServer
    {
    public:
        WebServer(const Config &cfg, MinerStats &stats, MarketData &data,
                  AppState &state, SdCard &sd, int threads)
            : cfg_(cfg), stats_(stats), data_(data), state_(state), sd_(sd),
              threads_(threads) {}
        ~WebServer() { stop(); }
        void start();
        void stop();

    private:
        void loop();
        void handle(intptr_t sock);
        Config cfg_;
        MinerStats &stats_;
        MarketData &data_;
        AppState &state_;
        SdCard &sd_;
        int threads_;
        std::atomic<bool> running_{false};
        std::atomic<intptr_t> listenSock_{-1};
        std::thread thread_;
    };

} // Fin De Namespace M8ax