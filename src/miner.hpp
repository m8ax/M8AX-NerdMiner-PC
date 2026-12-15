// M8AX - Minero Stratum V1 De Verdad, Multihilo Y Con Midstate
#pragma once
#include "config.hpp"
#include "sha256.hpp"
#include "engines.hpp"
#include <array>
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <chrono>
#include <functional>
#include <utility>
#include <unordered_set>

namespace m8ax
{

    struct MinerStats
    {
        std::atomic<uint64_t> totalHashes{0};
        std::atomic<uint64_t> sharesSent{0};
        std::atomic<uint64_t> sharesAccepted{0};
        std::atomic<uint64_t> sharesRejected{0};
        // completedShares Del Firmware: Solo Shares De 32 Bits ACEPTADOS ( Hash[28]==0 Y Hash[29]==0 ), No
        // Cada Share De Pool.
        std::atomic<uint64_t> shares32bit{0};
        std::atomic<double> hashrate{0}; // En H/s
        std::atomic<double> bestDifficulty{0};
        std::atomic<double> poolDifficulty{0.00015}; // DEFAULT_DIFFICULTY Del Firmware
        // Dificultad Que Le Sugerimos A La Pool Segun El Hashrate ( Ver miner.cpp ): Arranca En 0.00015
        // Como El Firmware Y Sube Para Mas O Menos 1 Share Cada 8 s.
        std::atomic<double> suggestedDifficulty{0.00015};
        std::atomic<bool> connected{false};
        std::atomic<bool> authorized{false};
        std::atomic<int64_t> startEpoch{0};
        std::atomic<int64_t> lastShareEpoch{0};
        std::atomic<uint64_t> templates{0}; // Plantillas De Bloque Recibidas
        std::atomic<uint64_t> valids{0};    // Bloques Minados
        std::atomic<double> hashrateMax{0}, hashrateMin{0};
        std::mutex textMutex;
        std::string status = "Arrancando...";
        std::string poolInfo;
        std::string engineName = "escalar"; // Motor SHA En Uso
        std::string workerName = "M8AX-PC"; // Worker En Uso, O Wallet A Secas Si La Pool Lo Rechazo
        std::string jobId;
        std::vector<double> hashrateHistory; // 1 Muestra Por Segundo, Maximo 1800 ( 30 Min )
        std::mutex historyMutex;

        void setStatus(const std::string &s)
        {
            std::lock_guard<std::mutex> lk(textMutex);
            status = s;
        }
        std::string getStatus()
        {
            std::lock_guard<std::mutex> lk(textMutex);
            return status;
        }
    };

    class StratumMiner
    {
    public:
        explicit StratumMiner(const Config &cfg);
        ~StratumMiner();
        void start();
        void stop();
        // Consola Web: Main Conecta Aqui El Registro De AppState, Por Ejemplo
        // miner.setConsoleSink([&State](Const Std::string &L) { state.log(L); }); Sin Sink, El Minero Solo
        // Escribe M8AX-Minero.Log Como Hasta Ahora.
        void setConsoleSink(std::function<void(const std::string &)> sink)
        {
            std::lock_guard<std::mutex> lk(sinkMutex_);
            consoleSink_ = std::move(sink);
        }
        MinerStats &stats() { return stats_; }
        int threadCount() const { return threadCount_; }
        const char *engineName() const { return shaEngineName(engine_); }

    private:
        struct Job
        {
            std::string jobId;
            uint8_t prevHash[32] = {0};
            std::vector<uint8_t> coinbase1, coinbase2;
            std::vector<std::array<uint8_t, 32>> merkle;
            uint32_t version = 0, nbits = 0, ntime = 0;
            double difficulty = 1.0;
            uint64_t seq = 0;
            bool valid = false;
        };

        void netLoop();
        // Un Intento De mining.subscribe Con Ese User-Agent Sobre El Socket Ya Conectado: Procesa Sin
        // Perderlas Las Notificaciones Que Lleguen Antes Que La Respuesta Y Deja En failReason El Motivo
        // Concreto Si La Pool Rechaza, Cierra, No Contesta O Contesta Algo No Valido.
        bool trySubscribe(const std::string &ua, std::string &buffer,
                          std::string &failReason);
        // Log A M8AX-Minero.Log Y, Si toConsole, Tambien A La Consola Web.
        void logDiag(const std::string &msg, bool toConsole = true);
        void logConsole(const std::string &msg);
        std::string effectiveWorker() const; // El De config O "M8AX-PC"
        std::string userName() const;        // wallet.worker O Solo Wallet, De Respaldo
        double computeSuggestedDifficulty() const;
        // Dificultad Minima Para Enviar Un Share: La Mayor De La Que Impone La
        // Pool, La Que Le Hemos Sugerido ( Hay Pools Que La Aplican Sin Mandar
        // set_difficulty Y Luego Rechazan Todo Por Dificultad Baja ) Y El Suelo
        // Aprendido De Rechazos Anteriores.
        double effectiveSubmitDifficulty() const;
        std::string maskedWallet() const;
        bool readLineTimeout(std::string &buffer, std::string &line, int timeoutMs);
        // Atomico: Los Hilos Mineros Lo Consultan Para No Enviar Shares Antes De Conocer El Extranonce1. Si
        // El Notify Llega Antes Que La Respuesta Al Subscribe, Esos Shares Saldrian Con El Extranonce
        // Vacio.
        std::atomic<bool> subscribeDone_{false};
        // Durante La Espera Del Subscribe: Si Llega Una Respuesta Id=1 Invalida O Rechazada Se Sale Ya, Sin
        // Esperar Al Timeout, Y El Motivo Queda En subscribeError_ Para El Log Largo Del Firmware.
        bool awaitingSubscribe_ = false;
        bool subscribeRejected_ = false;
        std::string subscribeError_;
        std::string currentUa_; // UA Del Subscribe En Curso
        bool socketDead_ = false;
        void workerLoop(int index);
        void statsLoop();
        bool connectSocket();
        void closeSocket();
        bool sendLine(const std::string &line);
        void handleLine(const std::string &line);
        void submitShare(const Job &job, uint32_t extranonce2, uint32_t ntime, uint32_t nonce,
                         double shareDiff, bool is32bit);

