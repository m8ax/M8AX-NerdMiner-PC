# M8AX NerdMiner PC

Soy Marcos, M8AX, y Este Es Mi Minero De La CYD Llevado Al PC Con Windows.
El Mismo Que Tengo En La Placa, Con Sus 50 Pantallas, Pero Minando A Lo Que
Dé Tu CPU Y En Pantalla Completa Gigante Si Quieres. Lo He Hecho Yo Entero,
Pantalla A Pantalla, Y Lo Que Sale En Cada Una Es Lo Que Sale En Mi
Original, En Su Sitio. Nada Inventado.

- Es Un `.exe` Normal Y Corriente, Sin Instalar Librerías Ni Nada Raro.
  Se Lo Pasas A Quien Sea Y Funciona, Solo Su `config.ini` Al Lado Con Su
  Wallet.
- Mina De Verdad Por Stratum, Con Todos Los Hilos De Tu PC. En Mi i5 Saca
  Unos 20 MH/s, Que Comparado Con El 1 MH/s De La CYD Es Otro Mundo.
- Los Fondos Son Mis Imágenes Originales De La Placa, Las De Mis Arrays.
  Van Dentro Del `.exe`, Como En El Firmware.

## Qué Exe Uso, El De 32 O El De 64 Bits

En El ZIP Van Los Dos Ya Compilados, Con Las Mismas Funciones:

| Tu Windows | Ejecuta Este |
|---|---|
| 64 Bits, Lo Normal Hoy | `M8AX-NerdMiner-PC.exe` |
| 32 Bits | `M8AX-NerdMiner-PC-32bits.exe` |

Si No Sabes Cuál Tienes, En Configuración, Sistema, Acerca De, Pone El Tipo
De Sistema. El De 32 Bits Vale Para PCs Viejos, Tipo Un Atom, Que Para Eso
Lo Hice También.

## Compilarlo Tú Mismo

Lo Más Fácil: Doble Clic En `build.bat` Para 64 Bits O En `build32.bat`
Para 32 Bits, Y A Esperar. El Exe Queda En `build\Release\` O En
`build32\Release\`. Si Compilas El De 32, Renómbralo A
`M8AX-NerdMiner-PC-32bits.exe` Para No Confundirlo Con El De 64.

Lo Que Hace Falta Para Compilar, Por Si Se Me Olvida O Es Otro PC:
Visual Studio Con C++ Y CMake, En El PATH O En
`C:\Utilidades-Pc\cmake-*\bin`, Que Los .bat Lo Buscan En Los Dos Sitios.
Nada Más. Sin Librerías Externas Que Instalar.

Si Prefieres VS Code, Abre La Carpeta, Elige El Kit De Visual Studio Que
Quieras, El x64 Para 64 Bits O El x86 Para 32, Pon Release Y Dale A Build.
Para Minar Usa Release, Que Debug Va Más Lento, Aunque Compila Igual.

## Antes De Minar, El config.ini

Al Arrancar Se Crea El `config.ini` Junto Al Exe. Pon Tu Wallet, Que Si
Dejas La De Ejemplo Minas Para El Ejemplo Y Eso No Tiene Ninguna Gracia:

```ini
[minero]
pool = solobtc.nmminer.com
puerto = 3333
wallet = bc1qTU_WALLET_AQUI
worker = M8AX-PC
password = x
threads = 0
motor = auto
sonido = 1
pantalla_automatica = 0

[telegram]
token =
chat_id =
cada_minutos = 120

