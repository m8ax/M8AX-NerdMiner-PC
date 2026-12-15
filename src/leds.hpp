// M8AX - Los 3 LEDs RGB De La CYD, Pero Virtuales En El PC
//
// Esto Tiene Que Hacer EXACTAMENTE Lo Mismo Que En Mi Firmware
// ( Esp23_2432s028r.cpp, Apartado "LEDS RGB DEL MINERO -
// COMPORTAMIENTO", actualizaLeds()/manejandoLeds()/m8axPitidoTick() ).
// Resumen De Como Van, Que Luego Nadie Se Acuerda:
//   HR > 900 KH/s   : Rojo, Verde, Azul De Uno En Uno, En Ciclo.
//   0 < HR <= 900   : Azul Fijo, Y Rojo Y Verde Parpadeando A La Vez.
//   HR = 0          : Azul Fijo Y Rojo Parpadeando. Algo Va Mal.
//   Noche 20-08     : Lo Mismo Pero Tenue ( 15/255 ), Que Hay Que Dormir.
//   Vie/sab/dom     : Cambios Cada 500 ms En Vez De 1000 ms. Es Finde.
//   Bloque Minado   : Fiesta 12 H, Colores Al Azar Cada 80 ms A Tope,
//                     Y Pitido "Pi Pi Pi" Como En Mi Firmware: Al
//                     Minarlo Y Repetido Cada 30 s Hasta tocar/clic,
//                     Igual Que El Aviso En Pantalla. Fuera Los
//                     Pitidos De SOS, Telegram, Shares Y Juegos: El
//                     Altavoz Solo Suena A La Hora, A Y Media Y Si
//                     Mino Un Bloque, Que Eso Si Hay Que Celebrarlo.
//   10 De Marzo     : Los 3 A La Vez Cambiando De Color Al Azar, A Tope.
//                     Ese Dia Es Mio Y Se Nota.
//   Hora/media Hora : "Pi Pi" ( 2 Destellos Cortos ) / "Piiii" ( 1 Largo ),
//                     En Cualquier Pantalla, Con Su Pitido, Que Es El
//                     Unico Que Queda. De Noche Tenues En Pantallas
//                     Normales, Para No Deslumbrar.
//   Apagado Web     : Manda Sobre Todo. El Pitido De hora/media Sigue,
//                     Que Eso Es Otra Cosa.
//   Juegos          : Cada Juego Con Sus Destellos De Siempre, A Tope Y
//                     EXACTOS A Los De Mi Firmware: Cada Uno Llama A Sus
//                     Helpers Originales ( pongLeds/ledFlash/galLed/
//                     nemLed/astLed/fracLed/f3Led/smnLed/banLed... ) Y
//                     digitalWrite() Escribe En El Estado Compartido De
//                     Abajo, Que Es Lo Que Se Dibuja. Nada De Destellos
//                     Genericos Inventados, Que Se Nota.
//   Navidad         : Nieve + FELIZ NAVIDAD / HAPPY NEW YEAR Del 20 Dic
//                     Al 6 Ene ( nevarFelicita De Mi Firmware ), Al
//                     Arrancar Y En Dias Pares A Y Media De Horas Pares
//                     En Sus Franjas. Sin LEDs Ni Pitidos Extra.
//   Bloque Minado   : Fiesta LED 12 H + Aviso En Pantalla ES/EN Que
//                     Parpadea Cada 5 s ( Visible 3 s ) Hasta tocar/clic,
//                     Con Su "Pi Pi Pi" Cada 30 s Hasta El Clic.
//
// La Logica Va Con El Reloj Inyectado Para Poder Probarla En El
// Selftest Sin Esperar A Que Den Las Y Media De Verdad.
#pragma once
#include <cstdint>
#include <chrono>

namespace m8ax
{

    constexpr int LED_BRILLO_DIA = 255;
    constexpr int LED_BRILLO_NOCHE = 15;
    constexpr int64_t LED_MS_NORMAL = 1000;
    constexpr int64_t LED_MS_FINDE = 500;
    constexpr int64_t LED_MS_FIESTA = 80;
    constexpr int64_t LED_FIESTA_BLOQUE_MS = 12LL * 3600 * 1000; // 12 Horas De Fiesta, Que Un Bloque No Sale Cada Dia
    constexpr int PITIDO_CORTO_MS = 70;
    constexpr int PITIDO_HUECO_MS = 110;
    constexpr int PITIDO_LARGO_MS = 400;
    constexpr int PITIDO_BLOQUE_MS = 80; // Cada "Pi" Del Bloque Minado ( SND_P_BLOQUE )
    constexpr int PITIDO_BLOQUE_HUECO_MS = 100;
    constexpr int64_t PITIDO_BLOQUE_REPITE_MS = 30000; // SND_BLOQUE_REPITE_MS De Mi Firmware
    constexpr int SND_FREQ = 2000;                     // Hz, El Tono Casio De Mi Firmware

