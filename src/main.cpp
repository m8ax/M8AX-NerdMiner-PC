// M8AX - NerdMiner En PC: Ventana Win32, Framebuffer 320x240 Escalado Y Pantalla Completa
// Monto La Pantalla Entera Aparte ( Bandas Negras, Imagen Escalada,
// Letra Y LEDs ) Y La Pego De Golpe Con Un BitBlt. Antes Pintaba
// Directo En La Ventana Y Se Veia Cada Paso: Eso Era El Parpadeo.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX // Que windows.h No Pise Std::min/std::max Con Sus Macros
#endif
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <cstdio>
#include <cstring>
#include <string>
#include "config.hpp"
#include "miner.hpp"
#include "netdata.hpp"
#include "gfx.hpp"
#include "screens.hpp"
#include "images.hpp"
#include "appstate.hpp"
#include "sdcard.hpp"
#include "webserver.hpp"
#include "leds.hpp"
#include <ctime>
#include <thread>
#if defined(_M_IX86) || defined(_M_X64)
#include <intrin.h>
#include <emmintrin.h> // SSE2 Para Escalar En Mi Atom Sin Quitar Hashrate
#elif defined(__i386__) || defined(__x86_64__)
#include <cpuid.h>
#include <emmintrin.h>
#endif
#include <random>

namespace m8ax
{
    int runSelfTest();
    int runBenchmark();
}
using namespace m8ax;

static Gfx g_gfx;
static Config g_cfg;
static StratumMiner *g_miner = nullptr;
static NetDataService *g_net = nullptr;
static InputState g_input;
static int g_screen = 0;
static bool g_auto = false;
static double g_autoTimer = 0;
static bool g_fullscreen = false;
static HMENU g_barraMenu = nullptr;
static HMENU g_menuOpciones = nullptr;
static RECT g_savedRect{};
static DWORD g_savedStyle = 0;
static int g_scaleX = 0, g_scaleY = 0, g_scaleW = 0, g_scaleH = 0;
static AppState g_state;
static LedController g_leds;
static LedOutput g_ledOut;
// Aqui Monto El Frame Entero Y Luego Lo Pego A Pantalla De Golpe
// ( Ver Render() ). Solo Lo Rehago Si Cambia El Tamano, Que Rehacerlo
// Cada Frame Es Gastar CPU Para Nada.
static HDC g_backDc = nullptr;
static HBITMAP g_backBmp = nullptr;
static HBITMAP g_backOld = nullptr;
static uint32_t *g_backBits = nullptr;
static int g_backW = 0, g_backH = 0;

// Mi Atom N270 Es Un Nucleo Fisico Con Hyperthread Y Grafica Ion Vieja.
// Solo Ahi Cambio Cosas: En El T8300, El 10210U Y El 5700U Todo Sigue
// Como Estaba, Que Van Perfectos. Ojo, Contar Hilos Logicos No Vale,
// Que El T8300 Tambien Tiene 2 Y Ese No Hay Que Tocarlo.
static bool esAtomFlojo()
{
    static int cache = -1;
    if (cache >= 0)
        return cache != 0;
    cache = 0;
#if defined(_M_IX86) || defined(_M_X64) || defined(__i386__) || defined(__x86_64__)
    char marca[49] = {};
    unsigned int maxExt = 0;
#if defined(_MSC_VER)
    int regs[4] = {};
    __cpuid(regs, int(0x80000000));
    maxExt = unsigned(regs[0]);
    if (maxExt >= 0x80000004)
        for (int i = 0; i < 3; i++)
        {
            __cpuid(regs, int(0x80000002) + i);
            std::memcpy(marca + i * 16, regs, 16);
        }
#else
    maxExt = __get_cpuid_max(0x80000000, nullptr);
    if (maxExt >= 0x80000004)
        for (int i = 0; i < 3; i++)
        {
            unsigned a, b, c, d;
            __cpuid_count(0x80000002 + i, 0, a, b, c, d);
            unsigned r[4] = {a, b, c, d};
            std::memcpy(marca + i * 16, r, 16);
        }
#endif
    if (std::strstr(marca, "Atom"))
        cache = 1;
#endif
    if (!cache)
    {
        DWORD bytes = 0;
        GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &bytes);
        if (bytes && GetLastError() == ERROR_INSUFFICIENT_BUFFER)
        {
            std::vector<char> bufer(bytes);
            if (GetLogicalProcessorInformationEx(
                    RelationProcessorCore,
                    reinterpret_cast<SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *>(bufer.data()),
                    &bytes))
            {
                int fisicos = 0;
                const char *q = bufer.data(), *fin = q + bytes;
                while (q + sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX) <= fin)
                {
                    const auto *e = reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX *>(q);
                    if (e->Size == 0 || q + e->Size > fin)
                        break;
                    if (e->Relationship == RelationProcessorCore)
                        fisicos++;
                    q += e->Size;
                }
                if (fisicos == 1)
                    cache = 1;
            }
        }
    }
    return cache != 0;
}

// En Mi Atom Escalo Yo Por Software, En Todas Las Pantallas, Y El
// Driver De La Ion No Escala Nada Nunca: Solo Recibe El BitBlt Final.
// Con HALFTONE Era El Driver El Que Escalaba Y Ahi Se Quedaba Tieso,
// Con La Nieve Parada Y El VNC En Tablero. Bilineal Igual De Suave,
// Nada Pixelado, Y Sin Bajar fps En Ninguna Pantalla.
//
// Para Que No Quite Hashrate: Si El Frame Es Identico Ni Se Presenta
// ( Eso Ya Estaba ), Y Si Solo Cambia Un Trozo Solo Escalo Las Bandas
// Y Columnas Que Cambiaron Contra El Frame Anterior. En Pantallas
// Quietas Cambian Unos Digitos Una Vez Por Segundo Y El Resto Ni Se
// Toca. Buffers Reutilizados, Sin Reservar Nada Por Frame. La Pasada
// Horizontal Se Guarda Por Fila Fuente Y La Vertical Mezcla Dos
// Filas Ya Hechas, Con SSE2 Si La CPU Lo Tiene. En Los Demas PCs Ni
// Se Llama A Esto: HALFTONE Como Siempre.
static bool tieneSSE2()
{
    static int cache = -1;
    if (cache >= 0)
        return cache != 0;
    cache = 0;
#if defined(_M_IX86) || defined(_M_X64) || defined(__i386__) || defined(__x86_64__)
#if defined(_MSC_VER)
    int regs[4] = {};
    __cpuid(regs, 1);
    if (regs[3] & (1 << 26))
        cache = 1;
#else
    unsigned a, b, c, d;
    if (__get_cpuid(1, &a, &b, &c, &d) && (d & bit_SSE2))
        cache = 1;
#endif
#endif
    return cache != 0;
}

static inline uint32_t mezclaPx(uint32_t a, uint32_t b, int w)
{
    if (w == 0 || a == b)
        return a;
    if (w == 256)
        return b;
    // Rojo Y Azul Juntos Y Verde Aparte, Entero Y Sin Salirse De 32
    // Bits: Los Pesos Suman 256 Y El Maximo Cabe Justo.
    uint32_t rb = (((a & 0xFF00FFu) * uint32_t(256 - w) +
                    (b & 0xFF00FFu) * uint32_t(w)) >>
                   8) &
                  0xFF00FFu;
    uint32_t g = (((a & 0xFF00u) * uint32_t(256 - w) +
                   (b & 0xFF00u) * uint32_t(w)) >>
                  8) &
                 0xFF00u;
    return rb | g;
}

// Escala El Framebuffer 320x240 A w x h Dentro De dst, En ( ox, oy )
// Y Con Su Ancho De Fila dstStride. Si fbAntes No Es Nulo, Solo
// Rehago Lo Que Cambio Contra Ese Frame; El Resto De dst Se Queda
// Como Estaba, Que Ya Era Lo Mismo.
static void escalaSoftwareAtom(const uint32_t *fb, const uint32_t *fbAntes,
                               uint32_t *dst, int dstStride,
                               int ox, int oy, int w, int h)
{
    static std::vector<int> mapaX, pesoX, invX0, invX1, mapaY, pesoY;
    static std::vector<uint32_t> inter; // Filas Fuente Ya Escaladas En X
    static int mapaW = 0, mapaH = 0;
    if (mapaW != w || mapaH != h)
    {
        mapaW = w;
        mapaH = h;
        mapaX.resize(w);
        pesoX.resize(w);
        invX0.assign(FB_W, w);
        invX1.assign(FB_W, 0);
        for (int x = 0; x < w; x++)
        {
            int v = int(((x + 0.5) * FB_W / w - 0.5) * 256.0);
            if (v < 0)
                v = 0;
            if (v > (FB_W - 1) * 256)
                v = (FB_W - 1) * 256;
            mapaX[x] = v >> 8;
            pesoX[x] = v & 255;
            int x1 = mapaX[x] + 1 < FB_W ? mapaX[x] + 1 : mapaX[x];
            invX0[mapaX[x]] = std::min(invX0[mapaX[x]], x);
            invX1[mapaX[x]] = std::max(invX1[mapaX[x]], x + 1);
            invX0[x1] = std::min(invX0[x1], x);
            invX1[x1] = std::max(invX1[x1], x + 1);
        }
        // Al Encoger, Alguna Columna Fuente Puede No Tocar Ninguna De
        // Salida: Su Hueco Es El De La Siguiente, Para No Dejar Nada
        // Sin Pintar Si Cambia Solo Ella.
        for (int x = FB_W - 2; x >= 0; x--)
            if (invX1[x] == 0)
            {
                invX0[x] = invX0[x + 1];
                invX1[x] = invX1[x + 1];
            }
        mapaY.resize(h);
        pesoY.resize(h);
        for (int y = 0; y < h; y++)
        {
            int v = int(((y + 0.5) * FB_H / h - 0.5) * 256.0);
            if (v < 0)
                v = 0;
            if (v > (FB_H - 1) * 256)
                v = (FB_H - 1) * 256;
            mapaY[y] = v >> 8;
            pesoY[y] = v & 255;
        }
        if (int(inter.size()) != w * FB_H)
            inter.resize(size_t(w) * FB_H);
    }

    // Que Columnas Cambiaron En Cada Fila Fuente. Sin Frame Anterior,
    // Todo. Comparar Filas Con memcmp Es Barato Y La Mayoria Ni Se
    // Mira Mas.
    int cambio0[FB_H], cambio1[FB_H];
    for (int sy = 0; sy < FB_H; sy++)
    {
        if (!fbAntes)
        {
            cambio0[sy] = 0;
            cambio1[sy] = FB_W;
            continue;
        }
        const uint32_t *fila = fb + sy * FB_W;
        const uint32_t *antes = fbAntes + sy * FB_W;
        if (std::memcmp(fila, antes, FB_W * sizeof(uint32_t)) == 0)
        {
            cambio0[sy] = FB_W;
            cambio1[sy] = 0;
            continue;
        }
        int x0 = 0, x1 = FB_W;
        while (fila[x0] == antes[x0])
            x0++;
        while (fila[x1 - 1] == antes[x1 - 1])
            x1--;
        cambio0[sy] = x0;
        cambio1[sy] = x1;
    }

    // Pasada Horizontal: Solo Las Filas Que Cambiaron Y Sus Vecinas,
    // Que La Vertical Mezcla Cada Fila Con La Siguiente. El Tramo De
    // Cada Fila Es La Union De Lo Cambiado En Ella Y En Sus Vecinas,
    // Para Que La Vertical Nunca Lea Un Trozo Viejo.
    for (int sy = 0; sy < FB_H; sy++)
    {
        int c0 = FB_W, c1 = 0;
        for (int v = sy - 1; v <= sy + 1; v++)
            if (v >= 0 && v < FB_H && cambio1[v] > cambio0[v])
            {
                c0 = std::min(c0, cambio0[v]);
                c1 = std::max(c1, cambio1[v]);
            }
        if (c1 <= c0)
            continue;
        int xIni = invX0[c0], xFin = invX1[c1 - 1];
        const uint32_t *fila = fb + sy * FB_W;
        uint32_t *d = inter.data() + size_t(sy) * w;
        for (int x = xIni; x < xFin; x++)
        {
            int x0 = mapaX[x];
            int x1 = x0 + 1 < FB_W ? x0 + 1 : x0;
            d[x] = mezclaPx(fila[x0], fila[x1], pesoX[x]);
        }
    }

    // Pasada Vertical: Solo Las Filas De Salida Que Toca Lo Cambiado
    // Y Solo Su Tramo De Columnas.
    bool sse2 = tieneSSE2();
    for (int y = 0; y < h; y++)
    {
        int y0 = mapaY[y], wy = pesoY[y];
        int y1 = y0 + 1 < FB_H ? y0 + 1 : y0;
        int c0 = FB_W, c1 = 0;
        if (cambio1[y0] > cambio0[y0])
        {
            c0 = std::min(c0, cambio0[y0]);
            c1 = std::max(c1, cambio1[y0]);
        }
        if (cambio1[y1] > cambio0[y1])
        {
            c0 = std::min(c0, cambio0[y1]);
            c1 = std::max(c1, cambio1[y1]);
        }
        if (c1 <= c0)
            continue;
        int xIni = invX0[c0], xFin = invX1[c1 - 1];
        const uint32_t *a = inter.data() + size_t(y0) * w;
        const uint32_t *b = inter.data() + size_t(y1) * w;
        uint32_t *d = dst + size_t(oy + y) * dstStride + ox;
        if (wy == 0 || y0 == y1)
        {
            std::memcpy(d + xIni, a + xIni,
                        size_t(xFin - xIni) * sizeof(uint32_t));
            continue;
        }
        int x = xIni;
#if defined(_M_IX86) || defined(_M_X64) || defined(__i386__) || defined(__x86_64__)
        if (sse2)
        {
            __m128i cero = _mm_setzero_si128();
            __m128i wa = _mm_set1_epi16(short(256 - wy));
            __m128i wb = _mm_set1_epi16(short(wy));
            for (; x + 4 <= xFin; x += 4)
            {
                __m128i pa = _mm_loadu_si128(
                    reinterpret_cast<const __m128i *>(a + x));
                __m128i pb = _mm_loadu_si128(
                    reinterpret_cast<const __m128i *>(b + x));
                __m128i a0 = _mm_unpacklo_epi8(pa, cero);
                __m128i a1 = _mm_unpackhi_epi8(pa, cero);
                __m128i b0 = _mm_unpacklo_epi8(pb, cero);
                __m128i b1 = _mm_unpackhi_epi8(pb, cero);
                __m128i r0 = _mm_srli_epi16(
                    _mm_add_epi16(_mm_mullo_epi16(a0, wa),
                                  _mm_mullo_epi16(b0, wb)),
                    8);
                __m128i r1 = _mm_srli_epi16(
                    _mm_add_epi16(_mm_mullo_epi16(a1, wa),
                                  _mm_mullo_epi16(b1, wb)),
                    8);
                _mm_storeu_si128(reinterpret_cast<__m128i *>(d + x),
                                 _mm_packus_epi16(r0, r1));
            }
        }
#endif
        for (; x < xFin; x++)
            d[x] = mezclaPx(a[x], b[x], wy);
    }
}

