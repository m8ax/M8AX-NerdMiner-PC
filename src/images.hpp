// M8AX - Imagenes Originales Del Firmware, Embebidas Como Recurso En El exe
#pragma once
#include "assets/images_manifest.hpp"
#include "gfx.hpp"

namespace m8ax
{

    // Carga El Blob RGB565 Desde El Recurso Del .exe ( O De Fichero Suelto En Desarrollo ).
    bool loadEmbeddedImages();
    bool imagesLoaded();
    // Dibuja Una Imagen Original ( 320x170 O 320x70 ) En El Framebuffer.
    void drawImage(Gfx &gfx, Img img, int x = 0, int y = 0);
    // Fondo Completo Estilo Firmware: Imagen Superior 320x170 Y Barra Inferior 320x70.
    void drawFirmwareBackground(Gfx &gfx, Img top, bool greenBottom = false);

    // ---- Fondo En Alta Resolucion ----
    // Las Imagenes Originales Son Arrays RGB565 De 320x170 Y 320x70. Para
    // Ventana Grande Se Pre-Escalan x4 Una Sola Vez ( Debanding Del RGB565 +
    // Lanczos + Nitidez Suave, Ver images.cpp ) Y Se Guardan En cache. Al
    // Presentar, Los Pixeles Que La Mascara De Gfx Marca Como Fondo Intacto
    // Salen De Esa Version Grande; El Dibujo De Encima Y La Letra Van Como
    // Siempre, Nitidos. No Se Inventa Dibujo Nuevo Ni Se Cambia La
    // Composicion: Es La Misma Imagen, Ampliada Limpio. Y El Limite Es El
    // Que Es: El Detalle Que No Esta En Los 320 px Originales No Aparece.
    struct HiResImage
    {
        int w = 0, h = 0;
        std::vector<uint32_t> px; // RGB888 Empaquetado Como El Framebuffer
    };
    // Construye ( O Devuelve De cache ) La Version x4 De Una Imagen.
    const HiResImage *hiResImage(Img img);
    // Compone El Frame A Resolucion De Ventana En Dst ( W*H En (Ox,Oy) De Un
    // Buffer dstW x dstH ): Fondo En Alta Resolucion Donde La Mascara Lo
    // Marca Y Framebuffer Tal Cual En El Resto. Brightness Atenua Solo El
    // Fondo ( El Dibujo Ya Viene Atenuado En El Framebuffer; Los LEDs Van A
    // Tope Encima ). False Si No Hay Fondo O No Se Amplia: Que Main Presente
    // Como Antes.
    bool compositeHiResBackground(Gfx &gfx, uint32_t *dst, int dstW, int dstH,
                                  int ox, int oy, int w, int h,
                                  double brightness);

} // Fin De Namespace M8ax