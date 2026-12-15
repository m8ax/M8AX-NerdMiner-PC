// M8AX - Configuracion: config.ini Junto Al Ejecutable
#pragma once
#include <string>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>

namespace m8ax
{

    struct Config
    {
        std::string pool = "solobtc.nmminer.com";
        int port = 3333;
        // EJEMPLO: Cambia Esta Wallet Por La Tuya En config.ini Antes De Minar, Que Si No Minas Para Otro.
        std::string wallet = "bc1qEJEMPLO_CAMBIA_ESTA_WALLET_EN_CONFIG_INI";
        std::string worker = "M8AX-PC"; // Nombre En La Pool: wallet.worker
        std::string password = "x";
        int threads = 0;             // 0 = Todos Los Hilos Logicos
        std::string engine = "auto"; // Motor SHA: auto/escalar/sse2/avx2/shani
        bool sound = true;
        bool autoScreen = false;    // Modo Auto: Cambio Automatico Cada 60 s
        std::string telegramToken;  // Vacio = Desactivado
        std::string telegramChatId; // Vacio = Desactivado
        int telegramMinutes = 120;  // 5..1440 ( 5 Min A 24 H ), Con Clamp Al Cargar
        int webPort = 8080;         // Servidor Web Local; 0 = Desactivado
        std::string webUser;        // Opcional; Vacio = Sin Clave, Solo Red Local
        std::string webPassword;    // Opcional; Nunca Hay Clave Fija Incrustada
        // Automatico Por IP Como El Firmware ( Ipify + ip-Api + ipwho.is ): Nadie Tiene Que Fijar
        // Coordenadas. Esto Solo Queda Como Opcion No Anunciada, Igual Que WX_LAT_FIJA=999 ( Automatico )
        // En El Firmware, Por Si Alguien Lo Pone A Mano En Su config.ini.
        double latFija = 999.0, lonFija = 999.0;
        std::string ciudadFija;
        bool lugarFijo() const
        {
            return latFija >= -90.0 && latFija <= 90.0 &&
                   lonFija >= -180.0 && lonFija <= 180.0;
        }
        std::string path; // Ruta Del config.ini Que Se Uso

        bool walletIsExample() const
        {
            return wallet.empty() || wallet.find("EJEMPLO") != std::string::npos;
        }
    };

    static inline std::string trimStr(std::string s)
    {
        auto notSpace = [](unsigned char c)
        { return !std::isspace(c); };
        s.erase(s.begin(), std::find_if(s.begin(), s.end(), notSpace));
        s.erase(std::find_if(s.rbegin(), s.rend(), notSpace).base(), s.end());
        return s;
    }

    static inline bool writeDefaultConfig(const std::string &path)
    {
        std::ofstream f(path);
        if (!f)
            return false;
        f << "; ============================================================\n"
          << ";  M8AX NerdMiner PC - Configuración\n"
          << ";  Copia Este Fichero Junto Al .Exe ( O Déjalo Aquí Si Compilas\n"
          << ";  Y Ejecutas Desde La Carpeta Del Proyecto ) Y Cambia La Wallet.\n"
          << "; ============================================================\n"
          << "\n"
          << "[minero]\n"
          << "pool = solobtc.nmminer.com\n"
          << "puerto = 3333\n"
          << "wallet = bc1qEJEMPLO_CAMBIA_ESTA_WALLET_EN_CONFIG_INI\n"
          << "worker = M8AX-PC     ; Nombre Que Se Ve En La Pool ( Wallet.Worker )\n"
          << "password = x\n"
          << "threads = 0          ; 0 = Todos Los Hilos Lógicos Del PC\n"
          << "motor = auto         ; Motor SHA-256: Auto/Escalar/Sse2/Avx2/Shani\n"
          << "sonido = 1           ; 1 = Pitidos A La Hora En Punto, A Y Media Y Si Minas Un Bloque, 0 = Silencio\n"
          << "pantalla_automatica = 0   ; 1 = Modo Auto, Cambia Cada 60 Segundos\n"
          << "\n"
          << "[telegram]\n"
          << "; Opcional: Crea Un Bot Con @BotFather Y Pon Aquí Token Y Chat Id.\n"
          << "token =\n"
          << "chat_id =\n"
          << "cada_minutos = 120   ; De 5 A 1440 ( 5 Min A 24 H ); Fuera De Rango Se Ajusta\n"
          << "\n"
          << "[web]\n"
          << "; Servidor Web Local Como El Del Firmware: http://IP-DEL-PC:Puerto\n"
          << "puerto_web = 8080    ; 0 = Desactivado\n"
          << "usuario_web =        ; Opcional; Vacío = Sin Clave, Solo Red Local\n"
          << "clave_web =\n";
        return true;
    }