[web]
puerto_web = 8080
usuario_web =
clave_web =
```

La Pool Que Pongo Por Defecto Es `solobtc.nmminer.com` En El Puerto 3333.
La Puedes Cambiar Por La Que Quieras En El Config.

Me Presento A La Pool Con Mi Nombre Original, El De La Barra, Como En Mi
Firmware. Si Una Pool No Lo Deja Entrar, Reintento Con El Nombre Corto,
Que Lo Primero Es Minar. Y Autorizo Como Wallet.Worker Para Que En La Pool
Se Vea Tu Nombre Y No Solo La Dirección Entera. Si La Pool No Quiere
Worker, Entro Solo Con La Wallet Y A Minar Igual.

La Dificultad La Sugiero Acorde A Tu PC Desde El Principio, Según Los
Hilos Que Tengas, Para No Mandar Shares A Chorro Como Hace La Placa. Que
Eso En Un PC Solo Sirve Para Que La Pool Te Rechace La Mitad Y Te Marque
0 H/s. Luego La Voy Afinando Con Tu Hashrate Real.

Si Algo Falla, Junto Al Exe Se Escribe `M8AX-Minero.Log` Con Lo Que Ha
Pasado: Conexión, Pool, Dificultad, Shares Aceptados Y Rechazados Con Su
Motivo. Ese Es El Fichero Que Hay Que Mirar. Tiene Tope De 2 MB Y Se Poda
Solo, Que No Quiero Un Log De 600 MB En El Disco De Nadie. Lo Mismo Se Ve
En La Consola De La Web.

## Telegram, El Mismo Mensaje Que Mi Placa

Si Pones Tu Token Y Tu Chat En El Config, Te Manda El Mismo Mensaje Que
Mi CYD, Con Su Cabecera, Sus Romanos, Tu Ciudad Y Tu Temperatura, La Luna,
El Hashrate, Los Precios Y Hasta El Juego De Las Cifras. Solo Envía, No
Recibe Órdenes, Como En Mi Firmware. Cada Cuánto, Lo Pones Tú, De 5
Minutos A 24 Horas. Y Aunque No Tengas Telegram Configurado, El Mensaje Se
Graba Igual En El Disco, Que Para Eso Está.

## La Web, Como La De Mi Firmware

Al Arrancar Levanta La Web En Tu Red Local, En `http://IP-DE-TU-PC:8080`.
Windows Puede Pedir Permiso De Firewall La Primera Vez, Dale A Red Privada.
Desde Ahí Ves El Estado En Vivo, Cambias De Pantalla, Pones El Modo Auto,
La Noche, Los LEDs, Dibujas Un Mensaje Que Sale En La Pantalla, Cambias El
Tiempo De Telegram Y Miras La Consola. Sin Clave Por Defecto, Y Si Quieres
Clave La Pones Tú En El Config. Nada De Contraseñas Fijas Como Las De La
Placa, Que Esas Las Sabe Todo El Mundo.

## El SSD, Los Logs En Tu Disco

Todo Lo Que Mi Firmware Graba En La MicroSD Aquí Se Graba En El Disco,
Junto Al Exe, Con Las Mismas Carpetas Y Los Mismos Nombres De Siempre. Es
El SSD, En Masculino, Que Me Lo Han Corregido En Casa Y Con Razón.

Desde La Web Puedes Ver, Descargar, Borrar Y Subir Ficheros Ahí Dentro.
Lo Que Subas Va A La Carpeta `Uploads`, Siempre Al Mismo Sitio, Para Que
No Quede Todo Mezclado Con Los Logs. Y Al Descargar Guarda Con Su Nombre
De Verdad, No Con Una Letra Rara.

## Controles

| Tecla O Ratón | Qué Hace |
|---|---|
| F11 O Alt+Enter | Pantalla Completa Gigante, Esc Para Salir |
| Flechas, Espacio, Clic, Rueda | Cambiar De Pantalla |
| A | Modo Auto, Cambia Solo Cada Minuto |
| Inicio | Volver A La Pantalla Del Minero |
| Ratón Y Teclado | Notas, Calculadora, Simon, Conecta 4 Y Demás |

Al Pulsar La A Sale Un Cartelito En El Medio, Modo Auto On U Off, Que Si
No Sale Nada No Sabes Si Le Has Dado Bien. La Ventana Se Puede Estirar Y
Mantiene Su Proporción, Sin Deformarse, Y Al Minimizar Se Va Junto Al
Reloj Y Sigue Minando, Que Para Eso Está.

## Las Imágenes, Mejoradas Lo Que Se Puede

