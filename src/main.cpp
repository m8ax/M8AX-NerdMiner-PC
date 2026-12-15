// M8AX - NerdMiner En PC: Ventana Win32, Framebuffer 320x240 Escalado Y Pantalla Completa
// El Frame Se Compone Entero Fuera De Pantalla ( Bandas Negras + Imagen Escalada Suave +
// Letra Nitida + LEDs, Que Ya Van En El Framebuffer ) Y Se Presenta De Golpe Con UN BitBlt.
// Antes Se Pintaba Directo Sobre La Ventana: FillRect Negro, Luego StretchBlt Y Luego La
// Letra Con TextOut. Cada Paso Intermedio Se Podia Llegar A Ver, Y Eso Era El Parpadeo.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX // Que windows.h No Pise Std::min/std::max Con Sus Macros
#endif
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h> // Shell_NotifyIcon, Para La Bandeja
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
static RECT g_savedRect{};
static DWORD g_savedStyle = 0;
static int g_scaleX = 0, g_scaleY = 0, g_scaleW = 0, g_scaleH = 0;
static AppState g_state;
static LedController g_leds;
static LedOutput g_ledOut;
// Doble Buffer: Aqui Se Monta El Frame Entero, Al Tamano Del Cliente, Y Luego Va A Pantalla Con Un Solo
// BitBlt ( Ver Render() ). Solo Se Recrea Si Cambia El Tamano ( Resize O Pantalla Completa ).
static HDC g_backDc = nullptr;
static HBITMAP g_backBmp = nullptr;
static HBITMAP g_backOld = nullptr;
static uint32_t *g_backBits = nullptr; // Pixeles Del Doble Buffer, Para Componer Por Capas
static int g_backW = 0, g_backH = 0;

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