static void releaseBackBuffer()
{
    if (g_backDc && g_backOld)
        SelectObject(g_backDc, g_backOld);
    if (g_backBmp)
        DeleteObject(g_backBmp);
    if (g_backDc)
        DeleteDC(g_backDc);
    g_backDc = nullptr;
    g_backBmp = nullptr;
    g_backOld = nullptr;
    g_backBits = nullptr;
    g_backW = g_backH = 0;
}

static bool g_animActiva = false;
static bool ensureBackBuffer(HWND hwnd, int w, int h)
{
    if (g_backDc && g_backW == w && g_backH == h)
        return true;
    // Revoloteando Al Arrancar El Tamano Cambia En Cada Frame: Si El
    // Doble Buffer Ya Es Tan Grande Como El Tamano Final, Se Reutiliza
    // Tal Cual Y Se Pinta Solo El Trozo Que Toca. Recrear El Bitmap 60
    // Veces Por Segundo Seria Gastar CPU Para Nada.
    if (g_animActiva && g_backDc && g_backW >= w && g_backH >= h)
        return true;
    releaseBackBuffer();
    HDC screen = GetDC(hwnd);
    if (!screen)
        return false;
    g_backDc = CreateCompatibleDC(screen);
    // DIB De 32 Bits Como Mi Framebuffer: La Letra Sale Nitida Y El
    // BitBlt Final Es Copiar Y Ya Esta, Sin Convertir Nada.
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void *bits = nullptr;
    g_backBmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits,
                                 nullptr, 0);
    ReleaseDC(hwnd, screen);
    if (!g_backDc || !g_backBmp)
    {
        releaseBackBuffer();
        return false;
    }
    g_backOld = (HBITMAP)SelectObject(g_backDc, g_backBmp);
    g_backBits = static_cast<uint32_t *>(bits);
    g_backW = w;
    g_backH = h;
    return true;
}

static std::string exeDir()
{
    char path[MAX_PATH];
    GetModuleFileNameA(nullptr, path, MAX_PATH);
    std::string p = path;
    size_t slash = p.find_last_of("\\/");
    return slash == std::string::npos ? "." : p.substr(0, slash);
}

static void toggleFullscreen(HWND hwnd)
{
    if (!g_fullscreen)
    {
        g_savedStyle = GetWindowLong(hwnd, GWL_STYLE);
        GetWindowRect(hwnd, &g_savedRect);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        GetMonitorInfo(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);
        // En Pantalla Completa La Barra De Menu Desaparece, Que Ahi
        // Solo Quiero Mi Pantalla. Al Salir Vuelve Tal Cual Estaba.
        SetMenu(hwnd, nullptr);
        SetWindowLong(hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                     mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_FRAMECHANGED);
        g_fullscreen = true;
        ShowCursor(FALSE);
    }
    else
    {
        SetWindowLong(hwnd, GWL_STYLE, g_savedStyle);
        if (g_barraMenu)
            SetMenu(hwnd, g_barraMenu);
        SetWindowPos(hwnd, nullptr, g_savedRect.left, g_savedRect.top,
                     g_savedRect.right - g_savedRect.left,
                     g_savedRect.bottom - g_savedRect.top,
                     SWP_FRAMECHANGED | SWP_NOZORDER);
        g_fullscreen = false;
        ShowCursor(TRUE);
    }
}

static void nextScreen(int delta)
{
    g_screen = (g_screen + delta + SCREEN_COUNT) % SCREEN_COUNT;
    g_state.screen = g_screen;
    g_autoTimer = 0;
}

// Al Minimizar Escondo La Ventana Y Dejo Solo El Icono Junto Al
// Reloj, Con El Hashrate Al Pasar El Raton. El Minero Sigue Minando
// Igual Y La Web, Los LEDs Y Los Pitidos Tambien. Lo Unico Que Paro
// Es Dibujar Una Ventana Que Nadie Ve, Que Esa CPU Es Para Minar.
// Doble Clic En El Icono Y Vuelve; Salir Cierra De Verdad.
#define WM_TRAYICON (WM_APP + 1)
static const UINT TRAY_ICON_ID = 1;
static const UINT ID_TRAY_RESTORE = 1001;
static const UINT ID_TRAY_EXIT = 1002;
static const UINT ID_HORARIO_SIEMPRE = 1003;
static const UINT ID_HORARIO_NOCHE = 1004;
static const UINT ID_HORARIO_DIA = 1005;
static const UINT ID_YOUTUBE = 1006;
static const UINT ID_PAYPAL = 1007;
static const UINT ID_SERVIDOR_WEB = 1008;
static const UINT ID_NFTS = 1009;
static const UINT ID_PANTALLA_BASE = 2000; // + Numero De Pantalla, 0 A 50
static HMENU g_gruposPantallas[6] = {};
static HICON g_iconBig = nullptr;
static HICON g_iconSmall = nullptr;
static bool g_inTray = false;
// Al Volver De La Bandeja Windows Puede Haber Tirado Mi Superficie Y
// Ensenarme Negro Con Solo Los LEDs: El Primer Frame Se Pinta Entero
// Aunque Sea Igual Al De Antes De Minimizar, Sin Fiarme De La Cache.
static bool g_forzarFrame = false;
static UINT g_taskbarCreatedMsg = 0;      // explorer.exe Se Ha Reiniciado
static UINT g_traemeMsg = 0;              // La Segunda Instancia Me Pide Salir Al Frente
static HANDLE g_mutexInstancia = nullptr; // Vivo Todo El Proceso: Una Sola Instancia

static void trayTooltip(char *buf, size_t n)
{
    double hr = g_miner ? g_miner->stats().hashrate.load() : 0;
    if (hr >= 1e6)
        snprintf(buf, n, "M8AX NerdMiner PC\n%.2f MH/s - Minando", hr / 1e6);
    else if (hr >= 1e3)
        snprintf(buf, n, "M8AX NerdMiner PC\n%.2f KH/s - Minando", hr / 1e3);
    else
        snprintf(buf, n, "M8AX NerdMiner PC\n%.0f H/s - Minando", hr);
}

static NOTIFYICONDATAA trayData(HWND hwnd)
{
    NOTIFYICONDATAA nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd;
    nid.uID = TRAY_ICON_ID;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_TRAYICON;
    nid.hIcon = g_iconSmall;
    trayTooltip(nid.szTip, sizeof(nid.szTip));
    return nid;
}

static void addTrayIcon(HWND hwnd)
{
    NOTIFYICONDATAA nid = trayData(hwnd);
    // Si El Icono Ya Estaba ( TaskbarCreated Al Reiniciar Explorer, Por Ejemplo ), NIM_ADD Falla. Con
    // Refrescarlo Con NIM_MODIFY Basta.
    if (!Shell_NotifyIconA(NIM_ADD, &nid))
        Shell_NotifyIconA(NIM_MODIFY, &nid);
}

static void removeTrayIcon(HWND hwnd)
{
    NOTIFYICONDATAA nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd;
    nid.uID = TRAY_ICON_ID;
    Shell_NotifyIconA(NIM_DELETE, &nid);
}

// El Hashrate Del Icono Lo Refresco Una Vez Por Segundo Como Mucho,
// Y Solo Si Ha Cambiado. No Hay Que Marear A La Bandeja.
static void updateTrayTooltip(HWND hwnd)
{
    if (!g_inTray)
        return;
    static DWORD lastMs = 0;
    static char lastTip[128] = "";
    DWORD nowMs = GetTickCount(); // Resta Sin Signo, Vale Aunque De La Vuelta
    if (nowMs - lastMs < 1000)
        return;
    lastMs = nowMs;
    char tip[128];
    trayTooltip(tip, sizeof(tip));
    if (strcmp(tip, lastTip) == 0)
        return;
    strncpy(lastTip, tip, sizeof(lastTip) - 1);
    NOTIFYICONDATAA nid = trayData(hwnd);
    nid.uFlags = NIF_TIP;
    Shell_NotifyIconA(NIM_MODIFY, &nid);
}

static void queWindowsNoMeFrene(); // Abajo, Junto Al Arranque

// Solo Al Minimizar, Al Volver Y Una Vez Al Perder El Foco Le Repito
// A Windows Que No Me Frene. Nada De Repetirlo Cada Pocos Segundos Ni
// De Andar Mirando Si Estoy Tapado: Eso Lo Probe Y Minaba Peor. Sin
// Subir Prioridad: Mis Mineros Siguen En Base 5 Como Prime95,
// Cediendo Si Uso El PC Y Minando A Tope Si No Hago Nada.
static void reaplicaQueNoMeFrenen(bool siempre = false)
{
    static ULONGLONG ultima = 0;
    ULONGLONG ahora = GetTickCount64();
    if (!siempre && ultima && ahora - ultima < 1000)
        return;
    ultima = ahora;
    queWindowsNoMeFrene();
    if (g_miner)
        g_miner->reaplicaPrioridadMineros();
}

static void minimizeToTray(HWND hwnd)
{
    if (g_inTray)
        return;
    // Si Estoy En Pantalla Completa Y Minimizo, Primero Salgo A Ventana.
    // Si No, El Cursor Se Queda Oculto En El Escritorio Y No Hay Forma
    // De Pinchar El Menu De La Bandeja.
    if (g_fullscreen)
        toggleFullscreen(hwnd);
    g_inTray = true;
    addTrayIcon(hwnd);
    ShowWindow(hwnd, SW_HIDE);
    // Recien Escondida La Ventana Es Cuando Windows Puede Tratarme
    // Como Fondo: Le Repito Que No Me Frene, A Mi Y A Mis Mineros.
    reaplicaQueNoMeFrenen(true);
}

static void restoreFromTray(HWND hwnd)
{
    if (!g_inTray)
        return;
    g_inTray = false;
    removeTrayIcon(hwnd);
    // Ojo, Hay Dos Casos: Si La Ventana Se Minimizo De Verdad ( Por WM_SIZE ) Toca SW_RESTORE, Que La
    // Devuelve A Como Estaba, Maximizada Incluida. Si Solo Estaba Oculta ( SC_MINIMIZE Interceptado )
    // Basta Ensenarla Tal Cual, Sin Desmaximizarla.
    ShowWindow(hwnd, IsIconic(hwnd) ? SW_RESTORE : SW_SHOW);
    SetForegroundWindow(hwnd);
    BringWindowToTop(hwnd);
    g_forzarFrame = true;
    InvalidateRect(hwnd, nullptr, FALSE);
    reaplicaQueNoMeFrenen(true);
}

