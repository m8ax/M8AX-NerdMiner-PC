// M8AX - El SSD Junto Al Exe ( Ver sdcard.hpp ). Std::filesystem Y Sin Dependencias, Que No Hace Falta
// Mas.
#include "sdcard.hpp"
#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
namespace m8ax
{

    static const char *MESES[12] = {"Enero", "Febrero", "Marzo", "Abril", "Mayo", "Junio",
                                    "Julio", "Agosto", "Septiembre", "Octubre",
                                    "Noviembre", "Diciembre"};

    static std::tm localTm(std::time_t t)
    {
        std::tm tm{};
#ifdef _WIN32
        localtime_s(&tm, &t);
#else
        localtime_r(&t, &tm);
#endif
        return tm;
    }

    std::string SdCard::root() const
    {
        return (fs::path(exeDir_) / "-M8AX-NerdMinerV2-PG-M8AX-Logs").string();
    }

    static fs::path carpetaMes(const std::string &root, const std::tm &tm)
    {
        char anio[32];
        snprintf(anio, sizeof anio, "M8AX-%04d", tm.tm_year + 1900);
        return fs::path(root) / anio / (std::string("M8AX-") + MESES[tm.tm_mon]);
    }

    bool SdCard::init()
    {
        std::error_code ec;
        fs::create_directories(carpetaMes(root(), localTm(std::time(nullptr))), ec);
        return fs::is_directory(root(), ec);
    }

    bool SdCard::guardaTelegram(const std::string &texto)
    {
        std::tm tm = localTm(std::time(nullptr));
        std::error_code ec;
        fs::path dir = carpetaMes(root(), tm);
        fs::create_directories(dir, ec);
        if (!fs::is_directory(dir, ec))
            return false;
        char nombre[64];
        snprintf(nombre, sizeof nombre, "M8AX-Telegram-%04d%02d%02d.TxT",
                 tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
        std::ofstream f(dir / nombre, std::ios::app | std::ios::binary);
        if (!f)
            return false;
        f << texto << "\n\n"; // Como El Firmware: Mensaje Y Dos Saltos
        f.flush();
        return bool(f);
    }

    std::string SdCard::espacioTexto() const
    {
        std::error_code ec;
        fs::space_info sp = fs::space(exeDir_, ec);
        // En El PC Es El SSD O Disco Junto Al exe, No Una microSD: Asi Se Dice
        // En Telegram, En La Web Y En Pantalla, Que Es Lo Que Pedi.
        if (ec)
            return "Espacio Libre En El SSD - Sin Disco";
        char b[128];
        snprintf(b, sizeof b, "Espacio Libre En El SSD - %llu/%llu MB",
                 (unsigned long long)(sp.available / 1048576ULL),
                 (unsigned long long)(sp.capacity / 1048576ULL));
        return b;
    }

    std::string SdCard::resolve(const std::string &rel) const
    {
        // Normaliza La Ruta Y La Confina Dentro De La Carpeta De Logs, Que Nadie Salga De Ahi.
        fs::path base = fs::path(root()).lexically_normal();
        fs::path p = (base / fs::u8path(rel)).lexically_normal();
        std::string bs = base.u8string(), ps = p.u8string();
        if (ps.size() < bs.size() || ps.compare(0, bs.size(), bs) != 0)
            return "";
        if (ps.size() > bs.size() && ps[bs.size()] != '/' && ps[bs.size()] != '\\')
            return "";
        return ps;
    }

    bool SdCard::list(const std::string &rel, std::vector<Entry> &out) const
    {
        std::string dir = resolve(rel);
        if (dir.empty())
            return false;
        std::error_code ec;
        if (!fs::is_directory(fs::u8path(dir), ec))
            return false;
        for (const auto &e : fs::directory_iterator(fs::u8path(dir), ec))
        {
            Entry en;
            en.name = e.path().filename().u8string();
            en.isDir = e.is_directory(ec);
            en.size = en.isDir ? 0 : e.file_size(ec);
            auto ft = e.last_write_time(ec);
            en.mtime = ec ? 0 : std::chrono::duration_cast<std::chrono::seconds>(ft.time_since_epoch() - fs::file_time_type::clock::now().time_since_epoch() + std::chrono::system_clock::now().time_since_epoch()).count();
            out.push_back(en);
        }
        return true;
    }

    bool SdCard::readFile(const std::string &rel, std::string &out) const
    {
        std::string p = resolve(rel);
        if (p.empty())
            return false;
        std::ifstream f(fs::u8path(p), std::ios::binary);
        if (!f)
            return false;
        out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
        return true;
    }

    bool SdCard::writeFile(const std::string &rel, const std::string &data) const
    {
        std::string p = resolve(rel);
        if (p.empty() || p == fs::path(root()).u8string())
            return false;
        std::error_code ec;
        fs::create_directories(fs::u8path(p).parent_path(), ec);
        std::ofstream f(fs::u8path(p), std::ios::binary | std::ios::trunc);
        if (!f)
            return false;
        f.write(data.data(), std::streamsize(data.size()));
        return bool(f);
    }

    bool SdCard::removePath(const std::string &rel) const
    {
        std::string p = resolve(rel);
        if (p.empty() || p == fs::path(root()).u8string())
            return false;
        std::error_code ec;
        return fs::remove_all(fs::u8path(p), ec) > 0;
    }

} // Fin De Namespace M8ax