    static inline Config loadConfig(const std::string &path)
    {
        Config c;
        c.path = path;
        std::ifstream f(path);
        if (!f)
        {
            writeDefaultConfig(path);
            return c;
        }
        std::string line;
        while (std::getline(f, line))
        {
            // BOM UTF-8 Al Principio ( Bloc De Notas De Windows ) Y CR Al Final: Sin Quitarlos La Primera
            // Clave No Casaba Y Se Quedaba El Valor Por Defecto
            if (line.size() >= 3 && (unsigned char)line[0] == 0xEF &&
                (unsigned char)line[1] == 0xBB && (unsigned char)line[2] == 0xBF)
                line = line.substr(3);
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            size_t hashPos = line.find_first_of(";#");
            // No Recortar El ';' Dentro De Valores Con URL O Token: Solo Si Va Tras Un Espacio.
            if (hashPos != std::string::npos && hashPos > 0 &&
                (line[hashPos - 1] == ' ' || line[hashPos - 1] == '\t'))
                line = line.substr(0, hashPos);
            size_t eq = line.find('=');
            if (eq == std::string::npos)
                continue;
            std::string key = trimStr(line.substr(0, eq));
            std::string val = trimStr(line.substr(eq + 1));
            std::transform(key.begin(), key.end(), key.begin(),
                           [](unsigned char ch)
                           { return char(std::tolower(ch)); });
            if (key == "pool")
                c.pool = val;
            else if (key == "puerto" || key == "port")
                c.port = std::atoi(val.c_str());
            else if (key == "wallet")
                c.wallet = val;
            else if (key == "worker")
                c.worker = val;
            else if (key == "password")
                c.password = val;
            else if (key == "threads" || key == "hilos")
                c.threads = std::atoi(val.c_str());
            else if (key == "motor" || key == "engine")
                c.engine = val;
            else if (key == "sonido" || key == "sound")
                c.sound = std::atoi(val.c_str()) != 0;
            else if (key == "pantalla_automatica")
                c.autoScreen = std::atoi(val.c_str()) != 0;
            else if (key == "token")
                c.telegramToken = val;
            else if (key == "chat_id")
                c.telegramChatId = val;
            else if (key == "cada_minutos")
                c.telegramMinutes = std::clamp(std::atoi(val.c_str()), 5, 1440);
            else if (key == "puerto_web" || key == "web_port" ||
                     key == "puerto web" || key == "webport")
                c.webPort = std::atoi(val.c_str());
            else if (key == "usuario_web")
                c.webUser = val;
            else if (key == "clave_web")
                c.webPassword = val;
            else if ((key == "latitud" || key == "lat") && !val.empty())
            {
                std::string v = val; // Coma Decimal De Aqui: 42,36 Vale
                std::replace(v.begin(), v.end(), ',', '.');
                c.latFija = std::atof(v.c_str());
            }
            else if ((key == "longitud" || key == "lon") && !val.empty())
            {
                std::string v = val;
                std::replace(v.begin(), v.end(), ',', '.');
                c.lonFija = std::atof(v.c_str());
            }
            else if (key == "ciudad")
                c.ciudadFija = val;
        }
        if (trimStr(c.worker).empty())
            c.worker = "M8AX-PC";
        if (c.port <= 0 || c.port > 65535)
            c.port = 3333;
        if (c.webPort < 0 || c.webPort > 65535)
            c.webPort = 8080;
        c.telegramMinutes = std::clamp(c.telegramMinutes, 5, 1440);
        return c;
    }

} // Fin De Namespace M8ax