// ---- Mi Horario De Minar ----
// Tres Opciones Y Nada Mas: Todo El Tiempo, De Noche De 20h A 8h Y De
// Dia De 8h A 20h. Doce Horas Y Doce Horas, Que Se Entienda De Un
// Vistazo. Fuera De Horario Los Hilos Mineros Paran Y La CPU Queda
// Libre, Pero El Programa Sigue Vivo: Pantallas, Web, Telegram Y
// Precios Como Siempre. Al Entrar En Horario Reanuda Solo.
// El Horario Vive En g_state: Lo Cambia El Menu O La Web Y Vale Igual.
static int horarioNumero() { return g_state.horario.load(); }
static const char *horarioNombre()
{
    return horarioNumero() == 2 ? "dia" : horarioNumero() == 3 ? "noche"
                                                               : "siempre";
}

static bool tocaMinarAhora()
{
    if (horarioNumero() == 2 || horarioNumero() == 3)
    {
        std::time_t t = std::time(nullptr);
        std::tm tmv{};
        localtime_s(&tmv, &t);
        int hora = tmv.tm_hour;
        bool esDia = hora >= 8 && hora < 20;
        return horarioNumero() == 2 ? esDia : !esDia;
    }
    return true;
}

static void aplicaHorario()
{
    if (g_miner)
        g_miner->setPaused(!tocaMinarAhora());
}