static bool ensureBackBuffer(HWND hwnd, int w, int h)
{
    if (g_backDc && g_backW == w && g_backH == h)
        return true;
    releaseBackBuffer();
    HDC screen = GetDC(hwnd);
    if (!screen)
        return false;
    g_backDc = CreateCompatibleDC(screen);
    // DIB De 32 Bits, Como El Framebuffer De Gfx. Asi La Letra Con ANTIALIASED_QUALITY Sale Igual De
    // Nitida Que En Pantalla Y El BitBlt Final Es Copia Directa, Sin Convertir Nada.
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h; // De Arriba Abajo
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

// ---- Bandeja Del Sistema ( Minimizar A Tray ) ----
// Al Minimizar, La Ventana Se Esconde Y Queda Solo El Icono Junto Al Reloj, Con El Hashrate
// En El Tooltip. El Minero Sigue En Sus Hilos, Y La Web, Los LEDs, Los Pitidos Y El Cambio
// Automatico De Pantalla Siguen Como Si Nada. Lo Unico Que Para Es Dibujar Una Ventana Que
// Nadie Ve ( Ver El Bucle De WinMain ): Esa CPU, Mejor Para Minar. Doble Clic En El Icono O
// Restaurar Y La Ventana Vuelve; Salir Cierra De Verdad.
#define WM_TRAYICON (WM_APP + 1)
static const UINT TRAY_ICON_ID = 1;
static const UINT ID_TRAY_RESTORE = 1001;
static const UINT ID_TRAY_EXIT = 1002;
static HICON g_iconBig = nullptr;   // 32x32, Ventana Y Alt+Tab
static HICON g_iconSmall = nullptr; // 16x16, Titulo, Barra Y Bandeja
static bool g_inTray = false;
static UINT g_taskbarCreatedMsg = 0; // explorer.exe Se Ha Reiniciado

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

// El Hashrate Del Tooltip Se Refresca Como Mucho 1 Vez Por Segundo, Y Solo Si El Texto Cambio. No Hay
// Que Marear A La Bandeja.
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

static void minimizeToTray(HWND hwnd)
{
    if (g_inTray)
        return;
    // Si Estabamos En Pantalla Completa, Primero Se Sale A Ventana. Si No, El Cursor Quedaria Oculto
    // Sobre El Escritorio Y No Habria Forma De Pinchar El Menu De La Bandeja. Al Restaurar Vuelve En
    // Ventana.
    if (g_fullscreen)
        toggleFullscreen(hwnd);
    g_inTray = true;
    addTrayIcon(hwnd);
    ShowWindow(hwnd, SW_HIDE);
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
}

static void trayMenu(HWND hwnd)
{
    HMENU menu = CreatePopupMenu();
    if (!menu)
        return;
    AppendMenuA(menu, MF_STRING, ID_TRAY_RESTORE, "Restaurar");
    AppendMenuA(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuA(menu, MF_STRING, ID_TRAY_EXIT, "Salir");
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
    if (cmd == ID_TRAY_RESTORE)
        restoreFromTray(hwnd);
    else if (cmd == ID_TRAY_EXIT)
        DestroyWindow(hwnd); // WM_DESTROY Quita El Icono Y Cierra
}

// WM_SIZING: Al Estirar Con El Raton La Imagen No Se Deforma. El Area Cliente Guarda Siempre El 320x240
// Del Framebuffer, O Sea 4:3. Esto Solo Manda En El Arrastre Manual De Un Borde O Una Esquina:
// Maximizar, Aero Snap Y Pantalla Completa ( F11 / Alt+Enter ) No Pasan Por WM_SIZING, Ocupan Lo Que
// Ocupan Y El Contenido Va Centrado Con Bandas Negras Si No Da 4:3 ( Ver Render() ). Si No Hay Que
// Tocar El Rectangulo Propuesto ( Pantalla Completa, Maximizada O Sin Borde De Redimension ) Devuelve
// False Y Que Lo Gestione DefWindowProc.
static bool keepClientAspectOnSizing(HWND hwnd, WPARAM edge, RECT *r)
{
    if (g_fullscreen || IsZoomed(hwnd))
        return false;
    if (!(GetWindowLong(hwnd, GWL_STYLE) & WS_THICKFRAME))
        return false;
    bool left = edge == WMSZ_LEFT || edge == WMSZ_TOPLEFT ||
                edge == WMSZ_BOTTOMLEFT;
    bool right = edge == WMSZ_RIGHT || edge == WMSZ_TOPRIGHT ||
                 edge == WMSZ_BOTTOMRIGHT;
    bool top = edge == WMSZ_TOP || edge == WMSZ_TOPLEFT ||
               edge == WMSZ_TOPRIGHT;
    bool bottom = edge == WMSZ_BOTTOM || edge == WMSZ_BOTTOMLEFT ||
                  edge == WMSZ_BOTTOMRIGHT;
    if (!left && !right && !top && !bottom)
        return false;

    // Marco Y Caption Reales De Esta Ventana, Con Su DPI De Ahora: Lo Que Sobra Entre El Rectangulo De
    // Ventana Y El Cliente. Asi El 4:3 Es El Del Cliente, No El De La Ventana Entera.
    RECT win{}, cli{};
    GetWindowRect(hwnd, &win);
    GetClientRect(hwnd, &cli);
    POINT cliTL{cli.left, cli.top}, cliBR{cli.right, cli.bottom};
    ClientToScreen(hwnd, &cliTL);
    ClientToScreen(hwnd, &cliBR);
    int frameW = (win.right - win.left) - (cliBR.x - cliTL.x);
    int frameH = (win.bottom - win.top) - (cliBR.y - cliTL.y);
    if (frameW < 0)
        frameW = 0;
    if (frameH < 0)
        frameH = 0;

    // El Cliente Que Propone El Raton, Corregido A 4:3 Segun Por Donde Se Estire: Borde Lateral, Manda
    // El Ancho Y El Alto Sale Solo ( Arriba Fijo, Crece Hacia Abajo ); Borde De Arriba O Abajo, Manda
    // El Alto Y El Ancho Sale Solo ( Izquierda Fija, Crece A La Derecha ); Esquina, Encaja Dentro De Lo
    // Propuesto Y La Esquina Nunca Pasa De Donde Esta El Raton En Ningun Eje.
    int w = (r->right - r->left) - frameW;
    int h = (r->bottom - r->top) - frameH;
    if ((left || right) && (top || bottom))
    {
        if ((long long)w * FB_H > (long long)h * FB_W)
            w = (h * FB_W + FB_H / 2) / FB_H;
        else
            h = (w * FB_H + FB_W / 2) / FB_W;
    }
    else if (left || right)
    {
        h = (w * FB_H + FB_W / 2) / FB_W;
    }
    else
    {
        w = (h * FB_W + FB_H / 2) / FB_H;
    }
    // Minimo: El Framebuffer A Su Tamano Natural, 320x240. Tambien Es 4:3, Asi Que Basta Fijar Los Dos.
    // Por Debajo La Letra Ya No Se Lee.
    if (w < FB_W || h < FB_H)
    {
        w = FB_W;
        h = FB_H;
    }

    // El Lado Contrario Al Que Se Arrastra Se Queda Anclado. Solo Se Mueven Los Lados Que Se Estan
    // Estirando, Y El Que Sale Derivado.
    if (left)
        r->left = r->right - (w + frameW);
    else
        r->right = r->left + (w + frameW);
    if (top)
        r->top = r->bottom - (h + frameH);
    else
        r->bottom = r->top + (h + frameH);
    return true;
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
    switch (msg)
    {
    case WM_SYSCOMMAND:
        // Minimizar ( Boton, Menu De Ventana O Barra De Tareas ) Va A La Bandeja, No A La Barra De
        // Tareas.
        if ((wp & 0xFFF0) == SC_MINIMIZE)
        {
            minimizeToTray(hwnd);
            return 0;
        }
        break;
    case WM_SIZE:
        // Minimizada Por Otro Camino ( Win+D, Mostrar Escritorio, Minimizar Todo ): Mismo Sitio, La
        // Bandeja. Maximizar Y Restaurar No Se Tocan.
        if (wp == SIZE_MINIMIZED)
            minimizeToTray(hwnd);
        break;
    case WM_DESTROY:
        removeTrayIcon(hwnd); // Que No Quede El Icono Huerfano Al Salir
        g_inTray = false;
        releaseBackBuffer();
        PostQuitMessage(0);
        return 0;
    case WM_SIZING:
        // Arrastrar Un Borde O Una Esquina Mantiene El Cliente En 4:3, Sin Deformar La Imagen.
        // Maximizar Y Pantalla Completa No Pasan Por Aqui: Ahi Manda El Letterbox De Render(), Que
        // Centra Sin Deformar.
        if (keepClientAspectOnSizing(hwnd, wp, (RECT *)lp))
            return TRUE;
        break;
    case WM_ERASEBKGND:
        // Nada De Borrar El Fondo A La Vista: El Frame Llega Ya Compuesto En El Doble Buffer Y Tapa
        // Todo El Cliente. Si Windows Borrara Con La Brocha De La Clase Antes De Cada Repintado (
        // Resize, Destapar La Ventana ), Se Veria El Flash.
        return 1;
    case WM_PAINT:
    {
        // Repintado Que Pide Windows ( Destapar, Resize Modal... ): Se Vuelca El Ultimo Frame
        // Compuesto, Sin Recomponer Ni Borrar Nada. El Bucle Principal Presenta El Siguiente Frame
        // Entero En 33 ms O Menos, Ya Al Tamano Nuevo Si Cambio.
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        if (g_backDc)
        {
            BitBlt(hdc, 0, 0, g_backW, g_backH, g_backDc, 0, 0, SRCCOPY);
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
                g_state.avisaModoAuto(g_auto); // Cartelito En El Medio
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
    case WM_RBUTTONDOWN:
        nextScreen(1);
        return 0;
    case WM_MOUSEWHEEL:
        nextScreen(GET_WHEEL_DELTA_WPARAM(wp) > 0 ? -1 : 1);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

// ---- Avisos A Pantalla Completa, Como En El Firmware ----
// Bloque Minado ( mensajeBloque ): Fondo Negro, Letra Grande De Color Aleatorio, Parpadea
// Cada 5 s ( Visible 3 s ) Alternando ES/EN Hasta Que Se Toca O Se Hace Clic. Navidad Y
// Ano Nuevo ( nevarFelicita ): Nieve 5 s Y Texto 1,5 s, Del 20 Dic Al 6 Ene, Al Arrancar
// Y Luego Los Dias Pares A Y Media En Horas Pares ( 8-15, 19-23 Y Hasta Las 2 ), Una Vez
// Por Hora. Sin Pitidos Extra.
static void dibujaAvisos(double timeSec)
{
    bool ingles = false;
    if (g_leds.avisoBloqueVisible((int64_t)(timeSec * 1000.0), ingles))
    {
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
        return;
    }
    // Navidad Y Ano Nuevo
    static bool arranqueHecho = false;
    static int claveHecha = -1;
    static double navDesde = -100.0;
    static int navCopos = 100;
    static float copoX[200], copoY[200];
    static double ultimoT = 0;
    double dt = timeSec - ultimoT;
    ultimoT = timeSec;
    std::time_t tt = (std::time_t)nowEpoch();
    std::tm tmv{};
    localtime_s(&tmv, &tt);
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
    if (t < 0 || t >= 6.5)
        return;
    g_gfx.fillRect(0, 0, FB_W, FB_H, col(0, 0, 0));
    if (t < 5.0)
    {                                                 // Nieve: Copos Blancos De 2x2 Cayendo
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
    { // Texto Grande Centrado, Color Al Azar
        static const Color pal[] = {col(255, 60, 60), col(60, 255, 60),
                                    col(255, 255, 60), col(60, 255, 255), col(255, 60, 255),
                                    col(255, 160, 40), col(255, 255, 255)};
        Color c = pal[int(timeSec * 2) % 7];
        g_gfx.text(160, 85, mes == 12 ? "FELIZ NAVIDAD" : "HAPPY NEW YEAR",
                   24, c, 1);
    }
}

static void render(HWND hwnd, double timeSec)
{
    // La Escala De Ventana Se Calcula Antes De Dibujar: La Capa De Letra Nitida La Necesita Para
    // Encolar El Texto A Resolucion Real ( Ver gfx.hpp ).
    RECT rc0;
    GetClientRect(hwnd, &rc0);
    int cw0 = rc0.right - rc0.left, ch0 = rc0.bottom - rc0.top;
    if (cw0 <= 0 || ch0 <= 0)
    { // Minimizada: No Hay Nada Que Presentar
        g_input.clicked = false;
        g_input.typed = 0;
        g_input.backspace = false;
        return;
    }
    double scale0 = std::min(double(cw0) / FB_W, double(ch0) / FB_H);
    g_scaleW = int(FB_W * scale0);
    g_scaleH = int(FB_H * scale0);
    g_scaleX = (cw0 - g_scaleW) / 2;
    g_scaleY = (ch0 - g_scaleH) / 2;
    g_gfx.beginTextOverlay(scale0 > 1.05);
    g_gfx.beginFrame(); // Mascara De Fondo Nueva Para Este Frame
    ScreenContext ctx{g_gfx, g_miner->stats(), g_net->data(), g_cfg, g_input,
                      timeSec, g_screen, g_auto, g_miner->threadCount(), &g_state};
    drawScreen(ctx);
    dibujaAvisos(timeSec); // Bloque Minado O Navidad, Como El Firmware
    // Lo Que Manda La Web: Apagar Pantalla, Parpadeo, Noche Y Brillo ( Como El Firmware )
    double factor = 1.0;
    bool blank = false;
    {
        factor = g_state.brightness.load() / 255.0;
        if (g_state.nightMode.load() == 1)
            factor *= 0.25;
        blank = !g_state.screenOn.load() || g_state.nightMode.load() == 2 ||
                (nowEpoch() < g_state.blinkUntilEpoch.load() &&
                 (nowEpoch() % 2) == 0);
        uint32_t *px = g_gfx.pixels();
        if (blank)
        {
            for (int i = 0; i < FB_W * FB_H; i++)
                px[i] = 0;
        }
        else if (factor < 0.999)
        {
            for (int i = 0; i < FB_W * FB_H; i++)
            {
                uint32_t v = px[i];
                uint32_t r = uint32_t(((v >> 16) & 255) * factor);
                uint32_t g = uint32_t(((v >> 8) & 255) * factor);
                uint32_t b = uint32_t((v & 255) * factor);
                px[i] = (r << 16) | (g << 8) | b;
            }
        }
        // Los 3 LEDs Virtuales RGB, Como Los De La CYD, Cada Uno En El Hueco Libre De Su Pantalla (
        // Tabla ledPosicion En leds.hpp ). Con LEDs OFF En La Web Desaparecen Del Todo, No Se Dibujan.
        // Cada LED Lleva Carcasa Oscura Con Aro Gris: De Noche El Brillo Logico Es 15/255 Como En El
        // Firmware, Y Sobre Fondos Claros ( Donacion, Gracias ) El Punto Tenue Parecia Apagado Aunque
        // Funcionaba. El Brillo Visual Mapea 15 -> 195 Y 255 -> 255 ( A 120 Se Veian Apagados De Mas;
        // Tenue De Noche, Pero Con El Color R/G/B Bien Claro, Como El LED Fisico De La CYD ), Y Con Un
        // Brillo Blanco En La Esquina Cuando Esta Encendido.
        if (!g_state.ledsOff.load())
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
        if (!blank && g_state.cartelModoAutoVisible())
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

    // Aqui Se Compone El Frame ENTERO En El Doble Buffer ( Bandas Negras + Imagen Escalada + Letra
    // Nitida; Los LEDs Ya Van Pintados En El Framebuffer ) Y Se Presenta Con Un Solo BitBlt. Antes Todo
    // Esto Iba Directo Al DC De La Ventana: El FillRect Negro De Cada Frame, La Imagen Sin Letra Y La
    // Letra TextOut A TextOut Eran Estados Intermedios Visibles A 30 fps. Ese Era El Parpadeo. Y Si El
    // Offscreen No Se Pudiera Crear ( Sin Memoria ), Se Compone Directo A Pantalla Como Antes: Peor,
    // Pero Nunca Pantalla Negra.
    bool conBuffer = ensureBackBuffer(hwnd, cw0, ch0);
    HDC pantalla = GetDC(hwnd);
    HDC hdc = conBuffer ? g_backDc : pantalla;
    // Fondos En Alta Resolucion: Si La Pantalla Lleva Imagen Original De
    // Fondo, Se Compone Por Capas En El Doble Buffer. El Fondo Intacto
    // Sale De Su Version x4 Con Lanczos Y Sin Bandas RGB565 ( images.cpp
    // ), Y El Dibujo De Encima ( Juegos, Barras, LEDs, El Hueco Del KH
    // Borrado ) Va Tal Cual Del Framebuffer, Nitido. La Letra Despues, En
    // Su Capa Nitida Como Siempre. Sin Fondo, O Sin Doble Buffer, El
    // Escalado Suave HALFTONE De Antes. A Escala 1, Tal Cual.
    bool compuesto = false;
    if (conBuffer && !blank && g_backBits)
        compuesto = compositeHiResBackground(g_gfx, g_backBits, cw0, ch0,
                                             g_scaleX, g_scaleY, g_scaleW,
                                             g_scaleH, factor);
    if (!compuesto)
    {
        // Bandas Negras, En El Offscreen: No Se Ven Hasta El Blit. Solo
        // Si No Hay Composicion Por Capas, Que Esa Ya Las Trae Pintadas
        // En Su Base Cacheada Y Rellenar Otra Vez Es Gastar CPU.
        RECT full{0, 0, cw0, ch0};
        FillRect(hdc, &full, (HBRUSH)GetStockObject(BLACK_BRUSH));
        bool ampliar = (g_scaleW != FB_W || g_scaleH != FB_H);
        SetStretchBltMode(hdc, ampliar ? HALFTONE : COLORONCOLOR);
        if (ampliar)
            SetBrushOrgEx(hdc, 0, 0, nullptr);
        StretchBlt(hdc, g_scaleX, g_scaleY, g_scaleW, g_scaleH,
                   g_gfx.dc(), 0, 0, FB_W, FB_H, SRCCOPY);
    }
    if (!blank)
        g_gfx.flushTextOverlay(hdc, g_scaleX, g_scaleY,
                               double(g_scaleH) / FB_H, factor);
    if (conBuffer)
        BitBlt(pantalla, 0, 0, cw0, ch0, g_backDc, 0, 0, SRCCOPY);
    ReleaseDC(hwnd, pantalla);

    g_input.clicked = false;
    g_input.typed = 0;
    g_input.backspace = false;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR cmdLine, int cmdShow)
{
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

    std::string dir = exeDir();
    g_cfg = loadConfig(dir + "\\config.ini");
    g_auto = g_cfg.autoScreen;
    g_state.autoMode = g_auto;
    g_state.telegramMinutes = g_cfg.telegramMinutes;
    SdCard sd(dir);
    sd.init(); // Carpetas De La SD Junto Al exe, Como La microSD
    g_state.log("M8AX - SSD (Disco) En " + sd.root());
    loadEmbeddedImages();

    // Icono Propio, El Logo M8AX ( Recurso ICON 1 De assets.rc, El Mismo Que Se Ve En El Explorador ).
    // El Grande Para Ventana Y Alt+Tab, El Pequeno Para Titulo, Barra De Tareas Y Bandeja.
    g_iconBig = (HICON)LoadImageA(hInstance, MAKEINTRESOURCEA(1),
                                  IMAGE_ICON, 32, 32,
                                  LR_DEFAULTCOLOR | LR_SHARED);
    g_iconSmall = (HICON)LoadImageA(hInstance, MAKEINTRESOURCEA(1),
                                    IMAGE_ICON, 16, 16,
                                    LR_DEFAULTCOLOR | LR_SHARED);
    g_taskbarCreatedMsg = RegisterWindowMessageA("TaskbarCreated");

    WNDCLASSEXA wc{};
    wc.cbSize = sizeof(wc);
    // CS_HREDRAW/VREDRAW: Al Cambiar El Tamano Se Pide El WM_PAINT Entero, Que Vuelca El Doble Buffer.
    // Sin Borrado Previo: WM_ERASEBKGND Devuelve 1 Y La Clase No Lleva Brocha De Fondo, Para Que Nunca
    // Se Vea Un Borrado Antes Del Frame Compuesto.
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = wndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = "M8AXNerdMinerPC";
    wc.hIcon = g_iconBig;
    wc.hIconSm = g_iconSmall;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    RegisterClassExA(&wc);

    // DPI: Que Windows No Reescale La Ventana Con Borrosidad En Pantallas Con Escala Mayor Del 100%. Se
    // Carga En Dinamico, Que En Windows Viejos Esto No Existe.
    {
        HMODULE u32 = GetModuleHandleA("user32.dll");
        typedef BOOL(WINAPI * SetCtxFn)(HANDLE);
        SetCtxFn setCtx = u32 ? (SetCtxFn)GetProcAddress(
                                    u32, "SetProcessDpiAwarenessContext")
                              : nullptr;
        if (setCtx)
            setCtx((HANDLE)-4); // PER_MONITOR_AWARE_V2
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
    // El Titulo Entero De Primeras, Sin Los Puntitos: Se Mide Con La Fuente De Titulo De Windows Y Se
    // Suman Icono Y Botones. Si El Multiplo Entero Se Queda Corto ( Pantalla Con Escala Alta ), La
    // Ventana Nace Mas Ancha Manteniendo El 4:3 Del Cliente, Sin Salirse Del Area De Trabajo.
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
    AdjustWindowRect(&wr, WS_OVERLAPPEDWINDOW, FALSE);
    int winW = wr.right - wr.left, winH = wr.bottom - wr.top;
    // Al Abrir, Centrada En El Area De Trabajo Del Monitor Principal ( Wa Ya Viene En Pixeles Reales
    // Con El DPI De Arriba ). Solo Al Crearla: Si Luego La Mueves O La Estiras, Se Queda Donde La
    // Dejes.
    int winX = int(wa.left) + std::max(0, (int(wa.right - wa.left) - winW) / 2);
    int winY = int(wa.top) + std::max(0, (int(wa.bottom - wa.top) - winH) / 2);
    HWND hwnd = CreateWindowA(
        wc.lpszClassName,
        titulo,
        WS_OVERLAPPEDWINDOW, winX, winY, winW, winH,
        nullptr, nullptr, hInstance, nullptr);
    if (!hwnd)
        return 1;
    if (!g_gfx.init(hwnd))
        return 1;
    if (g_iconBig)
        SendMessage(hwnd, WM_SETICON, ICON_BIG, (LPARAM)g_iconBig);
    if (g_iconSmall)
        SendMessage(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)g_iconSmall);
    ShowWindow(hwnd, cmdShow);
    UpdateWindow(hwnd);

    StratumMiner miner(g_cfg);
    NetDataService net(g_cfg, miner.stats(), g_state, sd);
    WebServer web(g_cfg, miner.stats(), net.data(), g_state, sd, miner.threadCount());
    g_miner = &miner;
    g_net = &net;
    miner.setConsoleSink([](const std::string &l)
                         { g_state.log(l); });
    miner.start();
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
        // Yo Ajusto Los fps De Dibujo Al Tamano: En Ventana Normal 30,
        // En Pantalla Muy Grande 20 O 15, Y Oculta O En La Bandeja Ni
        // Dibujo, Solo Miro LEDs, Pitidos Y Modo Auto 4 Veces Por
        // Segundo. Minar Va Igual Siempre: Esto Solo Es Dibujar, Y La
        // CPU Que No Gasto En Dibujar Es Para El Minero.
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
        }
        if (dt < intervalo)
        {
            Sleep(2);
            continue;
        }
        lastFrame = now;
        double timeSec = std::chrono::duration<double>(now - start).count();

        // La Web Puede Cambiar De Pantalla Y El Modo Auto
        if (g_state.screen.load() != g_screen)
        {
            g_screen = g_state.screen.load();
            g_autoTimer = 0;
        }
        g_auto = g_state.autoMode.load();
        if (g_auto)
        {
            g_autoTimer += dt;
            if (g_autoTimer >= 60.0)
                nextScreen(1);
        }
        // Pitidos: A La Hora En Punto, A Y Media Y Si Mino Un Bloque ( "Pi Pi Pi" Cada 30 s Hasta
        // Hacer Clic, Como En Mi Firmware ). Fuera El SOS ( La Pantalla 49 Ya Solo Dibuja Los
        // Cuadros ), Telegram, Los Juegos Y Los Shares. El Unico Beep Es El De Abajo, Y Con
        // Sonido = 0 En config.ini No Suena Nada De Nada.

        // LEDs Virtuales RGB Y Pulsos De Hora Y Media Hora, Como La CYD
        {
            LedClock lc;
            lc.nowMs = (int64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
                           now - start)
                           .count();
            lc.epochSec = nowEpoch();
            std::time_t t = (std::time_t)lc.epochSec;
            std::tm tmv{};
            localtime_s(&tmv, &t);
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
                std::thread([f, ms]()
                            { Beep(f, ms); })
                    .detach();
            }
        }

        if (oculto)
        {
            // Oculta O En La Bandeja No Dibujo Nada, Que Esa CPU Es Para Minar. Minero, Web,
            // LEDs, Pitidos Y Cambio Automatico De Pantalla Siguen Como Si Nada; Solo Se Refresca El
            // Hashrate Del Tooltip Del Icono Si Esta En La Bandeja.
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

    web.stop();
    net.stop();
    miner.stop();
    releaseBackBuffer();
    g_gfx.shutdown();
    return 0;
}