    struct LedClock
    {
        int64_t nowMs = 0;    // Monotono, Para Los Intervalos
        int64_t epochSec = 0; // Para Pillar La Hora En Punto / Y Media
        int hour = 12, minute = 0, second = 0;
        int wday = 1;            // 0=domingo .. 6=sabado ( Como Struct Tm )
        int month = 1, mday = 1; // Month 1..12
    };

    struct LedOutput
    {
        uint8_t r = 0, g = 0, b = 0;  // Brillo 0..255 De Cada LED
        int beepFreq = 0, beepMs = 0; // Pitido De Este Tick ( 0 = Ninguno )
    };

    // ---- M8AX - Estado LED De Los Juegos ( El digitalWrite De Mi Firmware ) ----
    // Los Helpers Originales De Cada Juego Escriben Aqui, Con LOW =
    // Encendido Como En La CYD, Que Asi Lo Hice Yo Y Asi Se Queda.
    // En La Placa ledFlash() Bloqueaba Con Delay(ms) Y Apagaba; Aqui No Se
    // Puede Parar El PC Por Un LED, Asi Que Se Apunta La Hora De Apagado Y
    // El Controlador Lo Apaga Cuando Toca. Minimo 90 ms Para Que Se Vea
    // Bien A 30 fps: Los Flashes De 15-35 ms Del Original En El PC Casi
    // Ni Se Pillaban ( En Varios Juegos Parecia Que No Hacian
    // Nada ). Es La Unica Adaptacion, Y Ni Se Nota.
    inline uint8_t g_gameLedR = 0, g_gameLedG = 0, g_gameLedB = 0;
    inline int64_t g_gameLedOffAtMs = -1;
    inline int64_t gameLedNowMs()
    {
        return (int64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
                   std::chrono::steady_clock::now().time_since_epoch())
            .count();
    }
    inline void gameLedOff()
    {
        g_gameLedR = g_gameLedG = g_gameLedB = 0;
        g_gameLedOffAtMs = -1;
    }
    inline void gameLedWrite(int pin, int level)
    { // Pin 0=R,1=G,2=B; LOW(0)=encendido, Como En La Placa
        uint8_t v = level == 0 ? 255 : 0;
        if (pin == 0)
            g_gameLedR = v;
        else if (pin == 1)
            g_gameLedG = v;
        else if (pin == 2)
            g_gameLedB = v;
        g_gameLedOffAtMs = -1; // Escritura Directa: Manda Hasta Que Alguien Escriba Otra Cosa
    }
    inline void gameLedSet(bool r, bool g, bool b, uint8_t br = 255)
    {
        g_gameLedR = r ? br : 0;
        g_gameLedG = g ? br : 0;
        g_gameLedB = b ? br : 0;
        g_gameLedOffAtMs = -1;
    }
    inline void gameLedFlash(bool r, bool g, bool b, int ms)
    {
        gameLedSet(r, g, b);
        g_gameLedOffAtMs = gameLedNowMs() + (ms < 90 ? 90 : ms);
    }
    inline void gameLedFlashUntil(bool r, bool g, bool b, int64_t offAtMs)
    {
        gameLedSet(r, g, b);
        g_gameLedOffAtMs = offAtMs;
    }

    // ---- M8AX - Navidad / Ano Nuevo ( nevarFelicita De Mi Firmware ) ----
    // Epoca: 20 Dic - 6 Ene. Toca Al Arrancar ( Si Es Epoca ) Y Luego En
    // Dias Pares, A Y Media, En Horas Pares De 8-15, 19-23 O <=2, Una Vez
    // Por Hora ( Clave mes/dia/hora, Para No Repetir ). Diciembre: FELIZ
    // NAVIDAD Con 100 Copos; Enero: HAPPY NEW YEAR Con 200, Que El Ano
    // Nuevo Merece El Doble. Nieve 5 s + Texto 1,5 s.
    inline bool esEpocaNavidad(int month, int mday)
    {
        return (month == 12 && mday >= 20) || (month == 1 && mday <= 6);
    }
    inline bool navidadHorario(int month, int mday, int hour, int minute)
    {
        return esEpocaNavidad(month, mday) && minute == 30 && (hour % 2 == 0) &&
               ((hour >= 8 && hour <= 15) || (hour >= 19 && hour <= 23) || hour <= 2) &&
               (mday % 2 == 0);
    }