static void refrescaMenuOpciones()
{
    if (!g_menuOpciones)
        return;
    CheckMenuItem(g_menuOpciones, ID_HORARIO_SIEMPRE,
                  MF_BYCOMMAND | (horarioNumero() == 1 ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(g_menuOpciones, ID_HORARIO_NOCHE,
                  MF_BYCOMMAND | (horarioNumero() == 3 ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(g_menuOpciones, ID_HORARIO_DIA,
                  MF_BYCOMMAND | (horarioNumero() == 2 ? MF_CHECKED : MF_UNCHECKED));
}

static void eligeHorario(const char *horario)
{
    int numero = std::string(horario) == "dia"     ? 2
                 : std::string(horario) == "noche" ? 3
                                                   : 1;
    g_state.horario = numero;
    aplicaHorario();
    refrescaMenuOpciones();
    g_cfg.horario = numero;
    guardaHorarioEnConfig(g_cfg.path, numero);
}

// Mi Barra De Menu De Arriba, Visible Como En Todos Los Programas,
// Que Si No La Gente No Sabe Que Hay Menu. Un Desplegable Opciones
// Con Mi Horario De Minar Y Salir, Y A La Derecha Del Todo Mi
// NFTs De Mi Padre, Mi Donación PayPal Y Mi YouTube, Que Al
// Pincharlos Se Abren En El
// Navegador. El De La Bandeja Sigue Igual, Para Quien Ya Lo Conozca.

// Mi Selector De Pantalla: Las 51 Con Su Nombre, De Diez En Diez Para
// Que El Menu Quepa En Pantalla Sin Andar Con La Rueda. Pinchas Y Vas
// Directo, Sin Pasar Una A Una Con Las Flechas.
static HMENU creaMenuPantallas()
{
    HMENU menu = CreatePopupMenu();
    if (!menu)
        return nullptr;
    for (int grupo = 0; grupo < 6; grupo++)
    {
        int desde = grupo * 10;
        int hasta = desde + 9;
        if (hasta >= SCREEN_COUNT)
            hasta = SCREEN_COUNT - 1;
        HMENU sub = CreatePopupMenu();
        if (!sub)
            continue;
        g_gruposPantallas[grupo] = sub;
        for (int i = desde; i <= hasta; i++)
        {
            char texto[256];
            snprintf(texto, sizeof(texto), "%d - %s", i + 1, screenName(i));
            wchar_t ancho[256];
            MultiByteToWideChar(CP_UTF8, 0, texto, -1, ancho, 256);
            AppendMenuW(sub, MF_STRING | (i == g_screen ? MF_CHECKED : MF_UNCHECKED),
                        ID_PANTALLA_BASE + i, ancho);
        }
        wchar_t titulo[32];
        swprintf(titulo, 32, L"Pantallas %d A %d", desde + 1, hasta + 1);
        AppendMenuW(menu, MF_POPUP, (UINT_PTR)sub, titulo);
    }
    return menu;
}

static HMENU creaBarraMenu()
{
    HMENU opciones = CreatePopupMenu();
    HMENU barra = CreateMenu();
    if (!opciones || !barra)
        return nullptr;
    auto marca = [](const char *h)
    { return MF_STRING | (std::string(horarioNombre()) == h ? MF_CHECKED : MF_UNCHECKED); };
    AppendMenuW(opciones, marca("siempre"), ID_HORARIO_SIEMPRE,
                L"Minar Todo El Tiempo");
    AppendMenuW(opciones, marca("dia"), ID_HORARIO_DIA,
                L"Minar Por El Día De 8h A 20h");
    AppendMenuW(opciones, marca("noche"), ID_HORARIO_NOCHE,
                L"Minar De 20h A 8h Por La Noche");
    AppendMenuW(opciones, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(opciones, MF_POPUP, (UINT_PTR)creaMenuPantallas(),
                L"Ir A Pantalla");
    AppendMenuW(opciones, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(opciones, MF_STRING, ID_TRAY_EXIT, L"Salir");
    AppendMenuW(barra, MF_POPUP, (UINT_PTR)opciones, L"Opciones");
    AppendMenuW(barra, MF_STRING, ID_SERVIDOR_WEB, L"Abrir Servidor Web");
    // MF_RIGHTJUSTIFY Manda Los NFTs, Mi Donación Y Mi YouTube A La
    // Derecha Del Todo De La Barra, Separados De Opciones. Sin
    // Desplegable: Pinchar Y Abre.
    AppendMenuW(barra, MF_STRING | MF_RIGHTJUSTIFY, ID_NFTS,
                L"¿Te Gustan Los NFTs De Mi Padre?");
    AppendMenuW(barra, MF_STRING, ID_PAYPAL, L"Donación PayPal");
    AppendMenuW(barra, MF_STRING, ID_YOUTUBE, L"M8AX YouTube");
    g_menuOpciones = opciones;
    g_barraMenu = barra;
    return barra;
}

static void trayMenu(HWND hwnd)
{
    HMENU menu = CreatePopupMenu();
    if (!menu)
        return;
    auto marca = [](const char *h)
    { return MF_STRING | (std::string(horarioNombre()) == h ? MF_CHECKED : MF_UNCHECKED); };
    AppendMenuW(menu, marca("siempre"), ID_HORARIO_SIEMPRE,
                L"Minar Todo El Tiempo");
    AppendMenuW(menu, marca("dia"), ID_HORARIO_DIA,
                L"Minar Por El Día De 8h A 20h");
    AppendMenuW(menu, marca("noche"), ID_HORARIO_NOCHE,
                L"Minar De 20h A 8h Por La Noche");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    if (g_inTray)
        AppendMenuW(menu, MF_STRING, ID_TRAY_RESTORE, L"Restaurar");
    AppendMenuW(menu, MF_STRING, ID_TRAY_EXIT, L"Salir");
    if (g_inTray)
        SetMenuDefaultItem(menu, ID_TRAY_RESTORE, FALSE);
    POINT pt;
    GetCursorPos(&pt);
    // SetForegroundWindow Va Antes De TrackPopupMenu. Con La Ventana Oculta, Sin Esto El Menu No Se
    // Cierra Al Pinchar Fuera.
    SetForegroundWindow(hwnd);
    UINT cmd = (UINT)TrackPopupMenu(
        menu, TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY,
        pt.x, pt.y, 0, hwnd, nullptr);
    DestroyMenu(menu);
    PostMessage(hwnd, WM_NULL, 0, 0); // Para Que El Menu Se Cierre Del Todo
    if (cmd == ID_HORARIO_SIEMPRE)
        eligeHorario("siempre");
    else if (cmd == ID_HORARIO_NOCHE)
        eligeHorario("noche");
    else if (cmd == ID_HORARIO_DIA)
        eligeHorario("dia");
    else if (cmd == ID_TRAY_RESTORE)
        restoreFromTray(hwnd);
    else if (cmd == ID_TRAY_EXIT)
        PostMessage(hwnd, WM_CLOSE, 0, 0);
}

// ---- Animacion De Arranque ----
// Al Abrir, Mi Ventana Revolotea Por La Pantalla Dos Segundos, Haciendose
// Pequena Y Grande, Y De Repente Pum, En El Centro A Su Tamano De Siempre.
// Es Mi Firma Al Abrir, Que Se Note Que Es Mi Programa. El Minero Arranca
// Antes Y Mina Mientras Tanto, Que Esto Es Solo Mover La Ventana. Si Yo
// Pincho, Pulso Una Tecla O Muevo La Ventana, Se Corta Y Queda Centrada
// Al Momento: Nada De Secuestrarme El PC Dos Segundos. El Cliente Guarda
// El 4:3 Todo El Rato Y La Ventana No Se Sale Del Area De Trabajo.
static ULONGLONG g_animInicio = 0;
static RECT g_animWa{};
static int g_animClienteW = 0, g_animClienteH = 0;
static int g_animFinalX = 0, g_animFinalY = 0;
static int g_animFinalW = 0, g_animFinalH = 0;

static RECT rectAnimacion(double t)
{
    // t Va De 0 A 1. Hasta El 82% Revolotea De Lado A Lado Encogiendo Y
    // Creciendo, Y Al Final El Pum: Llega Al Centro, Se Pasa Un Pelo Y
    // Se Asienta. Con El Tiempo Real, No A Pasos Fijos, Que Si No Va A
    // Saltos.
    const double pi = 3.14159265358979;
    double escala, dxF, dyF;
    if (t < 0.82)
    {
        double u = t / 0.82;
        double env = 1.0 - 0.75 * u;
        dxF = std::sin(u * 2.5 * pi) * env;
        dyF = -std::sin(u * 3.5 * pi + 0.6) * env;
        escala = 0.62 - 0.27 * std::cos(u * 3.0 * pi);
    }
    else
    {
        double v = (t - 0.82) / 0.18;
        double c1 = 1.70158, c3 = c1 + 1.0;
        double e = 1.0 + c3 * (v - 1) * (v - 1) * (v - 1) +
                   c1 * (v - 1) * (v - 1);
        double dx0 = 0.25;
        double dy0 = -std::sin(3.5 * pi + 0.6) * 0.25;
        dxF = dx0 * (1.0 - e);
        dyF = dy0 * (1.0 - e);
        int waW = int(g_animWa.right - g_animWa.left);
        int waH = int(g_animWa.bottom - g_animWa.top);
        double sitio = std::min(double(waW) / g_animFinalW,
                                double(waH) / g_animFinalH);
        double pum = std::max(0.0, std::min(0.05, sitio - 1.0));
        escala = 0.89 + 0.11 * e + std::sin(v * pi) * pum;
    }
    int clienteW = std::max(160, int(g_animClienteW * escala + 0.5));
    int clienteH = std::max(120, clienteW * FB_H / FB_W);
    RECT wr{0, 0, clienteW, clienteH};
    // TRUE: Con Mi Barra De Menu, Que Come Su Alto Y El Cliente Tiene
    // Que Seguir En 4:3 Revoloteando Igual Que Quieto.
    AdjustWindowRect(&wr, WS_OVERLAPPEDWINDOW, TRUE);
    int winW = wr.right - wr.left, winH = wr.bottom - wr.top;
    int waW = int(g_animWa.right - g_animWa.left);
    int waH = int(g_animWa.bottom - g_animWa.top);
    double ampX = std::max(0, (waW - winW) / 2) * 0.92;
    double ampY = std::max(0, (waH - winH) / 2) * 0.92;
    int cx = g_animFinalX + g_animFinalW / 2;
    int cy = g_animFinalY + g_animFinalH / 2;
    int x = int(cx + dxF * ampX - winW / 2.0 + 0.5);
    int y = int(cy + dyF * ampY - winH / 2.0 + 0.5);
    // Sin Salirse Del Area De Trabajo, Que Revolotear Si, Perderse No.
    if (winW <= waW)
        x = std::max(int(g_animWa.left),
                     std::min(x, int(g_animWa.right) - winW));
    else
        x = int(g_animWa.left);
    if (winH <= waH)
        y = std::max(int(g_animWa.top),
                     std::min(y, int(g_animWa.bottom) - winH));
    else
        y = int(g_animWa.top);
    return RECT{x, y, x + winW, y + winH};
}

static void terminaAnimacion(HWND hwnd, bool alCentro)
{
    if (!g_animActiva)
        return;
    g_animActiva = false;
    if (alCentro && !g_fullscreen && !IsZoomed(hwnd) && !IsIconic(hwnd))
        SetWindowPos(hwnd, nullptr, g_animFinalX, g_animFinalY,
                     g_animFinalW, g_animFinalH,
                     SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
}

static void pasoAnimacion(HWND hwnd)
{
    if (!g_animActiva)
        return;
    double t = double(GetTickCount64() - g_animInicio) / 2000.0;
    if (t >= 1.0)
    {
        terminaAnimacion(hwnd, true);
        return;
    }
    RECT r = rectAnimacion(t);
    RECT actual{};
    GetWindowRect(hwnd, &actual);
    if (r.left == actual.left && r.top == actual.top &&
        r.right == actual.right && r.bottom == actual.bottom)
        return;
    SetWindowPos(hwnd, nullptr, r.left, r.top, r.right - r.left,
                 r.bottom - r.top,
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
}

// Al Cerrar Hace La Misma Locura Que Al Abrir Pero Al Reves: Un
// Segundo Encogiendo Y Revoloteando Y Se Cierra. El Minero Para Lo
// Primero De Todo, Que Si No El PC Se Queda Tieso Como Me Pasaba
// Antes. Si Pincho Durante El Revoloteo, Se Cierra Ya Sin Esperar.
static bool g_cierreActiva = false;
static ULONGLONG g_cierreInicio = 0;
static RECT g_cierreDesde{};
static RECT g_cierreWa{};

static void empiezaCierre(HWND hwnd)
{
    if (g_cierreActiva)
    {
        DestroyWindow(hwnd);
        return;
    }
    // En La Bandeja O Minimizado No Hay Ventana Que Revolotee: Cierro
    // Directo, Sin Revoloteo Fantasma.
    if (g_inTray || IsIconic(hwnd) || !IsWindowVisible(hwnd))
    {
        DestroyWindow(hwnd);
        return;
    }
    if (g_fullscreen)
        toggleFullscreen(hwnd);
    if (g_animActiva)
        terminaAnimacion(hwnd, true);
    // Lo Primero, Dejar De Minar: El Revoloteo Es Solo Mover La
    // Ventana, Con La CPU Ya Libre.
    if (g_miner)
        g_miner->stop();
    // La Barra De Menu Fuera Para El Revoloteo De Cierre, Que
    // Encogiendo Se Partiria En Dos Lineas Y Quedaria Feo.
    SetMenu(hwnd, nullptr);
    GetWindowRect(hwnd, &g_cierreDesde);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    GetMonitorInfo(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);
    g_cierreWa = mi.rcWork;
    g_cierreActiva = true;
    g_animActiva = true;
    g_cierreInicio = GetTickCount64();
}

static void pasoCierre(HWND hwnd)
{
    if (!g_cierreActiva)
        return;
    double t = double(GetTickCount64() - g_cierreInicio) / 1000.0;
    if (t >= 1.0)
    {
        g_cierreActiva = false;
        g_animActiva = false;
        DestroyWindow(hwnd);
        return;
    }
    const double pi = 3.14159265358979;
    double escala = 1.0 - 0.85 * t * t;
    int w0 = int(g_cierreDesde.right - g_cierreDesde.left);
    int h0 = int(g_cierreDesde.bottom - g_cierreDesde.top);
    int winW = std::max(80, int(w0 * escala + 0.5));
    int winH = std::max(60, int(h0 * escala + 0.5));
    int waW = int(g_cierreWa.right - g_cierreWa.left);
    int waH = int(g_cierreWa.bottom - g_cierreWa.top);
    double ampX = std::max(0, (waW - winW) / 2) * 0.92 * t;
    double ampY = std::max(0, (waH - winH) / 2) * 0.92 * t;
    int cx = int(g_cierreWa.left) + waW / 2;
    int cy = int(g_cierreWa.top) + waH / 2;
    int x = int(cx + std::sin(t * 3.0 * pi) * ampX - winW / 2.0 + 0.5);
    int y = int(cy - std::sin(t * 4.0 * pi + 0.6) * ampY - winH / 2.0 + 0.5);
    if (winW <= waW)
        x = std::max(int(g_cierreWa.left),
                     std::min(x, int(g_cierreWa.right) - winW));
    if (winH <= waH)
        y = std::max(int(g_cierreWa.top),
                     std::min(y, int(g_cierreWa.bottom) - winH));
    SetWindowPos(hwnd, nullptr, x, y, winW, winH,
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
}

static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    // explorer.exe Se Ha Reiniciado Y Los Iconos De La Bandeja Se Pierden. Si Estamos Ahi, Hay Que
    // Volver A Poner El Nuestro.
    if (g_taskbarCreatedMsg && msg == g_taskbarCreatedMsg)
    {
        if (g_inTray)
            addTrayIcon(hwnd);
        return 0;
    }
    // Me Han Intentado Abrir Otra Vez Y La Segunda Instancia Me Trae Al Frente: Salgo De La
    // Bandeja Si Estaba Ahi, Me Desminimizo Si Estaba Minimizado Y Me Pongo Delante.
    if (g_traemeMsg && msg == g_traemeMsg)
    {
        if (g_animActiva)
            terminaAnimacion(hwnd, true);
        restoreFromTray(hwnd);
        if (IsIconic(hwnd))
            ShowWindow(hwnd, SW_RESTORE);
        ShowWindow(hwnd, SW_SHOW);
        SetForegroundWindow(hwnd);
        BringWindowToTop(hwnd);
        g_forzarFrame = true;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    if (msg == WM_TRAYICON)
    {
        switch (LOWORD(lp))
        {
        case WM_LBUTTONDBLCLK:
            restoreFromTray(hwnd);
            break;
        case WM_RBUTTONUP:
        case WM_CONTEXTMENU:
            trayMenu(hwnd);
            break;
        }
        return 0;
    }
    if (g_cierreActiva &&
        (msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN ||
         msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN || msg == WM_CLOSE))
    {
        g_cierreActiva = false;
        g_animActiva = false;
        DestroyWindow(hwnd);
        return 0;
    }
    // Si Toco Algo Revoloteando Al Arrancar, Se Acaba El Revoloteo Y
    // Queda Centrada. Ese Clic No Cambia De Pantalla Ni Nada. F11,
    // Minimizar Y Cerrar Funcionan Como Siempre, Pero Primero La Dejo
    // Centrada.
    if (g_animActiva)
    {
        if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN)
        {
            bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
            bool manda = wp == VK_F11 || wp == VK_ESCAPE ||
                         (wp == VK_RETURN && alt);
            terminaAnimacion(hwnd, true);
            if (!manda)
                return 0;
        }
        else if (msg == WM_CHAR || msg == WM_LBUTTONDOWN ||
                 msg == WM_RBUTTONDOWN || msg == WM_MOUSEWHEEL)
        {
            terminaAnimacion(hwnd, true);
            return 0;
        }
        else if (msg == WM_NCLBUTTONDOWN || msg == WM_NCRBUTTONDOWN ||
                 msg == WM_ENTERSIZEMOVE)
        {
            terminaAnimacion(hwnd, true);
        }
        else if (msg == WM_SYSCOMMAND &&
                 ((wp & 0xFFF0) == SC_MINIMIZE ||
                  (wp & 0xFFF0) == SC_MAXIMIZE ||
                  (wp & 0xFFF0) == SC_CLOSE ||
                  (wp & 0xFFF0) == SC_MOVE || (wp & 0xFFF0) == SC_SIZE))
        {
            terminaAnimacion(hwnd, true);
        }
        else if (msg == WM_SIZE &&
                 (wp == SIZE_MINIMIZED || wp == SIZE_MAXIMIZED))
        {
            terminaAnimacion(hwnd, false);
        }
    }
    switch (msg)
    {
    case WM_INITMENU:
        refrescaMenuOpciones();
        return 0;
    case WM_COMMAND:
        if (LOWORD(wp) == ID_HORARIO_SIEMPRE)
            eligeHorario("siempre");
        else if (LOWORD(wp) == ID_HORARIO_NOCHE)
            eligeHorario("noche");
        else if (LOWORD(wp) == ID_HORARIO_DIA)
            eligeHorario("dia");
        else if (LOWORD(wp) >= ID_PANTALLA_BASE &&
                 LOWORD(wp) < ID_PANTALLA_BASE + SCREEN_COUNT)
        {
            g_screen = int(LOWORD(wp) - ID_PANTALLA_BASE);
            g_state.screen = g_screen;
            g_autoTimer = 0;
        }
        else if (LOWORD(wp) == ID_TRAY_EXIT)
            PostMessage(hwnd, WM_CLOSE, 0, 0);
        else if (LOWORD(wp) == ID_YOUTUBE)
            ShellExecuteW(hwnd, L"open", L"https://youtube.com/m8ax",
                          nullptr, nullptr, SW_SHOWNORMAL);
        else if (LOWORD(wp) == ID_NFTS)
            ShellExecuteW(hwnd, L"open", L"https://opensea.io/m8ax",
                          nullptr, nullptr, SW_SHOWNORMAL);
        else if (LOWORD(wp) == ID_PAYPAL)
            ShellExecuteW(hwnd, L"open", L"https://paypal.me/m8ax",
                          nullptr, nullptr, SW_SHOWNORMAL);
        else if (LOWORD(wp) == ID_SERVIDOR_WEB)
        {
            // Mi Web Local, En El Puerto Que Ponga Mi config.ini.
            // Si La Tengo Desactivada ( Puerto 0 ) No Abro Nada.
            if (g_cfg.webPort > 0)
            {
                wchar_t url[64];
                swprintf(url, 64, L"http://127.0.0.1:%d/", g_cfg.webPort);
                ShellExecuteW(hwnd, L"open", url, nullptr, nullptr,
                              SW_SHOWNORMAL);
            }
        }
        else
            break;
        return 0;
    case WM_INITMENUPOPUP:
        // La Pantalla En La Que Estoy, Marcada Al Abrir El Menu.
        for (HMENU grupo : g_gruposPantallas)
            if (grupo)
                for (int i = 0; i < SCREEN_COUNT; i++)
                    CheckMenuItem(grupo, ID_PANTALLA_BASE + i,
                                  MF_BYCOMMAND |
                                      (i == g_screen ? MF_CHECKED : MF_UNCHECKED));
        break;
    case WM_CLOSE:
        empiezaCierre(hwnd);
        return 0;
    case WM_SYSCOMMAND:
        if ((wp & 0xFFF0) == SC_MINIMIZE)
        {
            minimizeToTray(hwnd);
            return 0;
        }
        break;
    case WM_SIZE:
        // Minimizada Por Otro Camino ( Win+D, Mostrar Escritorio, Minimizar Todo ): Mismo Sitio, La
        // Bandeja. Al Restaurar O Maximizar, Frame Entero: La Superficie De Antes Puede No Valer.
        if (wp == SIZE_MINIMIZED)
            minimizeToTray(hwnd);
        else if (wp == SIZE_RESTORED || wp == SIZE_MAXIMIZED)
        {
            g_forzarFrame = true;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        break;
    case WM_SHOWWINDOW:
        if (wp)
        {
            g_forzarFrame = true;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        break;
    case WM_DISPLAYCHANGE:
        g_forzarFrame = true;
        InvalidateRect(hwnd, nullptr, FALSE);
        break;
    case WM_ACTIVATE:
        // Una Sola Vez Al Perder El Foco, Cuando El Navegador Se Pone
        // Encima. Nada Mas: Repetirlo O Mirar Si Estoy Tapado Salio Peor.
        if (LOWORD(wp) == WA_INACTIVE)
            reaplicaQueNoMeFrenen();
        break;
    case WM_DESTROY:
        removeTrayIcon(hwnd); // Que No Quede El Icono Huerfano Al Salir
        g_inTray = false;
        releaseBackBuffer();
        PostQuitMessage(0);
        return 0;
    case WM_ERASEBKGND:
        // Nada De Borrar El Fondo A La Vista, Que Se Ve El Flash. Mi Frame
        // Ya Llega Entero Del Doble Buffer Y Tapa Todo.
        return 1;
    case WM_PAINT:
    {
        // Si Windows Me Pide Repintar, Pego El Ultimo Frame Tal Cual, Sin
        // Rehacer Nada. El Siguiente Ya Lo Pinto En El Bucle, En 33 ms O
        // Menos.
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        if (g_animActiva)
        {
            // Revoloteando Presenta El Bucle A 60 fps: Pintar Aqui El
            // Frame De Antes A Otro Tamano Seria Un Parpadeo.
            EndPaint(hwnd, &ps);
            return 0;
        }
        if (g_backDc)
        {
            RECT rcP{};
            GetClientRect(hwnd, &rcP);
            BitBlt(hdc, 0, 0, std::min(g_backW, int(rcP.right)),
                   std::min(g_backH, int(rcP.bottom)), g_backDc, 0, 0,
                   SRCCOPY);
            if (esAtomFlojo())
                GdiFlush();
        }
        else
        {
            // Todavia No Hay Primer Frame ( Arranque ): Negro, Una Sola Vez.
            FillRect(hdc, &ps.rcPaint,
                     (HBRUSH)GetStockObject(BLACK_BRUSH));
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_KEYDOWN:
    {
        bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
        switch (wp)
        {
        case VK_F11:
            toggleFullscreen(hwnd);
            return 0;
        case VK_RETURN:
            if (alt)
            {
                toggleFullscreen(hwnd);
                return 0;
            }
            break;
        case VK_ESCAPE:
            if (g_fullscreen)
                toggleFullscreen(hwnd);
            return 0;
        case VK_RIGHT:
        case VK_SPACE:
            if (g_screen != 41)
                nextScreen(1); // En Notas El Espacio Escribe, No Cambia
            return 0;
        case VK_LEFT:
            nextScreen(-1);
            return 0;
        case VK_HOME:
            g_screen = 0;
            g_state.screen = 0;
            return 0;
        case 'A':
            if (g_screen != 41)
            {
                g_auto = !g_auto;
                g_state.autoMode = g_auto;
                g_state.avisaModoAuto(g_auto);
                g_autoTimer = 0;
            }
            return 0;
        case VK_BACK:
            g_input.backspace = true;
            return 0;
        }
        break;
    }
    case WM_SYSKEYDOWN:
        if (wp == VK_RETURN)
        {
            toggleFullscreen(hwnd);
            return 0;
        }
        break;
    case WM_CHAR:
        if (wp >= 32 && wp < 127)
            g_input.typed = char(wp);
        else if (wp == '\r')
            g_input.typed = '\r';
        return 0;
    case WM_MOUSEMOVE:
    {
        int mx = GET_X_LPARAM(lp), my = GET_Y_LPARAM(lp);
        if (g_scaleW > 0)
        {
            g_input.mouseX = (mx - g_scaleX) * FB_W / g_scaleW;
            g_input.mouseY = (my - g_scaleY) * FB_H / g_scaleH;
        }
        return 0;
    }
    case WM_LBUTTONDOWN:
    {
        int mx = GET_X_LPARAM(lp), my = GET_Y_LPARAM(lp);
        if (g_scaleW > 0)
        {
            g_input.clickX = (mx - g_scaleX) * FB_W / g_scaleW;
            g_input.clickY = (my - g_scaleY) * FB_H / g_scaleH;
            g_input.mouseX = g_input.clickX;
            g_input.mouseY = g_input.clickY;
        }
        g_input.mouseDown = true;
        g_input.clicked = true;
        SetCapture(hwnd);
        return 0;
    }
    case WM_LBUTTONUP:
        g_input.mouseDown = false;
        ReleaseCapture();
        return 0;
    case WM_MOUSEWHEEL:
        nextScreen(GET_WHEEL_DELTA_WPARAM(wp) > 0 ? -1 : 1);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

// Bloque Minado: Fondo Negro, Letra Grande De Color Al Azar, Parpadea
// Cada 5 s ( Visible 3 s ) Alternando ES/EN Hasta Que Tocas O Haces
// Clic. Navidad Y Ano Nuevo: Nieve 5 s Y Texto 1,5 s, Del 20 Dic Al 6
// Ene, Al Arrancar Y Luego Los Dias Pares A Y Media En Horas Pares
// ( 8-15, 19-23 Y Hasta Las 2 ), Una Vez Por Hora. Sin Pitidos Extra.
// mensajeAnimo Tal Cual Mi Firmware: 4 Textos Y 2 Caritas, Mismos
// Colores, Sitios Y Tiempos. Aqui Sin delay(), Por Fases.
static void dibujaAnimo(uint32_t n, uint16_t color565, double ta)
{
    const Color negro = col(0, 0, 0), blanco = col(255, 255, 255);
    const Color amarillo = c565(0xFFE0), naranja = c565(0xFD20);
    g_gfx.fillRect(0, 0, FB_W, FB_H, negro);
    int v = int(n % 6);
    if (v >= 4)
    {
        auto ojo = [&](int x, int y)
        {
            g_gfx.fillCircle(x, y, 20, blanco);
            g_gfx.drawCircle(x, y, 20, negro);
            g_gfx.fillCircle(x + 4, y + 3, 9, negro);
            g_gfx.fillCircle(x + 7, y - 1, 3, blanco);
        };
        auto arco = [&](int cx, int cy, int r, int a0, int a1, int grosor,
                        Color c)
        {
            for (int a = a0; a <= a1; a += 3)
            {
                double rad = a * 0.0174533;
                g_gfx.fillCircle(cx + int(std::lround(r * std::cos(rad))),
                                 cy + int(std::lround(r * std::sin(rad))),
                                 grosor, c);
            }
        };
        auto sonrisa = [&]
        { arco(160, 100, 62, 25, 155, 4, negro); };
        g_gfx.fillCircle(160, 106, 102, naranja);
        g_gfx.fillCircle(160, 106, 98, amarillo);
        ojo(122, 84);
        ojo(198, 84);
        sonrisa();
        g_gfx.text(160, 214, "... By M8AX ...", 16, blanco, 1);
        if (v == 4)
        {
            bool abierto = ta < 0.6 || (ta >= 1.2 && ta < 1.7) || ta >= 2.3;
            if (!abierto)
            {
                g_gfx.fillCircle(198, 84, 24, amarillo);
                arco(198, 96, 18, 200, 340, 4, negro);
            }
        }
        else
        {
            bool fuera = (ta >= 0.5 && ta < 1.3) || (ta >= 1.7 && ta < 2.5);
            if (fuera)
            {
                g_gfx.fillRoundRect(140, 152, 40, 42, 16, c565(0xF800));
                g_gfx.drawFastVLine(160, 160, 24, c565(0x8000));
            }
        }
        return;
    }
    static const char *const textos[4][6] = {
        {"La Esperanza Es", "Lo Ultimo Que", "Se Pierde...",
         "Lo Conseguiremos!", "", "VAMOS !"},
        {"Hope Is The Last", "Thing To Lose, We", "Will Achieve It!", "",
         "COME ON !", ""},
        {"Paciencia, Que Un", "Dia Seremos Ricos", "Y Lo Celebraremos", "",
         "ANIMO !", ""},
        {"Someday We Will", "Be Rich, Keep", "Mining, Friend!", "",
         "NEVER GIVE UP !", ""}};
    int nl = v == 0 ? 6 : 5;
    int y = (240 - (nl * 24 + 8 + 16)) / 2;
    for (int i = 0; i < nl; i++, y += 24)
        if (textos[v][i][0])
            g_gfx.text(160, y, textos[v][i], 24, c565(color565), 1);
    g_gfx.text(160, y + 8, "... By M8AX ...", 16, blanco, 1);
}

// 1 = aviso de bloque, 2 = navidad/animo, 0 = nada. Lo necesito
// para que el negro, la noche y los carteles no tapen el bloque.
static int dibujaAvisos(double timeSec)
{
    bool ingles = false;
    if (g_leds.avisoBloqueVisible((int64_t)(timeSec * 1000.0), ingles))
    {
        g_gfx.clearQueuedText();
        static const Color pal[] = {col(255, 60, 60), col(60, 255, 60),
                                    col(255, 255, 60), col(60, 255, 255), col(255, 60, 255),
                                    col(255, 160, 40), col(255, 255, 255)};
        Color c = pal[int(timeSec) % 7];
        g_gfx.fillRect(0, 0, FB_W, FB_H, col(0, 0, 0));
        const char *l1 = ingles ? "YOU MINED A" : "HAS MINADO UN";
        const char *l2 = ingles ? "BLOCK CHAMPION" : "BLOQUE CAMPEON";
        const char *l3 = ingles ? "CONGRATULATIONS!" : "ENHORABUENA!";
        g_gfx.text(160, 45, l1, 24, c, 1);
        g_gfx.text(160, 80, l2, 24, c, 1);
        g_gfx.text(160, 115, l3, 24, c, 1);
        g_gfx.text(160, 160, "... By M8AX...", 16, col(255, 255, 255), 1);
        g_gfx.text(160, 185, "youtube.com/m8ax", 16, col(255, 255, 255), 1);
        return 1;
    }
    static bool arranqueHecho = false;
    static int claveHecha = -1;
    static double navDesde = -100.0;
    static int navCopos = 100;
    static float copoX[200], copoY[200];
    static double ultimoT = 0;
    double dt = timeSec - ultimoT;
    ultimoT = timeSec;
    // La Hora Local Solo Cambia Una Vez Por Segundo: Convertirla En
    // Cada Frame Era Trabajo Repetido Para Nada.
    static int64_t epochCache = -1;
    static std::tm tmvCache{};
    int64_t epochAhora = nowEpoch();
    if (epochAhora != epochCache)
    {
        epochCache = epochAhora;
        std::time_t tt = (std::time_t)epochAhora;
        localtime_s(&tmvCache, &tt);
    }
    std::tm tmv = tmvCache;
    int mes = tmv.tm_mon + 1, dia = tmv.tm_mday;
    int clave = mes * 10000 + dia * 100 + tmv.tm_hour;
    bool toca = false;
    if (!arranqueHecho)
    {
        arranqueHecho = true;
        toca = esEpocaNavidad(mes, dia);
    }
    if (navidadHorario(mes, dia, tmv.tm_hour, tmv.tm_min) && clave != claveHecha)
        toca = true;
    if (toca && timeSec - navDesde > 10.0)
    {
        claveHecha = clave;
        navDesde = timeSec;
        navCopos = mes == 12 ? 100 : 200;
        uint32_t r = (uint32_t)(timeSec * 1000.0) ^ 0x4D384158u;
        for (int i = 0; i < navCopos; i++)
        {
            r = r * 1664525u + 1013904223u;
            copoX[i] = float((r >> 8) % 318);
            r = r * 1664525u + 1013904223u;
            copoY[i] = float((r >> 8) % 240);
        }
    }
    double t = timeSec - navDesde;
    bool navActiva = t >= 0 && t < 6.5;
    // Animo De Mi Firmware, Sin Bloquear Nada: 3 Segundos Encima Y A
    // Seguir Minando. Bloque Y Navidad Mandan; El 10 De Marzo Tampoco
    // Sale, Que Es Mi Cumpleanos. Minimizado No Se Dispara Y Si Te
    // Minimiza Encima, Caduca Solo Por Tiempo Y No Se Queda Pegado.
    {
        static double animoDesde = -100.0;
        static uint32_t animoRnd = 0;
        static uint16_t animoColor = 0xFFFF;
        static std::mt19937 rng{std::random_device{}() ^
                                uint32_t(nowEpoch())};
        double ta = timeSec - animoDesde;
        bool cumple = mes == 3 && dia == 10;
        if (!navActiva && !cumple && ta >= 3.0)
        {
            uint32_t rnd = rng();
            if (animoToca(rnd, tmv.tm_sec, dia))
            {
                animoDesde = timeSec;
                animoRnd = rnd;
                static const uint16_t colores[15] = {
                    0xFFFF, 0xF800, 0x07E0, 0x001F, 0xFFE0, 0x07FF, 0xF81F,
                    0xFD20, 0xAFE5, 0xFC9F, 0x915C, 0x867D, 0x04FF, 0xFEA0,
                    0xF810};
                animoColor = colores[rng() % 15];
                ta = 0;
            }
        }
        if (!navActiva && ta >= 0 && ta < 3.0)
        {
            g_gfx.clearQueuedText();
            dibujaAnimo(animoRnd, animoColor, ta);
            return 2;
        }
    }
    if (!navActiva)
        return 0;
    g_gfx.clearQueuedText();
    g_gfx.fillRect(0, 0, FB_W, FB_H, col(0, 0, 0));
    if (t < 5.0)
    {
        float vel = navCopos > 100 ? 200.0f : 114.0f; // 5 px Cada 25 ms, 4 px Cada 35 ms
        for (int i = 0; i < navCopos; i++)
        {
            copoY[i] += vel * float(dt > 0.1 ? 0.1 : dt);
            if (copoY[i] > 238)
                copoY[i] -= 240;
            g_gfx.fillRect(int(copoX[i]), int(copoY[i]), 2, 2, col(255, 255, 255));
        }
    }
    else
    {
        static const Color pal[] = {col(255, 60, 60), col(60, 255, 60),
                                    col(255, 255, 60), col(60, 255, 255), col(255, 60, 255),
                                    col(255, 160, 40), col(255, 255, 255)};
        Color c = pal[int(timeSec * 2) % 7];
        g_gfx.text(160, 85, mes == 12 ? "FELIZ NAVIDAD" : "HAPPY NEW YEAR",
                   24, c, 1);
    }
    return 2;
}

static void render(HWND hwnd, double timeSec)
{
    // La Escala De Ventana Se Calcula Antes De Dibujar: La Capa De Letra Nitida La Necesita Para
    // Encolar El Texto A Resolucion Real ( Ver gfx.hpp ).
    RECT rc0;
    GetClientRect(hwnd, &rc0);
    int cw0 = rc0.right - rc0.left, ch0 = rc0.bottom - rc0.top;
    if (cw0 <= 0 || ch0 <= 0)
    {
        g_input.clicked = false;
        g_input.typed = 0;
        g_input.backspace = false;
        return;
    }
    // Como En Mi Android Y Mi Pi: Si Amplio O Maximizo, Mi Pantalla
    // Ocupa Toda La Ventana Y Se Estira, Sin Bandas Negras. La Letra
    // Se Estira Con Ella A Resolucion Real, Cada Dato En Su Sitio.
    double scaleX0 = double(cw0) / FB_W;
    double scaleY0 = double(ch0) / FB_H;
    g_scaleW = cw0;
    g_scaleH = ch0;
    g_scaleX = 0;
    g_scaleY = 0;
    bool es43 = std::abs(scaleX0 - scaleY0) < 0.01;
    g_gfx.beginTextOverlay(std::max(scaleX0, scaleY0) > 1.05);
    g_gfx.beginFrame();
    ScreenContext ctx{g_gfx, g_miner->stats(), g_net->data(), g_cfg, g_input,
                      timeSec, g_screen, g_auto, g_miner->threadCount(), &g_state};
    int aviso = 0;
    if (esAtomFlojo())
    {
        // En El Atom, Si Hay Aviso No Dibujo La Pantalla De Debajo Para
        // Taparsela En Negro Acto Seguido: Esa CPU Va Para Minar Y El
        // Driver De La Ion No Recibe El Salto De Pantalla Quieta A
        // Presentar Todo De Golpe. Se Ve Exactamente Igual.
        aviso = dibujaAvisos(timeSec);
        if (!aviso)
            drawScreen(ctx);
    }
    else
    {
        drawScreen(ctx);
        aviso = dibujaAvisos(timeSec);
    }
    bool bloqueVisible = aviso == 1;
    double factor = 1.0;
    bool blank = false;
    {
        factor = g_state.brightness.load() / 255.0;
        if (!bloqueVisible && g_state.nightMode.load() == 1)
            factor *= 0.25;
        int64_t epochAhora = nowEpoch();
        // El aviso de bloque manda sobre el negro de la web, la
        // noche apagada y el parpadeo: para eso esta.
        blank = !bloqueVisible &&
                (!g_state.screenOn.load() || g_state.nightMode.load() == 2 ||
                 (epochAhora < g_state.blinkUntilEpoch.load() &&
                  (epochAhora % 2) == 0));
        uint32_t *px = g_gfx.pixels();
        if (blank)
        {
            std::memset(px, 0, size_t(FB_W) * FB_H * sizeof(uint32_t));
        }
        else if (factor < 0.999)
        {
            // Tabla De Brillo De 256 Valores, Hecha Una Vez Por Factor:
            // Atenuar Pixel A Pixel Con Multiplicaciones En Cada Frame
            // Era Lo Mismo Una Y Otra Vez. El Resultado Es El Mismo,
            // Valor A Valor, Que Con La Cuenta De Antes.
            static uint32_t tabla[256];
            static double factorTabla = -1.0;
            if (factor != factorTabla)
            {
                factorTabla = factor;
                for (int i = 0; i < 256; i++)
                    tabla[i] = uint32_t(i * factor);
            }
            for (int i = 0; i < FB_W * FB_H; i++)
            {
                uint32_t v = px[i];
                px[i] = (tabla[(v >> 16) & 255] << 16) |
                        (tabla[(v >> 8) & 255] << 8) | tabla[v & 255];
            }
        }
        // Mis 3 LEDs Virtuales, Cada Uno En El Hueco De Su Pantalla ( Tabla
        // ledPosicion En leds.hpp ). Si En La Web Pones LEDs OFF, Fuera, No
        // Se Dibujan. Llevan Carcasa Oscura Con Aro Gris Porque De Noche El
        // Brillo Es 15/255 Como En Mi Firmware Y En Fondos Claros Parecia
        // Apagado. El Brillo Que Se Ve Mapea 15 -> 195 Y 255 -> 255 ( A 120
        // Se Veia Apagado De Mas ): Tenue De Noche, Pero Que Se Vea El
        // Color, Como El LED De La CYD. Y Un Brillo Blanco En La Esquina
        // Cuando Esta Encendido. Con Aviso En Pantalla No Los Pinto:
        // Salen Cuando Ya Estoy En El Programa, No Sobre La Navidad.
        if (!blank && !aviso && !g_state.ledsOff.load())
        {
            const uint8_t br[3] = {g_ledOut.r, g_ledOut.g, g_ledOut.b};
            const Color base[3] = {col(255, 0, 0), col(0, 255, 0), col(0, 90, 255)};
            LedPos lp = ledPosicion(g_screen);
            // M8AX - En La Pantalla Que Te Dice Que Configures, Los LEDs Arriba A La Derecha,
            // Que En El Centro Estorban Y Ahi No Tapan Nada.
            if (g_screen == 0 && g_cfg.walletIsExample())
                lp = {302, 8};
            for (int i = 0; i < 3; i++)
            {
                int cx = lp.x - 12 + i * 12, cy = lp.y, rad = 5;
                for (int y = -7; y <= 7; y++)
                    for (int x = -7; x <= 7; x++)
                    {
                        int d2 = x * x + y * y;
                        if (d2 > 49)
                            continue;
                        Color c;
                        if (d2 > rad * rad)
                        {
                            c = d2 > 36 ? col(90, 90, 90) : col(10, 10, 10);
                        }
                        else if (br[i] == 0)
                        {
                            bool borde = (d2 > (rad - 1) * (rad - 1));
                            c = borde ? col(base[i].r / 2, base[i].g / 2, base[i].b / 2)
                                      : col(22, 22, 22);
                        }
                        else
                        {
                            int v = br[i] <= 15 ? 150 + (int)br[i] * 3
                                                : 195 + ((int)br[i] - 15) * 60 / 240;
                            c = col((uint8_t)(base[i].r * v / 255),
                                    (uint8_t)(base[i].g * v / 255),
                                    (uint8_t)(base[i].b * v / 255));
                            if (x == -2 && y == -2)
                                c = col(255, 255, 255);
                        }
                        g_gfx.pixel(cx + x, cy + y, c);
                    }
            }
        }
        // Cartelito En El Medio Al Pulsar A O Cambiar El Modo Auto Desde La Web: «Modo Auto On/Off»
        // 1,5 s, Que Si No Pulsas Y No Sabes Si Ha Entrado. Fondo Oscuro Con Borde Naranja Para
        // Que Se Lea Sobre Cualquier Pantalla, Y Encima De Todo Lo Demas.
        if (!blank && !bloqueVisible && g_state.cartelModoAutoVisible())
        {
            g_gfx.fillRect(60, 97, 200, 46, col(8, 16, 48));
            g_gfx.rect(60, 97, 200, 46, palette::ORANGE);
            g_gfx.rect(62, 99, 196, 42, palette::ORANGE);
            g_gfx.text(160, 108,
                       g_state.autoCartelOn.load() ? "Modo Auto On"
                                                   : "Modo Auto Off",
                       22, palette::WHITE, 1);
        }
    }

    // Aqui Monto El Frame Entero En El Doble Buffer Y Lo Pego Con Un Solo
    // BitBlt. Antes Pintaba Directo En La Ventana Y Cada Paso Se Veia A
    // 30 fps: Ese Era El Parpadeo. Y Si El Doble Buffer No Se Puede
    // Crear, Pinto Directo Como Antes. Peor, Pero Nunca Pantalla Negra.
    // Si El Frame Es El Mismo Que Ya Esta En Pantalla, No Repinto Nada.
    // En Pantallas Quietas Pasa Casi Siempre Entre Segundo Y Segundo, Y
    // Esa CPU Va Para Minar. Comparar Con memcmp Es Mucho Mas Barato
    // Que Montarlo Todo Otra Vez.
    static std::vector<uint32_t> fbAntes;
    static std::vector<uint8_t> maskAntes;
    static uint64_t textoAntes = 0, fondoAntes = 0;
    static bool antesValido = false, antesBlank = false;
    static bool antesCompuesto = false;
    static int antesCw = 0, antesCh = 0, antesScaleX = 0, antesScaleY = 0;
    static int antesScaleW = 0, antesScaleH = 0;
    static double antesFactor = -1.0;
    static uint32_t *antesBackBits = nullptr;
    uint64_t textoHash = g_gfx.textQueueHash();
    uint64_t fondoHash = g_gfx.bgPlacements().size();
    for (const auto &pl : g_gfx.bgPlacements())
        fondoHash = fondoHash * 1099511628211ull ^
                    uint64_t(uint32_t(pl.img) | (uint32_t(pl.x) << 8) |
                             (uint32_t(pl.y) << 16) | (uint32_t(pl.w) << 24));
    bool mismoTamano = cw0 == antesCw && ch0 == antesCh &&
                       g_scaleX == antesScaleX && g_scaleY == antesScaleY &&
                       g_scaleW == antesScaleW && g_scaleH == antesScaleH;
    bool identico = !g_forzarFrame && antesValido && !g_animActiva && mismoTamano &&
                    blank == antesBlank && factor == antesFactor &&
                    textoHash == textoAntes && fondoHash == fondoAntes &&
                    fbAntes.size() == size_t(FB_W) * FB_H &&
                    std::memcmp(fbAntes.data(), g_gfx.pixels(),
                                size_t(FB_W) * FB_H * sizeof(uint32_t)) == 0 &&
                    maskAntes.size() == g_gfx.bgMask().size() &&
                    std::memcmp(maskAntes.data(), g_gfx.bgMask().data(),
                                maskAntes.size()) == 0;
    if (identico)
    {
        g_input.clicked = false;
        g_input.typed = 0;
        g_input.backspace = false;
        return;
    }
    // Solo Rehago El Frame Entero Si Hay Que Borrar Lo De Antes: La Letra
    // Se Ha Movido, Vengo De Negro, Ha Cambiado El Tamano O El Buffer Es
    // Otro. Si No, Solo Lo Que Ha Cambiado.
    bool entero = g_forzarFrame || !antesValido || !mismoTamano || blank != antesBlank ||
                  textoHash != textoAntes || !antesCompuesto ||
                  antesBackBits != g_backBits;
    bool conBuffer = ensureBackBuffer(hwnd, cw0, ch0);
    if (antesBackBits != g_backBits)
        entero = true;
    HDC pantalla = GetDC(hwnd);
    HDC hdc = conBuffer ? g_backDc : pantalla;
    // Si La Pantalla Lleva Mi Imagen De Fondo, La Compongo Por Capas: El
    // Fondo Sale De Su Version x4 Con Lanczos Y Sin Bandas RGB565
    // ( images.cpp ), Y Encima Va Mi Dibujo Del Framebuffer Tal Cual. La
    // Letra Despues, Nitida Como Siempre. Sin Fondo O Sin Doble Buffer,
    // El Escalado Suave De Antes. A Escala 1, Tal Cual.
    bool compuesto = false;
    // Revoloteando No Uso El Fondo En Alta Resolucion: Su Base Cacheada
    // Es Para Un Tamano Y Al Revolotear El Tamano Cambia En Cada Frame,
    // Rehacerla Seria Lo Mas Caro De Todo. Esos Dos Segundos Va El
    // Escalado Suave De Siempre, En Movimiento No Se Nota, Y Al Pum En
    // El Centro Vuelve El Fondo Bueno Como Siempre.
    // Estirado No Compongo Por Capas: Esa Capa Me Comia Trozos De
    // Letra. Ahi Estiro El Framebuffer Entero, Como En Android/Pi.
    if (conBuffer && !blank && g_backBits && !g_animActiva && es43 &&
        g_backW == cw0 && g_backH == ch0)
        compuesto = compositeHiResBackground(g_gfx, g_backBits, cw0, ch0,
                                             g_scaleX, g_scaleY, g_scaleW,
                                             g_scaleH, factor, entero);
    if (!compuesto)
    {
        // Bandas Negras, En El Offscreen: No Se Ven Hasta El Blit. Solo
        // Si No Hay Composicion Por Capas, Que Esa Ya Las Trae Pintadas
        // En Su Base Cacheada Y Rellenar Otra Vez Es Gastar CPU.
        if (esAtomFlojo())
        {
            // En Mi Atom Escalo Yo En Todas Las Pantallas, No Solo En
            // El Aviso: El Driver De La Ion No Toca HALFTONE Nunca.
            // Solo Rehago Lo Que Cambio Contra El Frame Anterior Si
            // El Buffer Es El Mismo, La Letra No Se Ha Movido, El
            // Brillo Es El Mismo Y Antes Tampoco Hubo Fondo Compuesto
            // Por Capas. Si No, Entero. Sin Relleno Negro Antes, Que
            // Pisaria Lo Que No Cambio Y Es Gastar CPU Para Nada: Mi
            // Escalado Cubre La Ventana Entera.
            bool parcial = conBuffer && g_backBits && !entero &&
                           !antesCompuesto && mismoTamano &&
                           factor == antesFactor && !g_animActiva &&
                           fbAntes.size() == size_t(FB_W) * FB_H;
            if (conBuffer && g_backBits)
            {
                escalaSoftwareAtom(g_gfx.pixels(),
                                   parcial ? fbAntes.data() : nullptr,
                                   g_backBits, g_backW, g_scaleX,
                                   g_scaleY, g_scaleW, g_scaleH);
            }
            else
            {
                // Sin Doble Buffer Tampoco Uso StretchBlt En El Atom:
                // Escalo A Un Buffer Mio Reutilizado Y Lo Pego De
                // Golpe. Es El Caso Raro, Pero Nunca Pantalla Negra.
                static std::vector<uint32_t> sinBuffer;
                if (int(sinBuffer.size()) != cw0 * ch0)
                    sinBuffer.resize(size_t(cw0) * ch0);
                escalaSoftwareAtom(g_gfx.pixels(), nullptr,
                                   sinBuffer.data(), cw0, g_scaleX,
                                   g_scaleY, g_scaleW, g_scaleH);
                BITMAPINFO bi{};
                bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                bi.bmiHeader.biWidth = cw0;
                bi.bmiHeader.biHeight = -ch0;
                bi.bmiHeader.biPlanes = 1;
                bi.bmiHeader.biBitCount = 32;
                bi.bmiHeader.biCompression = BI_RGB;
                SetDIBitsToDevice(pantalla, 0, 0, cw0, ch0, 0, 0, 0,
                                  ch0, sinBuffer.data(), &bi,
                                  DIB_RGB_COLORS);
            }
        }
        else
        {
            RECT full{0, 0, cw0, ch0};
            FillRect(hdc, &full, (HBRUSH)GetStockObject(BLACK_BRUSH));
            bool ampliar = (g_scaleW != FB_W || g_scaleH != FB_H);
            SetStretchBltMode(hdc, ampliar ? HALFTONE : COLORONCOLOR);
            if (ampliar)
                SetBrushOrgEx(hdc, 0, 0, nullptr);
            StretchBlt(hdc, g_scaleX, g_scaleY, g_scaleW, g_scaleH,
                       g_gfx.dc(), 0, 0, FB_W, FB_H, SRCCOPY);
        }
    }
    if (!blank)
        g_gfx.flushTextOverlay(hdc, g_scaleX, g_scaleY,
                               double(g_scaleW) / FB_W,
                               double(g_scaleH) / FB_H, factor);
    if (conBuffer)
        BitBlt(pantalla, 0, 0, cw0, ch0, g_backDc, 0, 0, SRCCOPY);
    if (esAtomFlojo())
        GdiFlush(); // Que La Ion No Deje El Dibujo En Cola
    ReleaseDC(hwnd, pantalla);
    g_forzarFrame = false; // Ya Esta Presentado Entero, Vuelve La Cache

    if (fbAntes.size() != size_t(FB_W) * FB_H)
        fbAntes.resize(size_t(FB_W) * FB_H);
    std::memcpy(fbAntes.data(), g_gfx.pixels(),
                size_t(FB_W) * FB_H * sizeof(uint32_t));
    if (maskAntes.size() != g_gfx.bgMask().size())
        maskAntes.resize(g_gfx.bgMask().size());
    std::memcpy(maskAntes.data(), g_gfx.bgMask().data(), maskAntes.size());
    textoAntes = textoHash;
    fondoAntes = fondoHash;
    antesBlank = blank;
    antesCompuesto = compuesto;
    antesCw = cw0;
    antesCh = ch0;
    antesScaleX = g_scaleX;
    antesScaleY = g_scaleY;
    antesScaleW = g_scaleW;
    antesScaleH = g_scaleH;
    antesFactor = factor;
    antesBackBits = g_backBits;
    antesValido = conBuffer;

    g_input.clicked = false;
    g_input.typed = 0;
    g_input.backspace = false;
}

// M8AX - Que Windows No Me Frene Al Minimizar Ni Tapado: En Primer Plano Minaba
// A Unos 22 MH/s Y Minimizado La Pool Me Marcaba Unos 4, Porque
// Windows Frena Lo Que No Se Ve Para Ahorrar Bateria. Al Arrancar Le
// Digo Que A Mi No Me Frene, Y Minimizado Mina Igual Que En Primer
// Plano. La Prioridad La Quiero A 5 Siempre, Como Prime95: Si Uso El
// PC, El Minero Cede Y Puedo Trabajar; Si No Hago Nada, Mina A Tope.
// El Hilo De La Ventana Va Arriba ( Base 9 ) Para Que La Pantalla
// Responda, Y La Web Y El Stratum En Base 6, Por Encima De Los
// Mineros, Que Los Shares No Esperen. Esto Lo Cargo En Dinamico, Que
// En Windows Viejos La Funcion No Existe, Y Si Falla Sigo Minando Igual.
static void queWindowsNoMeFrene()
{
    // Lo Defino Yo Aqui Con Mis Nombres Para No Depender De Que El SDK Lo Traiga O No.
    struct FrenosDeWindows
    {
        ULONG version;
        ULONG controlMask;
        ULONG stateMask;
    };
    const int ProcessPowerThrottlingMio = 4;
    const ULONG VersionActual = 1;
    const ULONG FrenoDeVelocidad = 0x1;
    const ULONG FrenoDeTemporizador = 0x4; // Solo Windows 11 Lo Conoce

    HMODULE k32 = GetModuleHandleA("kernel32.dll");
    typedef BOOL(WINAPI * SetProcessInformationFn)(HANDLE, int, LPVOID, DWORD);
    SetProcessInformationFn setInfo = k32 ? (SetProcessInformationFn)GetProcAddress(
                                                k32, "SetProcessInformation")
                                          : nullptr;
    if (setInfo)
    {
        FrenosDeWindows frenos{};
        frenos.version = VersionActual;
        frenos.stateMask = 0; // Cero Quiere Decir Que Ese Freno No Me Lo Aplique A Mi
        frenos.controlMask = FrenoDeVelocidad | FrenoDeTemporizador;
        if (!setInfo(GetCurrentProcess(), ProcessPowerThrottlingMio, &frenos,
                     sizeof(frenos)))
        {
            // Windows Viejo No Conoce El Segundo Freno Y Rechaza Todo:
            // Repito Solo Con El De Velocidad, Que Es El Que Mina.
            frenos.controlMask = FrenoDeVelocidad;
            setInfo(GetCurrentProcess(), ProcessPowerThrottlingMio, &frenos,
                    sizeof(frenos));
        }
    }
    SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);
    // En El Atom El Hilo De La Ventana No Va Arriba Del Todo: Con Un
    // Solo Nucleo Fisico, Si El Se Queda Con La CPU El Raton Y El
    // Resto De Windows No Respiran. En Los Demas, Como Siempre.
    SetThreadPriority(GetCurrentThread(),
                      esAtomFlojo() ? THREAD_PRIORITY_NORMAL
                                    : THREAD_PRIORITY_HIGHEST);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR cmdLine, int cmdShow)
{
    queWindowsNoMeFrene();

    if (cmdLine && (strstr(cmdLine, "--selftest") || strstr(cmdLine, "--benchmark")))
    {
        if (AttachConsole(ATTACH_PARENT_PROCESS) || AllocConsole())
        {
            FILE *f = nullptr;
            freopen_s(&f, "CONOUT$", "w", stdout);
            freopen_s(&f, "CONOUT$", "w", stderr);
        }
        return strstr(cmdLine, "--benchmark") ? runBenchmark() : runSelfTest();
    }

    // Una Sola Instancia, Que Dos Mineros Solo Se Pelean Por La CPU. Si El
    // Mutex Ya Existe, Ya Estoy Abierto. El Benchmark Y El Selftest Van
    // Antes De Esto, Asi Que Esos Si Funcionan Con El Minero Abierto.
    g_traemeMsg = RegisterWindowMessageA("M8AXNerdMinerPC-TraemeAlFrente");
    g_mutexInstancia = CreateMutexA(nullptr, TRUE, "M8AXNerdMinerPC-UnaInstancia");
    if (g_mutexInstancia && GetLastError() == ERROR_ALREADY_EXISTS)
    {
        MessageBoxW(nullptr,
                    L"¿Qué Quieres, Minar El Doble De Velocidad? No Se Puede, "
                    L"Solo Se Permite Una Instancia.",
                    L"M8AX NerdMiner PC", MB_OK | MB_ICONINFORMATION);
        // Y Al Aceptar, Traigo Al Frente El Que Ya Esta Abierto, Este Donde Este.
        HWND yaAbierto = FindWindowA("M8AXNerdMinerPC", nullptr);
        if (yaAbierto && g_traemeMsg)
            PostMessageA(yaAbierto, g_traemeMsg, 0, 0);
        return 0;
    }

    std::string dir = exeDir();
    g_cfg = loadConfig(dir + "\\config.ini");
    g_state.horario = g_cfg.horario;
    g_auto = g_cfg.autoScreen;
    g_state.autoMode = g_auto;
    g_state.telegramMinutes = g_cfg.telegramMinutes;
    SdCard sd(dir);
    sd.init(); // Carpetas De La SD Junto Al exe, Como La microSD
    g_state.log("M8AX - SSD (Disco) En " + sd.root());
    loadEmbeddedImages();

    g_iconBig = (HICON)LoadImageA(hInstance, MAKEINTRESOURCEA(1),
                                  IMAGE_ICON, 32, 32,
                                  LR_DEFAULTCOLOR | LR_SHARED);
    g_iconSmall = (HICON)LoadImageA(hInstance, MAKEINTRESOURCEA(1),
                                    IMAGE_ICON, 16, 16,
                                    LR_DEFAULTCOLOR | LR_SHARED);
    g_taskbarCreatedMsg = RegisterWindowMessageA("TaskbarCreated");

    WNDCLASSEXA wc{};
    wc.cbSize = sizeof(wc);
    // Al Cambiar El Tamano, Windows Pide Repintar Entero Y Pego Mi Doble
    // Buffer. Sin Borrar Antes, Que Si No Se Ve El Flash.
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = wndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = "M8AXNerdMinerPC";
    wc.hIcon = g_iconBig;
    wc.hIconSm = g_iconSmall;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    RegisterClassExA(&wc);

    // Que Windows No Me Reescale La Ventana Borrosa En Pantallas Con
    // Escala Mayor Del 100%. Lo Cargo En Dinamico, Que En Windows Viejos
    // Esto No Existe.
    {
        HMODULE u32 = GetModuleHandleA("user32.dll");
        typedef BOOL(WINAPI * SetCtxFn)(HANDLE);
        SetCtxFn setCtx = u32 ? (SetCtxFn)GetProcAddress(
                                    u32, "SetProcessDpiAwarenessContext")
                              : nullptr;
        if (setCtx)
            setCtx((HANDLE)-4);
        else
            SetProcessDPIAware();
    }
    // Ventana Inicial Como Siempre, Ni Enorme Ni Nada: El Multiplo Entero Que Quepa En El Area De
    // Trabajo Y Medio Centimetro Mas Por Cada Lado, Que Con Eso El Titulo Ya Se Ve Entero Sin
    // Puntitos. En Un Atom 1024x600 Nace Lo Mayor Que Puede, Que No Hay Mas Pantalla.
    RECT wa{0, 0, 1280, 800};
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &wa, 0);
    int mult = std::min((wa.right - wa.left) * 19 / 20 / FB_W,
                        (wa.bottom - wa.top) * 19 / 20 / FB_H);
    if (mult < 2)
        mult = 2;
    if (mult > 6)
        mult = 6;
    // Mido El Titulo Con La Fuente De Windows Y Sumo Icono Y Botones, Para
    // Que Se Vea Entero Sin Puntitos. Si Con Eso La Ventana Se Queda
    // Corta, La Hago Mas Ancha Manteniendo El 4:3, Sin Salirme De La
    // Pantalla.
    const char *titulo =
        "M8AX NerdMiner PC - F11 Pantalla Completa, Flechas Cambian Pantalla, A Modo Auto 1 Min";
    int anchoTitulo = 0;
    {
        NONCLIENTMETRICSA ncm{};
        ncm.cbSize = sizeof(ncm);
        if (SystemParametersInfoA(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0))
        {
            HFONT f = CreateFontIndirectA(&ncm.lfCaptionFont);
            HDC dc = GetDC(nullptr);
            if (f && dc)
            {
                HGDIOBJ antes = SelectObject(dc, f);
                SIZE sz{};
                if (GetTextExtentPoint32A(dc, titulo, int(strlen(titulo)), &sz))
                    anchoTitulo = int(sz.cx);
                SelectObject(dc, antes);
            }
            if (dc)
                ReleaseDC(nullptr, dc);
            if (f)
                DeleteObject(f);
        }
    }
    int botones = GetSystemMetrics(SM_CXSIZE) * 3 + GetSystemMetrics(SM_CXSMICON) +
                  GetSystemMetrics(SM_CXFRAME) * 2 + 24;
    int clienteW = std::max(FB_W * mult + 40, anchoTitulo + botones + 8);
    int clienteH = clienteW * FB_H / FB_W;
    int maxW = (wa.right - wa.left) * 19 / 20, maxH = (wa.bottom - wa.top) * 19 / 20;
    if (clienteW > maxW)
    {
        clienteW = maxW;
        clienteH = clienteW * FB_H / FB_W;
    }
    if (clienteH > maxH)
    {
        clienteH = maxH;
        clienteW = clienteH * FB_W / FB_H;
    }
    RECT wr{0, 0, clienteW, clienteH};
    // TRUE: Mi Barra De Menu Come Su Alto Arriba, Y El Cliente Sigue
    // En 4:3 Como Siempre. Si Con Marco Y Menu La Ventana Se Sale
    // Del Area De Trabajo, El Cliente Encoge Un Pelo Manteniendo
    // El 4:3, Que En Pantallas Pequenas No Hay Mas Sitio.
    AdjustWindowRect(&wr, WS_OVERLAPPEDWINDOW, TRUE);
    int marcoW = (wr.right - wr.left) - clienteW;
    int marcoH = (wr.bottom - wr.top) - clienteH;
    if (clienteW + marcoW > maxW)
    {
        clienteW = std::max(FB_W, maxW - marcoW);
        clienteH = clienteW * FB_H / FB_W;
    }
    if (clienteH + marcoH > maxH)
    {
        clienteH = std::max(FB_H, maxH - marcoH);
        clienteW = clienteH * FB_W / FB_H;
    }
    wr = RECT{0, 0, clienteW, clienteH};
    AdjustWindowRect(&wr, WS_OVERLAPPEDWINDOW, TRUE);
    int winW = wr.right - wr.left, winH = wr.bottom - wr.top;
    // Al Abrir, Centrada En El Monitor Principal. Solo Al Crearla: Si
    // Luego La Mueves O La Estiras, Se Queda Donde La Dejes.
    int winX = int(wa.left) + std::max(0, (int(wa.right - wa.left) - winW) / 2);
    int winY = int(wa.top) + std::max(0, (int(wa.bottom - wa.top) - winH) / 2);
    // Mi Revoloteo De Arranque: Solo Si La Ventana Nace Normal. Si
    // Windows Me Pide Nacer Minimizado, Maximizado U Oculto, Caso A
    // Windows Y Nazco Como Siempre, Centrado.
    g_animWa = wa;
    g_animClienteW = clienteW;
    g_animClienteH = clienteH;
    g_animFinalX = winX;
    g_animFinalY = winY;
    g_animFinalW = winW;
    g_animFinalH = winH;
    g_animActiva = cmdShow == SW_SHOWNORMAL || cmdShow == SW_SHOW ||
                   cmdShow == SW_SHOWNA || cmdShow == SW_SHOWNOACTIVATE;
    RECT nacimiento{winX, winY, winX + winW, winY + winH};
    if (g_animActiva)
        nacimiento = rectAnimacion(0.0);
    HWND hwnd = CreateWindowA(
        wc.lpszClassName,
        titulo,
        WS_OVERLAPPEDWINDOW, nacimiento.left, nacimiento.top,
        nacimiento.right - nacimiento.left,
        nacimiento.bottom - nacimiento.top,
        nullptr, creaBarraMenu(), hInstance, nullptr);
    if (!hwnd)
        return 1;
    if (!g_gfx.init(hwnd))
        return 1;
    if (g_iconBig)
        SendMessage(hwnd, WM_SETICON, ICON_BIG, (LPARAM)g_iconBig);
    if (g_iconSmall)
        SendMessage(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)g_iconSmall);
    if (g_animActiva)
        ensureBackBuffer(hwnd, clienteW, clienteH);
    ShowWindow(hwnd, cmdShow);
    g_animInicio = GetTickCount64();
    UpdateWindow(hwnd);

    StratumMiner miner(g_cfg);
    NetDataService net(g_cfg, miner.stats(), g_state, sd);
    WebServer web(g_cfg, miner.stats(), net.data(), g_state, sd, miner.threadCount());
    g_miner = &miner;
    g_net = &net;
    miner.setConsoleSink([](const std::string &l)
                         { g_state.log(l); });
    miner.start();
    aplicaHorario();
    net.start();
    web.start();
    g_state.log(std::string("M8AX - Minero PC Arrancado - Motor SHA ") + miner.engineName());

    auto start = std::chrono::steady_clock::now();
    auto lastFrame = start;
    MSG msg{};
    bool running = true;
    while (running)
    {
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            if (msg.message == WM_QUIT)
                running = false;
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (!running)
            break;
        auto now = std::chrono::steady_clock::now();
        double dt = std::chrono::duration<double>(now - lastFrame).count();
        // Dibujo A Los fps Que Toca Segun El Tamano: 30 En Ventana Normal, 20
        // O 15 En Pantalla Muy Grande, Y Oculta O En La Bandeja No Dibujo
        // Nada, Solo Miro LEDs, Pitidos Y Modo Auto 4 Veces Por Segundo.
        // Minar Va Igual Siempre, Esto Solo Es Dibujar.
        bool oculto = g_inTray || IsIconic(hwnd) || !IsWindowVisible(hwnd);
        double intervalo = 1.0 / 30.0;
        if (oculto)
        {
            intervalo = 0.25;
        }
        else
        {
            RECT rc;
            GetClientRect(hwnd, &rc);
            int64_t area = int64_t(rc.right - rc.left) * (rc.bottom - rc.top);
            if (area > int64_t(2560) * 1440)
                intervalo = 1.0 / 15.0;
            else if (area > int64_t(1920) * 1200)
                intervalo = 1.0 / 20.0;
            // Las Pantallas Quietas ( Precio, Reloj, Tiempo, Luna, Noticias... )
            // Cambian Una Vez Por Segundo Como Mucho. Dibujarlas 30 Veces
            // Era Gastar CPU Para Ver Lo Mismo: A 15 Se Ven Igual Y Esa
            // CPU Mina. Los Juegos Y Las Animaciones Siguen A 30, Que Ahi
            // Si Se Nota.
            static const bool pantallaQuieta[SCREEN_COUNT] = {
                false, true, true, true, false, true, true, false, false, false,
                false, true, true, true, false, true, true, true, false, false,
                false, false, false, false, false, false, false, false, false, false,
                false, false, false, false, false, false, false, false, false, false,
                false, false, false, false, false, true, true, false, false, true,
                false};
            if (g_screen >= 0 && g_screen < SCREEN_COUNT &&
                pantallaQuieta[g_screen] &&
                intervalo < 1.0 / 15.0)
                intervalo = 1.0 / 15.0;
        }
        // Revoloteando, A 60 fps Aunque La Pantalla Sea Quieta: El
        // Movimiento Manda, Que A 15 Iria A Saltos. Son Dos Segundos.
        if (g_animActiva && !oculto)
            intervalo = 1.0 / 60.0;
        if (dt < intervalo)
        {
            Sleep(g_animActiva ? 1 : 2);
            continue;
        }
        lastFrame = now;
        if (g_cierreActiva)
        {
            pasoCierre(hwnd);
        }
        else if (g_animActiva)
        {
            if (oculto)
                terminaAnimacion(hwnd, true);
            else
                pasoAnimacion(hwnd);
        }
        // Mi Horario: Si Lo Cambian Desde La Web Se Aplica Al Momento,
        // Y Cada Dos Segundos Se Mira La Hora Para Entrar Y Salir Solo.
        {
            static ULONGLONG ultimoHorario = 0;
            static int horarioAplicado = -1;
            ULONGLONG ahoraMs = GetTickCount64();
            if (horarioNumero() != horarioAplicado)
            {
                horarioAplicado = horarioNumero();
                ultimoHorario = ahoraMs;
                aplicaHorario();
                refrescaMenuOpciones();
            }
            else if (ahoraMs - ultimoHorario >= 2000)
            {
                ultimoHorario = ahoraMs;
                aplicaHorario();
            }
        }
        double timeSec = std::chrono::duration<double>(now - start).count();

        if (g_state.screen.load() != g_screen)
        {
            g_screen = g_state.screen.load();
            g_autoTimer = 0;
        }
        // Al Entrar En Las Simulaciones Empiezan De Cero, Venga De
        // Donde Venga: Automatico, Teclas, Raton O Web.
        static int pantallaAnterior = -1;
        if (g_screen == PANTALLA_SIMULACIONES &&
            pantallaAnterior != PANTALLA_SIMULACIONES)
            reiniciaSimulaciones(timeSec);
        g_auto = g_state.autoMode.load();
        if (g_auto)
        {
            // En Las Simulaciones El Automatico No Corta Al Minuto:
            // Se Queda Hasta Que Acaban Todas Y Luego Sigue.
            if (g_screen == PANTALLA_SIMULACIONES)
            {
                if (simulacionesAcabadas(timeSec,
                                         miner.stats().hashrate.load()))
                    nextScreen(1);
            }
            else
            {
                g_autoTimer += dt;
                if (g_autoTimer >= 60.0)
                    nextScreen(1);
            }
        }
        pantallaAnterior = g_screen;
        // Pitidos: A La Hora En Punto, A Y Media Y Si Mino Un Bloque ( Pi Pi
        // Pi Cada 30 s Hasta Hacer Clic ), Como En Mi Firmware. Nada Mas:
        // Ni SOS, Ni Telegram, Ni Juegos, Ni Shares. Y Con sonido = 0 En
        // El config.ini, Silencio Total.

        {
            LedClock lc;
            lc.nowMs = (int64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
                           now - start)
                           .count();
            lc.epochSec = nowEpoch();
            static int64_t epochCache = -1;
            static std::tm tmvCache{};
            if (lc.epochSec != epochCache)
            {
                epochCache = lc.epochSec;
                std::time_t t = (std::time_t)lc.epochSec;
                localtime_s(&tmvCache, &t);
            }
            std::tm tmv = tmvCache;
            lc.hour = tmv.tm_hour;
            lc.minute = tmv.tm_min;
            lc.second = tmv.tm_sec;
            lc.wday = tmv.tm_wday;
            lc.month = tmv.tm_mon + 1;
            lc.mday = tmv.tm_mday;
            g_ledOut = g_leds.tick(lc, miner.stats().hashrate.load(),
                                   miner.stats().valids.load(), g_screen,
                                   g_state.ledsOff.load(), g_input.clicked);
            if (g_ledOut.beepMs > 0 && g_cfg.sound)
            {
                int f = g_ledOut.beepFreq, ms = g_ledOut.beepMs;
                try
                {
                    std::thread([f, ms]()
                                { Beep(f, ms); })
                        .detach();
                }
                catch (...) {} // Un pitido no me tira el minero
            }
        }

        if (oculto)
        {
            g_input.clicked = false;
            g_input.typed = 0;
            g_input.backspace = false;
            if (g_inTray)
                updateTrayTooltip(hwnd);
        }
        else
        {
            render(hwnd, timeSec);
        }
    }

    // Al Cerrar, Primero Dejo De Minar. Si Espero A La Web Y A Los Datos
    // Con Los Hilos A Tope, El PC Se Queda Tieso Y El Raton Con El Reloj
    // Como 10 Segundos, Que Ya Me Pasaba. El Hilo De Datos Puede Estar En
    // Plena Cadena De Peticiones Y Su stop() Espera A Que Acabe Toda,
    // Asi Que No Espero Ni A Ese Ni A La Web: El Minero Para Limpio Y
    // Windows Cierra Los Sockets Que Queden Al Salir. Cerrar Es Al Momento.
    miner.stop();
    releaseBackBuffer();
    g_gfx.shutdown();
    ExitProcess(0);
}