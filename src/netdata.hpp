// M8AX - Datos De Red: Precios, Clima, Noticias Y Telegram
#pragma once
#include "config.hpp"
#include "miner.hpp"
#include "appstate.hpp"
#include "sdcard.hpp"
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace m8ax
{

    struct MarketData
    {
        std::mutex mutex;
        double btcUsd = 0, btcEur = 0;
        double btcChange24h = 0;
        std::vector<double> btcHistory24h;                  // Precios Por Hora
        std::vector<std::pair<std::string, double>> prices; // Simbolo Y Precio En USD
        std::vector<std::pair<std::string, double>> priceChanges;
        std::string city = "Buscando...";
        // Geolocalizacion Por IP, Como wxGeo Del Firmware: La Pantalla Luna Astronomica Calcula Con
        // lat/lon, Y Sin Esto Salia "SIN LUGAR".
        double latitude = 0, longitude = 0;
        bool geoOk = false;
        int utcOffsetHours = 999; // De ipwho.is timezone.utc, Como obtenHoraPorIP; 999 = Aun No
        std::string localIp;      // IP LAN Del PC ( Pantalla Mensaje ), No La Publica
        // Cita De La Pantalla 17 ( Dummyjson, Como getQuote Del Firmware ): Texto Ya Formateado
        // "\"Cita\"\N\N- Autor" O El Lema De Reserva.
        std::string quote;
        bool quoteOk = false;
        double temperature = 0, humidity = 0, pressure = 0, wind = 0, uv = 0;
        // Resto Del "Current" De Open-Meteo Para La Pantalla 6 ( Su P6 ), Que Salian "---": -1 Es Aun Sin
        // Dato, Y Solo Entonces Se Ensena "---".
        double apparentTemperature = -1; // SENS, Grados C ( apparent_temperature )
        double cloudCover = -1;          // NUBES, % De 0 A 100 ( cloud_cover )
        double windDirection = -1;       // Direccion Del Viento, Grados 0..360
                                         // ( wind_direction_10m; Wind Va En km/h )
        double windGusts = -1;           // Racha R, km/h ( wind_gusts_10m )
        double precipitation = -1;       // LLUVIA, Mm En La Ultima Hora ( Precipitation )
        double rain = -1;                // Mm De Lluvia ( Rain, Sin Nieve )
        int weatherCode = -1;
        std::vector<std::string> forecast; // Lineas De Prevision
        bool weatherOk = false;
        int64_t weatherUpdatedEpoch = 0; // Hora De La Ultima Descarga Buena
        std::vector<std::string> news;
        int64_t blockHeight = 0;
        bool online = false;
        std::string sunrise, sunset; // "08:01" Y Cosas Asi
        std::string publicIp;
        std::string variationDay, variationWeek; // "1.23%" Y Cosas Asi
        int64_t cryptoOkEpoch = 0;
    };

    class NetDataService
    {
    public:
        NetDataService(const Config &cfg, MinerStats &stats, AppState &state, SdCard &sd);
        ~NetDataService();
        void start();
        void stop();
        MarketData &data() { return data_; }

    private:
        void loop();
        void fetchPrices();
        void fetchWeather();
        void fetchNews();
        void fetchQuote();
        void refreshLocalIp();
        void fetchBlockHeight();
        void maybeSendTelegram();
        Config cfg_;
        MinerStats &stats_;
        AppState &state_;
        SdCard &sd_;
        MarketData data_;
        std::atomic<bool> running_{false};
        std::thread thread_;
        int64_t lastTelegram_ = 0;
        int64_t startEpoch_ = 0;
        int telegramNumber_ = 1;
        int cifrasGame_ = 0, cifrasHits_ = 0, cifrasMisses_ = 0;
        int telegramFailures_ = 0;
        // Cache De Localidad Como WX_GEO_REFRESCO_MS Del Firmware: 6 H.
        int64_t geoEpoch_ = 0;
        double geoLat_ = 0, geoLon_ = 0;
        std::string geoCity_, geoPublicIp_;
        int geoUtcOffset_ = 999;
    };

} // Fin De Namespace M8ax