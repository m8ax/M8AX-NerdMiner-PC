// M8AX - La "microSD" Del Firmware, Emulada En El SSD O Disco Junto Al .exe: Mismas
// Carpetas Y Ficheros Que El Firmware. En La Web Se Llama SSD.
// <exe>/-M8AX-NerdMinerV2-PG-M8AX-Logs/M8AX-<Anio>/M8AX-<Mes>/
//   M8AX-Telegram-<AAAAMMDD>.TxT   ( Append, Mensaje + "\N\N" )
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace m8ax
{

    class SdCard
    {
    public:
        explicit SdCard(std::string exeDir) : exeDir_(std::move(exeDir)) {}
        // Crea La Estructura De Carpetas ( Logs, Anio Y Mes De Hoy ). True Si Ha Ido Bien.
        bool init();
        std::string root() const; // .../-M8AX-NerdMinerV2-PG-M8AX-Logs
        std::string exeDir() const { return exeDir_; }
        // Igual Que sdGuardaTelegram() Del Firmware.
        bool guardaTelegram(const std::string &texto);
        // Igual Que sdEspacioTexto() Del Firmware: Texto Tal Cual Para El Mensaje De Telegram; La Web Lo
        // Ensena Como SSD.
        std::string espacioTexto() const;
        // Gestor Web: Rutas Relativas Dentro De La Carpeta De Logs, Sin Salir De Ahi.
        struct Entry
        {
            std::string name;
            bool isDir;
            uint64_t size;
            int64_t mtime;
        };
        bool list(const std::string &rel, std::vector<Entry> &out) const;
        bool readFile(const std::string &rel, std::string &out) const;
        bool writeFile(const std::string &rel, const std::string &data) const;
        bool removePath(const std::string &rel) const;     // Fichero O Carpeta Entera
        std::string resolve(const std::string &rel) const; // "" Si Se Sale De La Carpeta

    private:
        std::string exeDir_;
    };

} // Fin De Namespace M8ax