        Config cfg_;
        MinerStats stats_;
        std::atomic<bool> running_{false};
        std::thread netThread_, statsThread_;
        std::vector<std::thread> workers_;
        int threadCount_ = 1;
        ShaEngine engine_ = ShaEngine::Scalar;

        // Socket ( SOCKET En Windows, Int En POSIX; Se Guarda Como intptr_t )
        std::atomic<intptr_t> sock_{-1};
        std::mutex sendMutex_;

        std::mutex jobMutex_;
        Job job_;
        std::atomic<uint64_t> jobSeq_{0};
        std::mutex extranonceMutex_; // Extranonce1Hex_: La Red Escribe, Los Mineros Leen
        std::string extranonce1Hex_;
        std::atomic<int> extranonce2Size_{4};
        std::atomic<uint32_t> extranonce2Counter_{0};
        std::atomic<double> submitDiffFloor_{0}; // Suelo Aprendido Si La Pool Rechaza Por Dificultad Baja
        std::mutex sentSharesMutex_;
        std::unordered_set<std::string> sentShares_; // Job+Extranonce2+Nonce Ya Enviados, Sin Duplicados
        std::atomic<int> nextId_{4};                 // 1 Subscribe, 2 Authorize, 3 Suggest, Como El Firmware
        std::mutex pendingMutex_;
        std::vector<std::pair<int, bool>> pendingShareIds_; // Id -> Is32bit
        std::mutex sinkMutex_;
        std::function<void(const std::string &)> consoleSink_;
        // True Si La Pool Rechazo wallet.worker Y Se Reautorizo Solo Con La Wallet
        std::atomic<bool> workerFallback_{false};
        int authorizeId_ = 2;            // Id Del Authorize Vigente ( Hilo De Red )
        double suggestedDiff_ = 0.00015; // Sugerencia Vigente ( Hilo De Red )
    };

    // Job De mining.notify Ya Parseado, Con Las Cadenas Hex Tal Cual Las Manda La Pool.
    struct NotifyJob
    {
        std::string jobId, prevHashHex, coinbase1Hex, coinbase2Hex;
        std::vector<std::string> merkleHex;
        std::string versionHex, nbitsHex, ntimeHex;
        bool cleanJobs = false;
    };
    // Parsea El Array Params De Un mining.notify De Verdad, Con Su Array Merkle Anidado, Sin Contar Cadenas
    // Sueltas: Bitronics Manda Params Primero Y "Id"/"Method" Despues, Y Contar Cadenas Hasta El Final De
    // La Linea Colaba Esas Claves Y Convertia version/nbits/ntime En Falsas Ramas Merkle.
    bool parseMiningNotify(const std::string &line, NotifyJob &out, std::string &error);

    // Respuesta A mining.subscribe Ya Parseada.
    struct SubscribeResult
    {
        std::string extranonce1Hex; // Puede Venir Vacio En Pools Raras: Vale Igual
        int extranonce2Size = 4;
    };
    // Parsea La Respuesta Al Subscribe ( Id=1 ) Como JSON De Verdad, Sin Contar Cadenas Ni Buscar La Ultima
    // Coma: Bitronics Manda Los Campos En Orden Distinto ( Como En Notify, params/result Primero E id/error
    // Despues ) Y Con El Metodo Viejo El Extranonce2_size Salia De Tras La Ultima Coma ( De "Error":null,
    // Por Ejemplo ) Y Un Error De La Pool Se Leia Como "Sin Respuesta Valida" Tras Esperar El Timeout.
    // Acepta Id Numerico O Cadena ( "1" ), Result [[Subs], Extranonce1, Extranonce2_size] Con El Tamano
    // Numerico O Cadena, Result [Extranonce1, Tamano] Sin Subs Y Result Como Objeto {Extranonce1,
    // Extranonce2_size}. Si No Vale, Error Dice El Motivo Concreto, Error De La Pool Incluido, Para El Log.
    bool parseSubscribeResponse(const std::string &line, SubscribeResult &out,
                                std::string &error);
    // Nombres Y User-Agent Del mining.subscribe En Orden De Intento: Primero El Nombre Original Largo ( Con
    // BARRA ) En Cualquier Pool; Si El Subscribe No Entra, Un Unico Reintento Por Ciclo De Conexion Con
    // NerdMinerV2/<Version>.
    std::vector<std::string> subscribeUserAgents();
    // Id De Una Respuesta Stratum, Numerico O Cadena Numerica. False ( Con El Motivo En Error ) Si Es Una
    // Notificacion ( Method Presente ), Falta El Id, Es Null O No Es Un Entero.
    bool parseStratumResponseId(const std::string &line, int &id,
                                std::string &error);

    std::string formatHashrate(double hs);
    // Variantes De Mas A Menos Decimales Para Encajar En Un Ancho Dado: 55.12 KH/s, 999.99 KH/s, 1.00 MH/s,
    // 12.35 MH/s... Recortando Decimales Hasta Que Quepa.
    std::vector<std::string> formatHashrateVariants(double hs);
    int64_t nowEpoch();

} // Fin De Namespace M8ax