Mis Fondos Son De 320x170, Que Es Lo Que Hay En La Placa. Al Ampliarlos
Los Preparo En Grande Una Sola Vez, Sin Bandas De Color Y Sin Bloques,
Para Que En Una Pantalla Grande Se Vean Limpios. Pero Lo Digo Claro: El
Detalle Que No Está En La Imagen Original No Aparece Por Arte De Magia.
No Invento Dibujo Nuevo, Es Mi Imagen Ampliada Como Dios Manda.

## Las 50 Pantallas

Están Todas, Portadas De Mi Código: El Minero, El Precio, El Reloj, La
Gráfica, El Halving, El Tiempo De Tu Ciudad Y No El De China, La Luna, Los
Juegos Con Mi Lógica, El Ajedrez, El Galaxian Donde Los Malos Mueren, Que
Eso Hubo Que Pelearlo, Y Hasta El SOS. La Barra De Precios De Abajo Es La
Mía, La De Siempre.

Los Datos Son Reales: Precios, Tiempo Por Tu IP Como Hace Mi Firmware,
Noticias, Bloques Y Halving. Si No Hay Red, Se Queda Con Lo Último Y Sigue
Minando, Que Es Lo Importante.

El Hashrate Se Adapta Solo: Hasta 999.99 KH/s Como En La Placa, Y De Ahí
Pasa A MH/s Recortando Decimales Para Que Quepa Sin Salirse De La
Pantalla.

## Los LEDs Y Los Pitidos

Los Tres LEDs De La CYD Están Aquí También, Virtuales, Y Hacen Lo Mismo
Que En La Placa: El Ciclo De Colores Minando Bien, El Tenue De Noche, Más
Rápido El Fin De Semana, La Fiesta Si Minas Un Bloque Y El 10 De Marzo,
Que Eso Va En El Código Y No En El Config. En Los Juegos Destellan Como
En Mi Original, Cada Uno A Lo Suyo.

Pitidos Solo Tres: A La Hora En Punto, A Y Media, Y Si Minas Un Bloque,
Cada 30 Segundos Hasta Que Hagas Clic, Como En Mi Firmware. Con
`sonido = 0` En El Config,
Silencio Total.

## El Motor De Hash

Elige Solo El Más Rápido Que Soporte Tu CPU: SHA-NI Si Lo Tiene, Si No
AVX2, Si No SSE2, Que Ese Vale Hasta Para El Atom, Y Si No El Normal. En
Auto Ya Va El Bueno, No Hace Falta Tocar Nada. Si Quieres Medir Tu PC,
`M8AX-NerdMiner-PC.exe --benchmark` Y Sales De Dudas. Y Con `--selftest`
Compruebas Que Todo Está Bien.

## Lo Que No Es Igual Que La Placa, Dicho Claro

- La Letra Es La De Windows, Parecida A La Mía Pero No La Misma Fuente.
- Lo Que En La Placa Sale Del ESP32 Y En El PC No Existe, No Me Lo
  Invento: Sale Como Tiene Que Salir O No Sale.
- No Hay LEDs Físicos Ni Pantalla Táctil, Hay LEDs Virtuales Y Ratón.
- La Pantalla QR Lleva Mi Dirección De Donación, La De Mi Código. En El
  Config No Va Ninguna Dirección, Que Eso Ya Lo Decidí.

## Estructura

```
build64.bat                     Compilar 64 Bits Con Doble Clic
build32.bat                     Compilar 32 Bits Con Doble Clic
LICENSE                         Licencia MIT
src/                            Todo El Código, Comentado Como Lo Escribo Yo
tools/                          Mis Herramientas Para Las Imágenes Y El Icono
```

Esto Lo He Hecho Yo, Marcos, M8AX. Si Te Sirve, A Minar, Y Si Minas Un
Bloque Ya Sabes: Sin Pasta, Sin Gloria.

By M8AX

## Créditos Y Licencia

Esto Viene Del NerdMiner_v2 De BitMaker, Con Trabajo Anterior De Valerio
Vaccaro, Y Mi Versión De PC La He Hecho Yo, Marcos, M8AX. La Licencia Es
MIT, Está En El Fichero LICENSE, Y Hay Que Mantener El Aviso De Copyright
Y El Texto De La Licencia Al Repartirlo.