    // Pantallas "Normales": EXACTAMENTE Las Que En Mi Firmware Llaman A
    // manejandoLeds(), Comprobado Una A Una En Esp23_2432s028r.cpp, Que
    // De Memoria No Me Fio Ni Yo:
    // Minero 0, Precio 1, Reloj 2, Grafica BTC 3, Tiempo 5, Luna 6,
    // Gran Hash 8, Hash Gigante 9, Reloj Numeros 10, Frases BTC 11,
    // Datos 12, Calendario 13, MegaNerd 14, Noticias 15, Frases 16,
    // Precios 17, dado/moneda 40, QR 45, Gracias 46, Cine 47, Mensaje 48.
    // Halving 4, ECG 7, Banner 18 Y Primos 19 NO Llaman A manejandoLeds
    // En El Original, Tienen Sus Propios Destellos. Igual Que Los Juegos
    // Y El SOS 49. No Tocar, Que Asi Va En La CYD.
    static inline bool ledPantallaNormal(int screen)
    {
        switch (screen)
        {
        case 0:
        case 1:
        case 2:
        case 3:
        case 5:
        case 6:
        case 8:
        case 9:
        case 10:
        case 11:
        case 12:
        case 13:
        case 14:
        case 15:
        case 16:
        case 17:
        case 40:
        case 45:
        case 46:
        case 47:
        case 48:
            return true;
        default:
            return false;
        }
    }

    class LedController
    {
    public:
        explicit LedController(uint32_t seed = 0x4D384158u) : rng_(seed ? seed : 1) {}

