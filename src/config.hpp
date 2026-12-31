// M8AX - Configuracion: config.ini Junto Al Ejecutable
#pragma once
#include <string>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <mutex>
#include <system_error>
#include <vector>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

namespace m8ax
{

    struct Config
    {
        std::string pool = "solobtc.nmminer.com";
        int port = 3333;
        // EJEMPLO: Cambia Esta Wallet Por La Tuya En config.ini Antes De Minar, Que Si No Minas Para Otro.
        std::string wallet = "bc1qEJEMPLO_CAMBIA_ESTA_WALLET_EN_CONFIG_INI";
        std::string worker = "M8AX-PC";
        std::string password = "x";
        // 0 = Automatico, Deja 2 Hilos Libres Para Poder Usar El PC. -1 = Todos Los Hilos Que Ve
        // Windows ( Administrador De Tareas, Rendimiento, CPU, Procesadores Logicos, Que Con
        // Hyperthreading Son El Doble Que Los Nucleos Fisicos ). Positivo = Ese Numero Exacto.
        int threads = 0;
        std::string engine = "auto"; // Motor SHA: auto/escalar/sse2/avx2/shani
        bool sound = true;
        bool autoScreen = false;
        // Mi Horario De Minar Al Arrancar: 1 = Todo El Tiempo, 2 = De
        // Dia De 8h A 20h, 3 = De Noche De 20h A 8h. Otro Numero = 1.
        int horario = 1;
        std::string telegramToken;
        std::string telegramChatId;
        int telegramMinutes = 120; // De 5 A 1440 ( 5 Min A 24 H ), Si Pones Otro Lo Ajusto
        int webPort = 8080;        // Servidor Web Local; 0 = Desactivado
        std::string webUser;       // Opcional; Vacio = Sin Clave, Solo Red Local
        std::string webPassword;   // Opcional; Yo No Pongo Ninguna Clave Fija
        // Mi Ciudad Sale Sola Por La IP, Como En Mi Firmware ( Ipify +
        // ip-Api + ipwho.is ). Esto Solo Esta Por Si Alguien Pone Las
        // Coordenadas A Mano En Su config.ini, Igual Que WX_LAT_FIJA=999
        // En Mi Firmware. Normalmente Ni Se Usa.
        double latFija = 999.0, lonFija = 999.0;
        std::string ciudadFija;
        bool lugarFijo() const
        {
            return latFija >= -90.0 && latFija <= 90.0 &&
                   lonFija >= -180.0 && lonFija <= 180.0;
        }
        std::string path;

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

    // Escribo al lado y renombro encima: si se va la luz a medias,
    // tu config.ini sigue entero y no a medio escribir. El temporal
    // lleva nombre unico, que el menu y la web pueden guardar a la
    // vez y no quiero que se pisen el mismo fichero.
    static inline bool escribeAtomicoConfig(const std::string &path,
                                            const std::string &todo)
    {
        if (path.empty())
            return false;
        static std::atomic<unsigned long long> contador{0};
        for (int i = 0; i < 20; i++)
        {
            std::string tmp =
                path + ".tmp" +
                std::to_string((unsigned long long)
                                   std::chrono::steady_clock::now()
                                       .time_since_epoch()
                                       .count()) +
                "-" + std::to_string(++contador);
            std::FILE *f = std::fopen(tmp.c_str(), "wbx");
            if (!f)
                continue;
            bool ok = todo.empty() ||
                      std::fwrite(todo.data(), 1, todo.size(), f) ==
                          todo.size();
            if (ok && std::fflush(f) != 0)
                ok = false;
            if (ok)
            {
#ifdef _WIN32
                _commit(_fileno(f));
#else
                ::fsync(::fileno(f)); // Si el disco no quiere, sigo igual
#endif
            }
            if (std::fclose(f) != 0)
                ok = false;
            if (!ok)
            {
                std::remove(tmp.c_str());
                return false;
            }
            std::error_code ec;
            std::filesystem::rename(tmp, path, ec);
            if (ec)
            {
                std::remove(tmp.c_str());
                return false;
            }
            return true;
        }
        return false;
    }

