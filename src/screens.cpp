// M8AX - Las 50 Pantallas: Dispatch De Las Portadas Del Firmware Original
// ( Esp23_2432s028r.cpp ), Bloque A Bloque:
//   screens_blk0.cpp   0-9     screens_blk1.cpp  10-19    screens_blk2.cpp  20-29
//   screens_blk3.cpp  30-39    screens_blk4.cpp  40-49
// Nada Inventado: Textos, Posiciones, Colores Y Fondos Del Original.
#include "screens_common.hpp"

namespace m8ax
{

    // Nombres Exactos De WEB_PANT[] Del Firmware, Selector Web Incluido
    static const char *NAMES[SCREEN_COUNT] = {
        "Minero - Pantalla Principal: Hashrate, Pool Y Datos De Minado",
        "Precio BTC - Precio En Grande, Altura De Bloque, Hashrate Y Fecha",
        "Reloj - Hora Y Fecha",
        "Gráfica BTC - Precio De Bitcoin De Las Últimas 24 Horas",
        "Halving - Cuenta Atrás Del Halving Y Fuegos Artificiales Con Cada Share",
        "Tiempo - Temperatura, Humedad, Presión, Viento, Lluvia, UV Y Previsión",
        "Astronomía - Luna Dibujada, Fase, Salida Y Puesta, Distancia Y Todos Sus Datos",
        "ECG Hashrate - Electro Con Los Últimos 30 Min De Hashrate",
        "Gran Hash - Hora, Fecha, Precio BTC A 1 Día Y 1 Semana Y Barra De Hash/s",
        "Hash Gigante - Hashrate En Números Gigantes Con Barra De Criptos",
        "Reloj Rico / No Rico - Hora, Fecha, KH/s, Bloques Válidos Y Barras De KH/s Y 24 H",
        "Frases Bitcoin - Frases Aleatorias Sobre Bitcoin",
        "Datos Del Minero - KH/s, WiFi, Ciudad, Temperatura Y Enlaces",
        "Calendario - Calendario Del Mes Con La Hora En Dígitos",
        "Factorización Nerd - Factorizando Números Y Datos Nerd ( GH/Día, GOPS, MOPS, TOPS )",
        "Noticias - Noticias Numeradas Con Hora, Fecha, KH/s, Temperatura Y Rico / No Rico",
        "Frases - Frases Numeradas Con Fecha, KH/s, Temperatura Y Rico / No Rico",
        "Precios Cripto - Los 18 Precios De Binance A La Vez, Con Flechas De Sube Y Baja",
        "Banner M8AX - Banner Animado ( Necesita RAM Libre )",
        "Primos - Cálculo De Números Primos",
        "Cifras - Juego De Cifras Que Se Resuelve Solo En Bucle",
        "Hanoi - Torres De Hanoi Resolviéndose Solas",
        "Tetris - Tetris Jugado Por La CPU",
        "Ajedrez - Partida De Ajedrez Entre Dos CPU",
        "Galaxian - Galaxian Jugado Por La CPU",
        "Nemesis - Matamarcianos Estilo Gradius",
        "Asteroides - Asteroides Jugado Por La CPU",
        "Pong - Pong Con Hashrate Y Hora",
        "Krakout - Rompeladrillos Estilo Arkanoid",
        "Snake - Snake Jugado Por La CPU",
        "Flappy Hash - Flappy Bird Con Tu Hashrate",
        "Doom - Demo 3D Estilo Doom",
        "Life - Juego De La Vida De Conway",
        "Fractales - Mandelbrot, Julia, Burning Ship, Tricorn Y Newton",
        "Fractal 3D - Fractales En 3D",
        "Atractores - Atractores Extraños",
        "Galaxias - Simulación De Galaxias",
        "Lluvia - Efecto De Lluvia Animada",
        "Acuario - Peces, Cangrejo Y Algas",
        "Demoscene - Efectos Calculados Pixel A Pixel",
        "Dado Y Moneda - El Dado Y La Moneda De La Suerte",
        "Notas - Bloc De Notas Con Teclado Táctil",
        "Calculadora - Calculadora Táctil",
        "Simon - Juego De Memoria Simon",
        "Conecta 4 - El 4 En Raya Contra La CPU",
        "QR Bitcoin - Código QR Para Donar Bitcoin Con KH/s",
        "Gracias - Agradecimiento Con Enlaces A YouTube Y PayPal",
        "Cine MSX - El Minero De M8AX, Película De 1 Minuto Con Fecha, Hora Y Hashrate",
        "Mensaje - Dibujo Enviado Desde La Web",
        "S O S - Fecha Y Hora, Hashrate Y S O S En Morse Parpadeando En Blanco Y Negro"};

    const char *screenName(int index)
    {
        if (index < 0 || index >= SCREEN_COUNT)
            return "?";
        return NAMES[index];
    }

    // Pantalla Sin Configurar: NEGRO Con Texto Legible. Nada De Escribir Sobre La Imagen Setup, Que No Se
    // Leia.
    static void drawSinConfig(ScreenContext &c)
    {
        c.gfx.clear(palette::BLACK);
        c.gfx.text(160, 40, "M8AX - NerdMiner PC", 24, palette::YELLOW, 1);
        c.gfx.text(160, 90, "Sin Configurar", 16, palette::WHITE, 1);
        c.gfx.text(160, 120, "Edita El config.ini", 16, palette::WHITE, 1);
        c.gfx.text(160, 142, "Y Pon Tu Wallet", 16, palette::WHITE, 1);
        c.gfx.text(160, 180, "El config.ini Esta Junto Al .exe", 12, palette::GRAY, 1);
    }

    void drawScreen(ScreenContext &ctx)
    {
        if (ctx.screenIndex == 0 && ctx.cfg.walletIsExample())
        {
            drawSinConfig(ctx);
            return;
        }
        if (drawBlk0(ctx))
            return;
        if (drawBlk1(ctx))
            return;
        if (drawBlk2(ctx))
            return;
        if (drawBlk3(ctx))
            return;
        if (drawBlk4(ctx))
            return;
        ctx.gfx.clear(palette::BLACK);
    }

} // Fin De Namespace M8ax