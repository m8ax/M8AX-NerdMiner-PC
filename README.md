# M8AX NerdMiner PC

Soy Marcos, M8AX, y Este Es Mi Minero De La CYD Llevado Al PC Con Windows.
El Mismo Que Tengo En La Placa, Con Sus 50 Pantallas, Pero Minando A Lo Que
Dé Tu CPU Y En Pantalla Completa Gigante Si Quieres. Lo He Hecho Yo Entero,
Pantalla A Pantalla, Y Lo Que Sale En Cada Una Es Lo Que Sale En Mi
Original, En Su Sitio. Nada Inventado.

- Es Un `.exe` Normal Y Corriente, Sin Instalar Librerías Ni Nada Raro.
  Se Lo Pasas A Quien Sea Y Funciona, Solo Su `config.ini` Al Lado Con Su
  Wallet.
- Mina De Verdad Por Stratum. En Mi i5 Saca Unos 15-16 MH/s Sostenidos,
  Que Comparado Con El 1 MH/s De La CYD Es Otro Mundo. Al Arrancar Sube
  Más, Pero El Portátil Tiene Su Límite De Vatios Y Luego Se Asienta, Que
  A Los Demás Mineros Les Pasa Lo Mismo.
- Minimizado Mina Igual Que En Primer Plano, Y Con Prioridad 5 Como
  Prime95, Para Que Puedas Usar El PC Sin Que Se Arrastre. Si Usas El PC
  A Tope El Hashrate Baja En Esos Picos, Que El Minero Cede, Y En Cuanto
  Paras Se Recupera En 2 O 3 Segundos.
- Los Fondos Son Mis Imágenes Originales De La Placa, Las De Mis Arrays.
  Van Dentro Del `.exe`, Como En El Firmware.

## Qué Exe Uso, El De 32 O El De 64 Bits

En El ZIP Van Los Dos Ya Compilados, Con Las Mismas Funciones:

| Tu Windows             | Ejecuta Este                |
| ---------------------- | --------------------------- |
| 64 Bits, Lo Normal Hoy | `M8AX-NerdMiner-PC-x64.exe` |
| 32 Bits                | `M8AX-NerdMiner-PC-x32.exe` |

Si No Sabes Cuál Tienes, En Configuración, Sistema, Acerca De, Pone El Tipo
De Sistema. El De 32 Bits Vale Para PCs Viejos, Tipo Un Atom, Que Para Eso
Lo Hice También.

## Compilarlo Tú Mismo

Lo Más Fácil: Doble Clic En `build64.bat` Para 64 Bits O En
`build32.bat` Para 32 Bits, Y A Esperar. El Exe Queda Junto Al .bat, Ya
Renombrado A `M8AX-NerdMiner-PC-x64.exe` O `M8AX-NerdMiner-PC-x32.exe`,
Para No Confundirlos.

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
horario = 1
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

Los Hilos: Con `threads = 0` Deja 2 Hilos Libres Para Poder Usar El PC,
Con `threads = -1` Coge Todos Los Hilos Que Ve Windows, Y Un Número
Positivo Es Ese Número Exacto. Los Que Ve Windows Son Los Procesadores
Lógicos, En El Administrador De Tareas, Rendimiento, CPU, Que Con
Hyperthreading Son El Doble Que Los Núcleos Físicos. Mi i5 Tiene 4
Físicos Y 8 Lógicos, Así Que En Automático Mina Con 6.

El Horario: `horario = 1` Mina Todo El Tiempo, Día Y Noche, Que Es Como
Viene. `horario = 2` Mina Por El Día, De 8h A 20h, Y `horario = 3` Mina
De 20h A 8h Por La Noche. Fuera De Horario Para De Minar De Verdad Y La
CPU Queda Libre, Pero El Programa Sigue Vivo Con Sus Pantallas, Su Web Y
Su Telegram, Y Al Entrar En Horario Reanuda Solo. También Se Cambia
Desde El Menú De Arriba, Y Lo Que Pongas En El Menú Se Graba En El
Config, Para Que Al Reiniciar Siga Igual.

La Pool Que Pongo Por Defecto Es `solobtc.nmminer.com` En El Puerto 3333.
La Puedes Cambiar Por La Que Quieras En El Config.

