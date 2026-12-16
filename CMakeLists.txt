cmake_minimum_required(VERSION 3.16)
project(M8AXNerdMinerPC CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_executable(M8AX-NerdMiner-PC WIN32
  src/main.cpp
  src/miner.cpp
  src/netdata.cpp
  src/gfx.cpp
  src/images.cpp
  src/screens.cpp
  src/screens2.cpp
  src/screens_blk0.cpp
  src/screens_blk1.cpp
  src/screens_blk2.cpp
  src/screens_blk3.cpp
  src/screens_blk4.cpp
  src/selftest.cpp
  src/telegram.cpp
  src/sdcard.cpp
  src/webserver.cpp
  src/engines.cpp
  src/engines_avx2.cpp
  src/engines_shani.cpp
  src/assets/assets.rc
)

target_include_directories(M8AX-NerdMiner-PC PRIVATE src)

# M8AX - NOMINMAX Siempre: Sin Esto windows.h Define min/max Como Macros
# Y Pisa Std::min/std::max ( Error C2589 En MSVC, El Que Salio Al
# Compilar En VS Code ).
target_compile_definitions(M8AX-NerdMiner-PC PRIVATE NOMINMAX)

if(MSVC)
  # /O2 SOLO En Release Y RelWithDebInfo. En Debug, Visual Studio Mete
  # /RTC1 ( Comprobaciones En Ejecucion ) Y /O2 Con /RTC1 Es El Error
  # D8016 Que Impedia Compilar En Debug Desde VS Code. Debug Tiene Que
  # Compilar Tambien, No Vale Decir "Usa Release".
  # Nada De /Ob Ni /Oi A Mano: Van Dentro De /O2 Y En Debug Darian
  # El Mismo Choque. MinSizeRel Ya Trae Su /O1 De Serie.
  # En Release Ademas /GL Con /LTCG: Al Enlazar Ve Todos Mis Ficheros
  # Juntos Y Exprime Un Poco Mas El Bucle De Minar. /Gw Y /Gy Para Tirar
  # Lo Que No Uso. Solo En Release, Que En Debug Choca Con /RTC1 Como
  # /O2. Tarda Un Poco Mas En Enlazar Y Ya Esta.
  # Ojo Con /GL Y Mis Motores: Cada Uno Solo Se Llama Si CPUID Dice Que
  # La CPU Lo Tiene, Y Van Marcados Para Que No Se Metan En Codigo
  # Normal. Si No, Una Instruccion AVX2 Se Cuela Y Una CPU Vieja Se
  # Cae. Nada De /arch:AVX2 Para Todo, Que Mi exe Tiene Que Arrancar En
  # Cualquier PC Y Elegir Motor El Solo.
  # strcpy/fopen De Toda La Vida, Como En Mi Firmware: Fuera El Aviso
  # C4996, Que No Voy A Reescribir Medio Codigo Por Eso.
  target_compile_definitions(M8AX-NerdMiner-PC PRIVATE
    _CRT_SECURE_NO_WARNINGS)
  target_compile_options(M8AX-NerdMiner-PC PRIVATE
    $<$<CONFIG:Release>:/O2>
    $<$<CONFIG:Release>:/GL>
    $<$<CONFIG:Release>:/Gw>
    $<$<CONFIG:Release>:/Gy>
    $<$<CONFIG:RelWithDebInfo>:/O2>
    /W3 /utf-8)
  target_link_options(M8AX-NerdMiner-PC PRIVATE
    $<$<CONFIG:Release>:/LTCG>
    $<$<CONFIG:Release>:/OPT:REF>
    $<$<CONFIG:Release>:/OPT:ICF>)
  # Runtime Estatico, Que Mi .exe Tiene Que Correr Sin DLLs De Visual
  # C++. En Debug El De Depuracion ( /MTd ), Que Con /RTC1 Es El Que Va.
  set_property(TARGET M8AX-NerdMiner-PC PROPERTY
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  # Mis Ficheros AVX2 Y SHA-NI Necesitan /arch:AVX2 O MSVC No Los
  # Compila. Solo Esos Dos, Que Solo Se Llaman Si CPUID Dice Que La CPU
  # Puede. El Resto Del exe Vale Para Cualquier CPU. En x86 Tambien, Que
  # El Atom Usa Mi Motor SSE2 Y Estos Ni Se Ejecutan Si No Los Tiene.
  set_source_files_properties(src/engines_avx2.cpp src/engines_shani.cpp
    PROPERTIES COMPILE_OPTIONS "/arch:AVX2")
else()
  # M8AX - Esto Es Para Visual Studio Y Punto. Si Alguien Lo Compila
  # Con Otro Compilador, Que Se Apane El: Aqui Solo Lo Minimo Para Que
  # No Se Caiga, Sin Mantener Nada Mas.
  target_compile_options(M8AX-NerdMiner-PC PRIVATE -O3
    -Wno-unused-function -Wno-unused-const-variable
    -Wno-unused-but-set-variable -Wno-missing-field-initializers)
  target_link_options(M8AX-NerdMiner-PC PRIVATE -static)
endif()

target_link_libraries(M8AX-NerdMiner-PC PRIVATE
  ws2_32 winhttp gdi32 user32 kernel32 shell32) # Shell32: Bandeja
if(WIN32)
  # GetAdaptersAddresses (MAC Real Del Adaptador Para Telegram)
  target_link_libraries(M8AX-NerdMiner-PC PRIVATE iphlpapi)
endif()

# Mis Motores SHA-256, Cada Fichero Con Sus Instrucciones. Solo Se
# Llaman Si CPUID Dice Que La CPU Puede, Asi Mi .exe Arranca En
# Cualquier PC ( El Atom N270 De 32 Bits Tambien: Ese Usa SSE2 x4 ).
# Ojo: Cruzando A Mano Sin Toolchain File, CMAKE_SYSTEM_PROCESSOR Sale
# Vacio Y Los Flags SIMD No Se Aplicaban ( Error Al Compilar AVX2/SHA-NI
# Sin Su Target ). Vacio Tambien Cuenta Como x86 Aqui; En ARM El
# Procesador Viene Puesto ( ARM64 ) Y No Entra.
if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|i386|i686|x86" OR
   CMAKE_SYSTEM_PROCESSOR STREQUAL "")
  if(NOT MSVC)
    set_source_files_properties(src/engines.cpp PROPERTIES
      COMPILE_OPTIONS "-msse2")
    set_source_files_properties(src/engines_avx2.cpp PROPERTIES
      COMPILE_OPTIONS "-mavx2")
    set_source_files_properties(src/engines_shani.cpp PROPERTIES
      COMPILE_OPTIONS "-msha;-mssse3;-msse4.1")
  endif()
endif()