    static inline bool writeDefaultConfig(const std::string &path)
    {
        std::ostringstream f;
        f << "; ============================================================\n"
          << ";  M8AX NerdMiner PC - Configuración\n"
          << ";  Pon Tu Wallet Aquí Abajo, Que Si Dejas La De Ejemplo\n"
          << ";  Minas Para Otro Y Eso No Tiene Ninguna Gracia.\n"
          << "; ============================================================\n"
          << "\n"
          << "[minero]\n"
          << "pool = solobtc.nmminer.com\n"
          << "puerto = 3333\n"
          << "wallet = bc1qEJEMPLO_CAMBIA_ESTA_WALLET_EN_CONFIG_INI\n"
          << "worker = M8AX-PC          ; Nombre Que Se Ve En La Pool ( Wallet.Worker )\n"
          << "password = x\n"
          << "threads = 0               ; 0 = Automático, Deja 2 Hilos Libres Para Poder Usar El PC, -1 = Todos Los Hilos Que Ve Windows ( En El Administrador De Tareas, Rendimiento, CPU, Procesadores Lógicos, Que Con Hyperthreading Son El Doble Que Los Núcleos Físicos ), Un Número Positivo = Ese Número Exacto De Hilos\n"
          << "motor = auto              ; Motor SHA-256: Auto/Escalar/Sse2/Avx2/Shani\n"
          << "sonido = 1                ; 1 = Pitidos A La Hora En Punto, A Y Media Y Si Minas Un Bloque, 0 = Silencio\n"
          << "pantalla_automatica = 0   ; 1 = Modo Auto, Cambia Cada 60 Segundos\n"
          << "horario = 1               ; 1 = Minar Todo El Tiempo, 2 = Minar Por El Día De 8h A 20h, 3 = Minar De 20h A 8h Por La Noche\n"
          << "\n"
          << "[telegram]\n"
          << "; Opcional: Crea Un Bot Con @BotFather Y Pon Aquí Token Y Chat Id.\n"
          << "token =\n"
          << "chat_id =\n"
          << "cada_minutos = 120        ; De 5 A 1440 ( 5 Min A 24 H ); Si Pones Otro Número, Lo Ajusto\n"
          << "\n"
          << "[web]\n"
          << "; Servidor Web Local Como El Del Firmware: http://IP-DEL-PC:Puerto\n"
          << "puerto_web = 8080         ; 0 = Desactivado\n"
          << "usuario_web =             ; Opcional; Vacío = Sin Clave, Solo Red Local\n"
          << "clave_web =\n";
        return escribeAtomicoConfig(path, f.str());
    }