        // hashrateHs: H/s. Valids: Contador De Bloques Minados.
        // Touched: Clic En Este Tick. Apaga El Aviso De Bloque Y Con El
        // La Repeticion Del Pitido, Como Tocar La CYD En Mi Firmware.
        LedOutput tick(const LedClock &c, double hashrateHs, uint64_t valids,
                       int screen, bool ledsOff, bool touched)
        {
            if (screen != lastScreen_)
            { // ledsLibres() Al Cambiar De Pantalla, Como En Mi Firmware
                lastScreen_ = screen;
                gameLedOff();
            }
            if (touched)
            { // toqueXY() Apaga El Aviso Y El Pitido De Bloque
                avisoActivo_ = false;
                bloquePitidoPaso_ = -1;
                bloquePitidoSigueMs_ = -1;
            }
            LedOutput out;
            const bool noche = (c.hour >= 20 || c.hour < 8);
            const bool finde = (c.wday == 0 || c.wday == 5 || c.wday == 6);
            const bool cumple = (c.month == 3 && c.mday == 10); // Mi Cumple. El Unico Que Hay En El Firmware, Faltaria Mas
            const bool normal = ledPantallaNormal(screen);

            // --- Bloque Minado: Solo Si El Contador SUBE Con El Programa
            // Abierto, Que Si Ya Venia De Antes No Hay Nada Que Celebrar.
            // Fiesta De 12 H Y "Pi Pi Pi" Al Momento, Repetido Cada 30 s
            // Hasta tocar/clic, Como En Mi Firmware ( SND_P_BLOQUE +
            // SND_BLOQUE_REPITE_MS ). Con Sonido = 0 En config.ini No
            // Suena, Que De Eso Se Encarga El Main Al Reproducirlo.
            if (validsPrev_ >= 0 && (int64_t)valids > validsPrev_)
            {
                fiestaHastaMs_ = c.nowMs + LED_FIESTA_BLOQUE_MS;
                avisoActivo_ = true; // Aviso ES/EN Hasta Tocar, Como En Mi Firmware
                avisoDesdeMs_ = c.nowMs;
                bloquePitidoSigueMs_ = c.nowMs; // El Primer "Pi Pi Pi", Ya
            }
            validsPrev_ = (int64_t)valids;
            const bool fiesta = c.nowMs < fiestaHastaMs_;

            // --- Pulsos De Hora En Punto / Y Media, En Cualquier Pantalla
            tickPulso(c, normal, noche, out);
            if (pulsoActivo_)
            {
                if (!ledsOff && pulsoOn_)
                {
                    uint8_t br = (uint8_t)(pulsoNoche_ && normal
                                               ? LED_BRILLO_NOCHE
                                               : LED_BRILLO_DIA);
                    out.r = out.g = out.b = br;
                }
                return out; // Mientras Dura El Pulso, Manda El Pulso
            }

            // Pitido De Bloque: Despues Del Pulso De hora/media, Que Ese
            // Manda ( En Mi Firmware M8axSonidoTick Espera A M8axPitidoOn ).
            // Suena Aunque Los LEDs Esten Apagados Desde La Web: El Sonido
            // Se Apaga Con Sonido = 0 En config.ini, No Con Los LEDs.
            tickBloque(c, out);

            if (ledsOff)
                return out; // Apagados Desde La Web: Manda Sobre Todo, Para Eso Estan

            // Cine MSX ( 47 ): Normal Salvo En La Fiesta BOOM, Donde El
            // Propio Cine Escribe Los LEDs ( Destello Con Hora De Apagado )
            if (screen == 47 && g_gameLedOffAtMs >= 0 &&
                gameLedNowMs() < g_gameLedOffAtMs)
            {
                out.r = g_gameLedR;
                out.g = g_gameLedG;
                out.b = g_gameLedB;
                return out;
            }

            // --- Juegos/animaciones: Lo Que Escriba El Juego Con Sus
            // Helpers Originales ( digitalWrite/ledFlash... ), A Tope Y Sin
            // Brillo De Noche, Como En La Placa. Mi Cumple Y La Fiesta De
            // Bloque NO Pisan Los Juegos: En Mi Firmware actualizaLeds()
            // Sale Si Ninguna Pantalla Normal Ha Avisado Hace Poco, Y Aqui
            // Igual. Jugando No Se Molesta.
            if (!normal)
            {
                if (g_gameLedOffAtMs >= 0 && gameLedNowMs() >= g_gameLedOffAtMs)
                    gameLedOff();
                out.r = g_gameLedR;
                out.g = g_gameLedG;
                out.b = g_gameLedB;
                return out;
            }

            // --- 10 De Marzo: Los 3 A La Vez, Color Al Azar, A Tope. Mi Dia.
            if (cumple)
            {
                if (c.nowMs - ultimoCambioMs_ >= LED_MS_FIESTA)
                {
                    ultimoCambioMs_ = c.nowMs;
                    paso_++;
                    if (paso_ % 8 == 0)
                        colorCumple_ = (uint8_t)(1 + rand() % 7);
                    mascara_ = (paso_ % 2 == 0) ? colorCumple_ : 0;
                }
                aplicaMascara(out, mascara_, LED_BRILLO_DIA);
                return out;
            }

            // --- Fiesta De Bloque: Combinaciones Al Azar Cada 80 ms, A Tope
            if (fiesta)
            {
                if (c.nowMs - ultimoCambioMs_ >= LED_MS_FIESTA)
                {
                    ultimoCambioMs_ = c.nowMs;
                    mascara_ = (uint8_t)(rand() % 8);
                }
                aplicaMascara(out, mascara_, LED_BRILLO_DIA);
                return out;
            }

            // --- Modo Normal, Segun El Hashrate Que Haya
            const uint8_t br = (uint8_t)(noche ? LED_BRILLO_NOCHE : LED_BRILLO_DIA);
            const int64_t ms = finde ? LED_MS_FINDE : LED_MS_NORMAL;
            if (c.nowMs - ultimoCambioMs_ >= ms)
            {
                ultimoCambioMs_ = c.nowMs;
                paso_++;
            }
            const double khs = hashrateHs / 1000.0;
            if (khs > 900.0)
            {
                // Rojo, Verde, Azul, Uno Cada Vez ( Paso 0 = Rojo )
                uint8_t p = (uint8_t)(paso_ % 3);
                out.r = p == 0 ? br : 0;
                out.g = p == 1 ? br : 0;
                out.b = p == 2 ? br : 0;
            }
            else if (khs > 0.0)
            {
                bool on = (paso_ % 2 == 0);
                out.b = br;
                out.r = on ? br : 0;
                out.g = on ? br : 0;
            }
            else
            {
                out.b = br;
                out.g = 0;
                out.r = (paso_ % 2 == 0) ? br : 0;
            }
            return out;
        }