Me Presento A La Pool Con Mi Nombre Original, El De La Barra, Como En Mi
Firmware. Si Una Pool No Lo Deja Entrar, Reintento Con El Nombre Corto,
Que Lo Primero Es Minar. Y Autorizo Como Wallet.Worker Para Que En La Pool
Se Vea Tu Nombre Y No Solo La Dirección Entera. Si La Pool No Quiere
Worker, Entro Solo Con La Wallet Y A Minar Igual.

La Dificultad La Pido Según Tu PC Desde El Principio, Según Los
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

| Tecla O Ratón                 | Qué Hace                                     |
| ----------------------------- | -------------------------------------------- |
| F11 O Alt+Enter               | Pantalla Completa Gigante, Esc Para Salir    |
| Flechas, Espacio, Clic, Rueda | Cambiar De Pantalla                          |
| A                             | Modo Auto, Cambia Solo Cada Minuto           |
| Inicio                        | Volver A La Pantalla Del Minero              |
| Ratón Y Teclado               | Notas, Calculadora, Simon, Conecta 4 Y Demás |

Al Pulsar La A Sale Un Cartelito En El Medio, Modo Auto On U Off, Que Si
No Sale Nada No Sabes Si Le Has Dado Bien. La Ventana Se Puede Estirar Y
Mantiene Su Proporción, Sin Deformarse, Y Al Minimizar Se Va Junto Al
Reloj Y Sigue Minando Igual Que En Primer Plano, Que Para Eso Está.

Arriba Hay Una Barra De Menú Como En Todos Los Programas: En «Opciones»
Pones El Horario, Minar Todo El Tiempo, Por El Día O Por La Noche, Y
Salir. Y A La Derecha Del Todo, «Donación PayPal» Y «M8AX YouTube», Que
Pinchar Es Más Fácil Que Escribir La Dirección Del QR. El Mismo Menú
Está En El Icono De La Bandeja, Junto Al Reloj.

Al Abrir, La Ventana Revolotea Dos Segundos Por La Pantalla Haciéndose
Pequeña Y Grande Y Pum, En El Centro. Y Al Cerrar Hace La Locura Al
Revés Y Se Cierra. Si Pinchas O Tocas Una Tecla Se Corta Y Queda
Centrada, Que No Quiero Secuestrarle El PC A Nadie. Cerrar Es Inmediato,
Sin Quedarse El Ratón Con El Reloj Ni Icono Fantasma En La Bandeja. Y
Solo Se Permite Una Instancia: Si Intentas Abrir Otro, ¿Qué Quieres,
Minar El Doble De Velocidad? No Se Puede.

## Las Imágenes, Mejoradas Lo Que Se Puede

Mis Fondos Son De 320x170, Que Es Lo Que Hay En La Placa. Al Ampliarlos
Los Preparo En Grande Una Sola Vez, Sin Bandas De Color Y Sin Bloques,
Para Que En Una Pantalla Grande Se Vean Limpios. Pero Lo Digo Claro:
Si El Detalle No Está En Mi Imagen Original, Ampliando No Aparece. No
Invento Dibujo Nuevo, Amplío El Mío Y Ya Está.

## Las 50 Pantallas

Están Todas, Las Mías De Siempre: El Minero, El Precio, El Reloj, La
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
AVX2, Si No SSE2, Que Ese Vale Hasta Para El Atom, Y Si No El Normal. Los
Motores Van Entrelazados, Varios Hashes A La Vez Para No Perder Tiempo
Esperando, Y Cada Hilo Va Fijo A Su Núcleo Físico Primero, Como Hacen
Los Mineros Buenos, Sea Un i9, Un i5 O Un Pentium 4. En Auto Ya Va El
Bueno, No Hace Falta Tocar Nada. Si Quieres Medir Tu PC,
`M8AX-NerdMiner-PC-x64.exe --benchmark` Y Sales De Dudas, Que Ahí Ves
Qué Motor Te Da Más Y Lo Puedes Poner A Mano En El Config. Y Con
`--selftest` Compruebas Que Todo Está Bien.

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
src/                            Todo Mi Código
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