    static inline Config loadConfig(const std::string &path)
    {
        Config c;
        c.path = path;
        std::ifstream f(path);
        if (!f)
        {
            // Solo creo el de ejemplo si no hay fichero. Si el tuyo
            // existe y no lo puedo leer, no te lo piso con el mio.
            std::error_code ec;
            if (!std::filesystem::exists(path, ec) && !ec)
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
            // Ojo: Un ';' Dentro De Una URL O Un Token No Es Comentario. Solo Si Va Tras Un Espacio.
            for (size_t i = 1; i < line.size(); i++)
            {
                if ((line[i] == ';' || line[i] == '#') &&
                    (line[i - 1] == ' ' || line[i - 1] == '\t'))
                {
                    line = line.substr(0, i);
                    break;
                }
            }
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
            else if (key == "horario")
            {
                int h = std::atoi(val.c_str());
                c.horario = (h == 2 || h == 3) ? h : 1;
            }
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

    // Grabo un numero en mi config.ini tocando solo su linea: ni la
    // password, ni el motor, ni la latitud/longitud/ciudad que hayas
    // puesto a mano, ni los comentarios. Si la clave esta repetida
    // toco la ultima, que es la que vale al leerlo. Si no esta, la
    // meto debajo de su seccion. Y si el fichero no existe o no lo
    // puedo leer no invento uno a medias: vale para esta sesion.
    static inline bool guardaNumeroEnConfig(const std::string &path,
                                            const std::string &clave,
                                            const std::string &seccion,
                                            int valor,
                                            const std::string &lineaNueva)
    {
        if (path.empty())
            return false;
        // El menu y la web guardan por aqui: de uno en uno, que si
        // leen a la vez el segundo pisa el cambio del primero.
        static std::mutex candado;
        std::lock_guard<std::mutex> lk(candado);
        std::ifstream in(path, std::ios::binary);
        if (!in)
            return false;
        std::string todo;
        char trozo[8192];
        while (in)
        {
            in.read(trozo, sizeof trozo);
            todo.append(trozo, size_t(in.gcount()));
            if (todo.size() > size_t(1024) * 1024)
                return false; // Eso ya no es un config.ini normal
        }
        if (in.bad())
            return false;
        in.close();

        std::string salto = todo.find("\r\n") != std::string::npos
                                ? "\r\n"
                                : "\n";
        // Parto El Fichero En Lineas Y Guardo El Final De Cada Una Como
        // Estaba. Si Tu config.ini Va Con CRLF Sigue Con CRLF Y Si Va Con
        // LF Sigue Con LF, Que Si Te Lo Cambio Luego Se Te Jode El Fichero.
        std::vector<std::string> lineas;
        for (size_t i = 0; i < todo.size();)
        {
            size_t fin = todo.find('\n', i);
            if (fin == std::string::npos)
            {
                lineas.push_back(todo.substr(i));
                break;
            }
            lineas.push_back(todo.substr(i, fin - i + 1));
            i = fin + 1;
        }

        auto enMinusculas = [](std::string v)
        {
            std::transform(v.begin(), v.end(), v.begin(),
                           [](unsigned char ch)
                           { return char(std::tolower(ch)); });
            return v;
        };

        int donde = -1, cabecera = -1;
        for (size_t li = 0; li < lineas.size(); li++)
        {
            std::string sinFinal = lineas[li];
            while (!sinFinal.empty() &&
                   (sinFinal.back() == '\n' || sinFinal.back() == '\r'))
                sinFinal.pop_back();
            size_t base = 0; // BOM del Bloc de notas en la primera linea
            if (li == 0 && sinFinal.size() >= 3 &&
                (unsigned char)sinFinal[0] == 0xEF &&
                (unsigned char)sinFinal[1] == 0xBB &&
                (unsigned char)sinFinal[2] == 0xBF)
                base = 3;
            std::string limpia = trimStr(sinFinal.substr(base));
            if (limpia.empty() || limpia[0] == ';' || limpia[0] == '#')
                continue; // Un comentario no es mi clave
            if (limpia.front() == '[' && limpia.back() == ']')
            {
                if (cabecera < 0 &&
                    enMinusculas(trimStr(limpia.substr(
                        1, limpia.size() - 2))) == seccion)
                    cabecera = int(li);
                continue;
            }
            size_t eq = sinFinal.find('=', base);
            if (eq == std::string::npos)
                continue;
            if (enMinusculas(trimStr(sinFinal.substr(base, eq - base))) ==
                clave)
                donde = int(li);
        }

        if (donde >= 0)
        {
            // Cambio solo el numero de despues del igual y dejo el
            // resto de la linea como estaba, comentario incluido.
            std::string &linea = lineas[size_t(donde)];
            size_t p = linea.find('=') + 1;
            while (p < linea.size() &&
                   (linea[p] == ' ' || linea[p] == '\t'))
                p++;
            size_t q = p;
            while (q < linea.size() &&
                   std::string(" \t\r\n;#").find(linea[q]) ==
                       std::string::npos)
                q++;
            linea.replace(p, q - p, std::to_string(valor));
        }
        else if (cabecera >= 0)
        {
            if (lineas[size_t(cabecera)].empty() ||
                lineas[size_t(cabecera)].back() != '\n')
                lineas[size_t(cabecera)] += salto;
            lineas.insert(lineas.begin() + cabecera + 1,
                          lineaNueva + salto);
        }
        else
        {
            if (!todo.empty() && todo.back() != '\n')
                lineas.push_back(salto);
            if (!todo.empty())
                lineas.push_back(salto);
            lineas.push_back("[" + seccion + "]" + salto);
            lineas.push_back(lineaNueva + salto);
        }

        std::string salida;
        for (const std::string &l : lineas)
            salida += l;
        return escribeAtomicoConfig(path, salida);
    }

    static inline bool guardaHorarioEnConfig(const std::string &path,
                                             int horario)
    {
        if (horario < 1 || horario > 3)
            return false;
        return guardaNumeroEnConfig(
            path, "horario", "minero", horario,
            "horario = " + std::to_string(horario) +
                "          ; 1 = Minar Todo El Tiempo, 2 = Minar Por El Día De 8h A 20h, 3 = Minar De 20h A 8h Por La Noche");
    }

    static inline bool guardaMinutosTelegramEnConfig(
        const std::string &path, int minutos)
    {
        if (minutos < 5 || minutos > 1440)
            return false;
        return guardaNumeroEnConfig(
            path, "cada_minutos", "telegram", minutos,
            "cada_minutos = " + std::to_string(minutos) +
                "        ; De 5 A 1440 ( 5 Min A 24 H ); Si Pones Otro Número, Lo Ajusto");
    }

}