        bool fiestaActiva(int64_t nowMs) const { return nowMs < fiestaHastaMs_; }
        // Aviso BLOQUE MINADO: Ciclo De 5 s, Visible 3 s, Alterna ES/EN.
        // Que Se Entere Todo El Mundo, En Los Dos Idiomas.
        bool avisoBloqueVisible(int64_t nowMs, bool &ingles) const
        {
            if (!avisoActivo_)
                return false;
            int64_t t = nowMs - avisoDesdeMs_;
            ingles = ((t / 5000) % 2) == 1;
            return (t % 5000) < 3000;
        }
        bool avisoBloqueActivo() const { return avisoActivo_; }

    private:
        uint32_t rand()
        { // Xorshift32, Rapido Y Sin Pedir Permiso A Nadie
            rng_ ^= rng_ << 13;
            rng_ ^= rng_ >> 17;
            rng_ ^= rng_ << 5;
            return rng_;
        }
        static void aplicaMascara(LedOutput &out, uint8_t m, uint8_t br)
        {
            out.r = (m & 1) ? br : 0;
            out.g = (m & 2) ? br : 0;
            out.b = (m & 4) ? br : 0;
        }

        // "Pi Pi Pi" De Bloque Minado: 3 Pitidos De 80 ms Con Huecos De
        // 100, Al Minarlo Y Cada 30 s Mientras El Aviso Siga Activo ( Hasta
        // tocar/clic ), Tal Cual SND_P_BLOQUE De Mi Firmware.
        void tickBloque(const LedClock &c, LedOutput &out)
        {
            if (bloquePitidoPaso_ >= 0)
            {
                const int64_t dur = (bloquePitidoPaso_ % 2 == 0)
                                        ? PITIDO_BLOQUE_MS
                                        : PITIDO_BLOQUE_HUECO_MS;
                if (c.nowMs - bloquePitidoT_ < dur)
                    return;
                bloquePitidoT_ = c.nowMs;
                bloquePitidoPaso_++;
                if (bloquePitidoPaso_ >= 5)
                {
                    bloquePitidoPaso_ = -1;
                    return;
                }
                if (bloquePitidoPaso_ % 2 == 0)
                {
                    out.beepFreq = SND_FREQ;
                    out.beepMs = PITIDO_BLOQUE_MS;
                }
                return;
            }
            if (!avisoActivo_ || bloquePitidoSigueMs_ < 0)
                return;
            if (c.nowMs < bloquePitidoSigueMs_)
                return;
            bloquePitidoSigueMs_ = c.nowMs + PITIDO_BLOQUE_REPITE_MS;
            bloquePitidoPaso_ = 0;
            bloquePitidoT_ = c.nowMs;
            out.beepFreq = SND_FREQ;
            out.beepMs = PITIDO_BLOQUE_MS;
        }

        void tickPulso(const LedClock &c, bool /*Normal*/, bool noche,
                       LedOutput &out)
        {
            if (pulsoActivo_)
            {
                const bool hora = (pulsoTipo_ == 1);
                const int64_t dur = (pulsoPaso_ % 2 == 0)
                                        ? (hora ? PITIDO_CORTO_MS : PITIDO_LARGO_MS)
                                        : PITIDO_HUECO_MS;
                if (c.nowMs - pulsoT_ < dur)
                    return;
                pulsoT_ = c.nowMs;
                pulsoPaso_++;
                if (pulsoPaso_ >= (hora ? 3 : 1))
                {
                    pulsoActivo_ = false;
                    pulsoOn_ = false;
                }
                else
                {
                    pulsoOn_ = (pulsoPaso_ % 2 == 0);
                    if (pulsoOn_)
                    { // Segundo "Pi"
                        out.beepFreq = SND_FREQ;
                        out.beepMs = PITIDO_CORTO_MS;
                    }
                }
                return;
            }
            // Pillar El Slot De Media Hora ( Como M8axPitidoTick En Mi Firmware )
            if (c.epochSec < 1700000000LL)
                return; // Sin Hora Fiable No Hay Pulso, No Vaya A Pitar A Las 3 De La Manana
            const int64_t slot = c.epochSec / 1800;
            if (slot == pulsoSlot_)
                return;
            if (c.minute % 30 != 0)
                return;
            pulsoSlot_ = slot;
            pulsoTipo_ = (c.minute == 0) ? 1 : 2;
            pulsoNoche_ = noche;
            pulsoPaso_ = 0;
            pulsoT_ = c.nowMs;
            pulsoActivo_ = true;
            pulsoOn_ = true;
            out.beepFreq = SND_FREQ;
            out.beepMs = (pulsoTipo_ == 1) ? PITIDO_CORTO_MS : PITIDO_LARGO_MS;
        }

