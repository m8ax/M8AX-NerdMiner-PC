// M8AX - Las 50 Pantallas De La CYD, Version PC
#pragma once
#include "gfx.hpp"
#include "miner.hpp"
#include "netdata.hpp"
#include "config.hpp"
#include "appstate.hpp"
#include <string>

namespace m8ax
{

    struct InputState
    {
        int mouseX = -1, mouseY = -1; // En Coordenadas Del Framebuffer
        bool mouseDown = false;
        bool clicked = false; // Clic En Este Frame
        int clickX = -1, clickY = -1;
        char typed = 0; // Caracter Tecleado En Este Frame
        bool backspace = false;
    };

    struct ScreenContext
    {
        Gfx &gfx;
        MinerStats &stats;
        MarketData &data;
        const Config &cfg;
        InputState &input;
        double timeSec; // Segundos Desde El Arranque, Para Animaciones
        int screenIndex;
        bool autoMode;
        int threads;
        AppState *state = nullptr;
    };

    constexpr int SCREEN_COUNT = 50;
    const char *screenName(int index);
    void drawScreen(ScreenContext &ctx);
    bool drawBlk0(ScreenContext &ctx); // Pantallas 0-9   ( screens_blk0.cpp )
    bool drawBlk1(ScreenContext &ctx); // Pantallas 10-19 ( screens_blk1.cpp )
    bool drawBlk2(ScreenContext &ctx); // Pantallas 20-29 ( screens_blk2.cpp )
    bool drawBlk3(ScreenContext &ctx); // Pantallas 30-39 ( screens_blk3.cpp )
    bool drawBlk4(ScreenContext &ctx); // Pantallas 40-49 ( screens_blk4.cpp )

} // Fin De Namespace M8ax