        uint32_t rng_;
        int64_t ultimoCambioMs_ = -1000000;
        uint64_t paso_ = ~0ULL; // El Primer Cambio Lo Deja En 0 ( Rojo / Encendido )
        uint8_t mascara_ = 0;
        uint8_t colorCumple_ = 7;
        int64_t validsPrev_ = -1;
        int64_t fiestaHastaMs_ = -1;
        bool pulsoActivo_ = false;
        bool pulsoOn_ = false;
        bool pulsoNoche_ = false;
        int pulsoTipo_ = 0;
        int pulsoPaso_ = 0;
        int64_t pulsoT_ = 0;
        int64_t pulsoSlot_ = -1;
        int lastScreen_ = -1;
        bool avisoActivo_ = false;
        int64_t avisoDesdeMs_ = 0;
        int bloquePitidoPaso_ = -1; // -1 = No Esta Sonando El "Pi Pi Pi"
        int64_t bloquePitidoT_ = 0;
        int64_t bloquePitidoSigueMs_ = -1; // Cuando Toca Repetirlo ( Cada 30 s )
    };

    // ---- M8AX - Donde Van Los 3 LEDs En Cada Pantalla ----
    // Centro Del Grupo ( Los 3 LED Van A x-12, x, x+12, Radio 5: Ocupan
    // x-17..x+17, Y-5..y+5, 35x11 px En Total ). Esto Lo Revise Pantalla A
    // Pantalla Contra screens_blk*.cpp ( Textos, HUD, Campos De Juego Y
    // Fondos Con Iconos ) Porque Los LEDs Molestaban Tapando Cosas. Cada
    // Grupo Va En Un Hueco Sin Texto Ni Grafico Que Tapar. Los Patrones
    // Que Se Repiten:
    //   - HUD De Juego Con Hora A La Izquierda Y Hashrate A La Derecha En
    //     Y=9: Centro ( 160,10 ), Entre Los Dos, Sin Molestar A Ninguno.
    //   - Animacion A Pantalla Completa Con HUD Inferior ( Texto Izq. Y
    //     Hashrate Der. En Y=153 ): Centro Del HUD ( 160,161 ), NO Sobre
    //     La Animacion. Antes Doom/Life/Fractales/Galaxias/Lluvia/Demoscene
    //     Los Llevaban Arriba Y Tapaban El Dibujo. Mal.
    //   - Esquina Inferior Derecha ( 302,162/163 ): Sobre La Barra De
    //     Precios ( Y>=170 ) Y Bajo El Ultimo Texto De La Pantalla.
    // Y Estas Las Pedi Yo Expresamente, No Mover: Minero ( 0 ) A La Derecha
    // Del Relojito Bajo El 32-Bit Shares; Precios ( 17 ) Arriba Del Todo,
    // En La Fila De La Hora Y A Su Derecha; Cifras ( 20 ) Abajo, Encima De
    // La Barra De Precios; Notas/Calculadora/Simon/Conecta 4 ( 41-44 ) A La
    // Izquierda Del Boton LUZ Sin Pisar El MH/s, 4 px Mas A La Izquierda
    // Que Antes; QR ( 45 ) A La Derecha Del Hashrate; Pelicula ( 47 ) A La
    // Derecha De La fecha/hora.
    // Halving ( 4 ) Y Hash Gigante ( 9 ) Se Quedan Arriba A La Derecha,
    // Que Ahi Estan En Negro Libre Y Ya Los Di Por Buenos.
    struct LedPos
    {
        int x, y;
    };
    static inline LedPos ledPosicion(int screen)
    {
        static const LedPos POS[50] = {
            {205, 113}, // 0 Minero ( Mi P1 ): A La Derecha Del Relojito Bajo
                        // El 32-Bit Shares, Que Ahi Lo Quiero Yo. El Icono
                        // Del Reloj Impreso Ocupa x=155..166, Y=109..118 Y
                        // El Tiempo Minando ( Tam12, Der. En x=310 ) Empieza
                        // Hacia x=245: El Grupo ( 188..222, 108..118 ) Queda
                        // Entre Los Dos, Entre La Barra Del Dia ( Y=104 ) Y
                        // La De Segundos ( Y=124 ), Sin Tapar Nada
            {18, 4},    // 1 Precio BTC ( Mi P2 ): Arriba Del Todo A La
                        // Izquierda, Como Pedi Yo, Pegados Al Borde De
                        // Arriba Sin Tapar La Fecha Ni La Barra De Segundos
            {18, 4},    // 2 Reloj Minero ( Mi P3 ): Arriba Del Todo A La
                        // Izquierda, Como La P2, Sin Tapar Nada
            {160, 161}, // 3 Grafica BTC: Centro Del HUD Inferior, Entre El
                        // % 24H De La Izquierda Y El Rango De La Derecha
            {302, 8},   // 4 Halving ( Mi 5 ): Bien Ahi, Ya Lo Di Por Bueno
            {224, 4},   // 5 Tiempo ( Mi P6 ): Arriba Del Todo, Entre
                        // SOL/OPEN-METEO ( Acaba x~199 ) Y La Hora ( x~246 )
            {226, 4},   // 6 Luna ( Mi P7 ): Arriba Del Todo, En Su x De
                        // Siempre, Sin Tapar La Hora
            {175, 8},   // 7 ECG: Entre El Titulo Y El corazon/BPM
            {302, 163}, // 8 Gran Hash: Esquina Inf. Derecha, Bajo La Variacion
                        // Semanal ( Y=149 ) Y Sobre La Barra De Precios
            {302, 8},   // 9 Hash Gigante ( Mi 10 ): Bien Ahi, Ya Lo Di Por Bueno
            {301, 163}, // 10 Reloj De Numeros: Esquina Inf. Derecha, Bajo La
                        // Temp. ( x=250,Y=153 ) Sin Rozarla
            {302, 162}, // 11 QR+Frases ( Mi 12 ): Fuera De Los QR, Abajo A La
                        // Derecha; El Hashrate Va En x=128,Y=160 Y La Frase
                        // Acaba Antes, No Se Pisan
            {302, 162}, // 12 Datos Minero: Esquina Inf. Derecha, A La Derecha
                        // Del Hashrate ( x=230,Y=150 ) Y Fuera Del Reloj
            {238, 161}, // 13 Calendario: Abajo, Entre El mes/ano Y El Hashrate
            {288, 161}, // 14 MegaNerd: Abajo Derecha, Bajo Las Barras HMS;
                        // Antes En El Centro Tapaba La Factorizacion ( Y=154 )
            {302, 163}, // 15 Noticias: Esquina Inf. Derecha, A La Derecha Del
                        // Pie Centrado ( x=112,Y=160 )
            {302, 163}, // 16 Frases/cita: Esquina Inf. Derecha, Igual Que 15
            {216, 4},   // 17 Precios ( Mi P18 ): Arriba Del Todo Con La Hora,
                        // Como Pedi Yo ( Antes Iban Debajo De Ella ). La Hora
                        // Va Centrada En x=172,Y=0 ( Glifo ~148..196 ), El
                        // Titulo Acaba Antes De x=120 Y El Hashrate De La
                        // Derecha Empieza Hacia x=236: El Grupo ( 199..233,
                        // 3..13 ) Va En La Misma Fila, A La Derecha De La Hora
                        // Y Sin Pisar El Hashrate
            {302, 8},   // 18 Banner: Sup. Derecha. Las Letras Gigantes Pasan
                        // Por Toda La Pantalla, La Esquina Es Lo Que Menos Tapa
            {160, 10},  // 19 Primos: Arriba En El Centro, Entre Hora Y Hash
            {160, 161}, // 20 Cifras ( Mi P21 ): Abajo, Encima De La Barra De
                        // Precios, Como Pedi Yo ( Antes En El Centro, Mal ).
                        // Grupo 143..177 x 156..166, Sobre La Barra ( Y>=170 )
                        // Y Entre El Pie Izquierdo ( AC/FA, Acaba ~x=124 ) Y
                        // El Porcentaje De La Derecha ( Empieza ~x=270 )
            {160, 10},  // 21 Hanoi: Centro Del HUD ( Hora Izq., Hash Der. )
            {160, 10},  // 22 Tetris: Centro Del HUD; Campo Y Paneles Desde Y=28
            {115, 10},  // 23 Ajedrez: Centro Del HUD Pero Desplazado, Que En
                        // 160,10 Tapaba El Punto Indicador De La TT En ( 160,7 )
            {160, 10},  // 24 Galaxian: Centro Del HUD; La Formacion Va Desde Y=28
            {160, 10},  // 25 Nemesis: Centro Del HUD; El Campo Va Desde Y=28
            {160, 10},  // 26 Asteroides: Centro Del HUD; El Campo Va Desde Y=28
            {160, 10},  // 27 Pong: Entre Hora Y Hashrate Del HUD; Campo Desde Y=34
            {160, 161}, // 28 Krakout: Centro Del HUD Inferior ( nivel/vidas
                        // Izq., Hash Der. ); Arriba Tapaba La Primera Fila De
                        // Ladrillos ( Y=12 ) Y Este Juego No Tiene HUD Superior
            {160, 10},  // 29 Snake: Centro Del HUD; El Campo Va Desde Y=29
            {160, 10},  // 30 Flappy: Centro Del HUD Superior ( Franja Y<28 )
            {160, 161}, // 31 Doom: Centro Del HUD Inferior, No Sobre La Vista 3D
            {160, 161}, // 32 Life: Centro Del HUD Inferior ( GEN Izq., Hash
                        // Der. ), No Sobre Las Celulas, Que Ya Bastante Hay
            {160, 161}, // 33 Fractales: Centro Del HUD Inferior ( Nombre Izq.,
                        // Hash Der. ), No Sobre El Fractal
            {160, 10},  // 34 Fractal 3D: Centro Del HUD Superior ( Franja Y<28 )
            {160, 10},  // 35 Atractores: Centro Del HUD Superior ( Franja Y<28 )
            {160, 161}, // 36 Galaxias: Centro Del HUD Inferior, No Sobre Las
                        // Galaxias
            {160, 161}, // 37 Lluvia: Centro Del HUD Inferior ( LLUVIA M.HEX
                        // Izq., Hash Der. ), No Sobre La Lluvia
            {160, 10},  // 38 Acuario: Centro Del HUD Superior ( Franja De Cabecera )
            {160, 161}, // 39 Demoscene: Centro Del HUD Inferior ( Efecto Izq.,
                        // Hash Der. ), No Sobre El Efecto, Que Para Eso Esta
            {302, 8},   // 40 Dado Y Moneda: Sup. Derecha, A La Derecha Del Titulo
            {234, 10},  // 41 Notas ( Mi P42 ): A La Izquierda Del Boton LUZ
                        // ( x=256 ), 4 px Mas A La Izquierda, Como Pedi
            {234, 10},  // 42 Calculadora ( Mi P43 ): Igual, 4 px Mas A La Izquierda
            {234, 10},  // 43 Simon ( Mi P44 ): A La Izquierda De LUZ, Sin Pisar
                        // El MH/s ( Hashrate Acaba x=212; Grupo 217..251 )
            {234, 10},  // 44 Conecta 4 ( Mi P45 ): Igual Que Simon
            {205, 164}, // 45 QR: A La Derecha Del Hashrate ( Acaba x~176 ),
                        // Antes De Las Letras SITE ( x=242 ); Fuera Del QR,
                        // Que Un QR Con LEDs Encima No Lo Lee Ni El Movil
            {302, 8},   // 46 Gracias: Sup. Derecha, Sobre El Titulo Centrado
            {209, 4},   // 47 Pelicula: A La Derecha De La fecha/hora ( Acaba
                        // x~187 ), Antes Del Hashrate ( Empieza x~230 )
            {302, 8},   // 48 Mensaje: Sup. Derecha. Sin Mensaje Es Negro Libre;
                        // Con Dibujo, La Esquina Es Lo Que Menos Tapa
            {302, 8},   // 49 SOS: Sup. Derecha, Sobre Las Letras ( Y>=40 )
        };
        if (screen < 0 || screen > 49)
            return {302, 10};
        LedPos p = POS[screen];
        // Los LEDs 2 px Mas Abajo En General, Que Arriba Quedaban Pegados
        // Al Borde. Los De La Fila Inferior ( Y>=161, Sobre La Barra De
        // Precios Y>=170 ) Se Quedan Donde Estan: Con La Carcasa ( Radio 7 )
        // Bajarian Hasta Y=173 Y Pisarian La Barra De Precios.
        if (p.y < 161)
            p.y += 2;
        return p;
    }

} // Namespace M8ax