cmake_minimum_required(VERSION 3.16)
if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  if(NOT DEFINED ENV{VITASDK})
    message(FATAL_ERROR "Define VITASDK, por ejemplo ~/.local/opt/vitasdk")
  endif()
  set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "")
endif()
project(YouVita C CXX)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O2 -Wall -Wno-psabi -Wno-unused-function -fno-strict-aliasing")

# Del motor se usa todo menos la interfaz, la cuenta de Google y el actualizador de VivoTube.
file(GLOB MOTOR motor/src/core/*.cpp motor/src/vita/*.cpp)
list(FILTER MOTOR EXCLUDE REGEX "(google|update|updater|zip)\\.cpp$")
file(GLOB APP src/*.cpp)
set(QUICKJS motor/third_party/quickjs)
set_source_files_properties(${QUICKJS}/quickjs-amalgam.c PROPERTIES COMPILE_FLAGS "-O2 -w -std=gnu11 -D_GNU_SOURCE")
add_executable(youvita ${APP} ${MOTOR} motor/src/ui/gfx.cpp ${QUICKJS}/quickjs-amalgam.c)
target_include_directories(youvita PRIVATE src motor/src motor/src/core motor/third_party/rapidjson ${QUICKJS}
  $ENV{VITASDK}/arm-vita-eabi/include/freetype2 $ENV{VITASDK}/arm-vita-eabi/include/harfbuzz
  $ENV{VITASDK}/arm-vita-eabi/include/fribidi)
target_compile_definitions(youvita PRIVATE VT_VITA=1 FRIBIDI_LIB_STATIC)
# Solo donde se usa: si no, cada versión nueva recompilaría QuickJS, que tarda más de un minuto.
set_property(SOURCE src/main.cpp APPEND PROPERTY COMPILE_DEFINITIONS YV_VERSION="1.0.3")

# vita-elf-create necesita unos 3,5 KB libres tras el código. Si falla con "Cannot allocate ... segment 1
# overlaps", cambia este relleno (0 o 4096): mueve el final del código a otro bloque.
set(YV_RELLENO 4096 CACHE STRING "Bytes de relleno")
target_compile_definitions(youvita PRIVATE YV_RELLENO=${YV_RELLENO})

target_link_libraries(youvita
  vita2d
  jpeg
  harfbuzz
  fribidi
  freetype
  png16
  curl
  mbedtls
  mbedx509
  mbedcrypto
  zstd
  z
  bz2
  SceGxm_stub
  SceDisplay_stub
  SceCtrl_stub
  SceTouch_stub
  SceAudio_stub
  SceAudiodec_stub
  SceVideodec_stub
  SceCodecEngine_stub
  SceSysmodule_stub
  SceNet_stub
  SceNetCtl_stub
  SceAppUtil_stub
  SceAppMgr_stub
  SceCommonDialog_stub
  SceIme_stub
  ScePgf_stub
  ScePower_stub
  SceRtc_stub
  SceSysmem_stub
  SceKernelThreadMgr_stub
  SceKernelModulemgr_stub
  SceIofilemgr_stub
  SceProcessmgr_stub
  SceLibKernel_stub
  # Whole archive: libstdc++ only treats the program as threaded (and only makes std::mutex lock)
  # when pthread_cancel and pthread_cond_* are linked, and nothing references them strongly.
  -Wl,--whole-archive pthread -Wl,--no-whole-archive
  SceKernelThreadMgr_stub
  SceLibKernel_stub
  SceProcessmgr_stub
  stdc++
  m
  c
  gcc
)

file(GLOB NOTO_FONTS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}/motor motor/assets/fonts/noto/*)
set(NOTO_FILES "")
foreach(f ${NOTO_FONTS})
  list(APPEND NOTO_FILES FILE motor/${f} ${f})
endforeach()

vita_create_self(eboot.bin youvita UNSAFE)
vita_create_vpk(youvita.vpk YOUV00001 eboot.bin VERSION 01.03 NAME YouVita
  FILE sce_sys/icon0.png sce_sys/icon0.png
  FILE sce_sys/livearea/contents/bg0.png sce_sys/livearea/contents/bg0.png
  FILE sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
  FILE sce_sys/livearea/contents/seguir_es.png sce_sys/livearea/contents/seguir_es.png
  FILE sce_sys/livearea/contents/seguir_en.png sce_sys/livearea/contents/seguir_en.png
  FILE sce_sys/livearea/contents/seguir_pt.png sce_sys/livearea/contents/seguir_pt.png
  FILE sce_sys/livearea/contents/suscrip_es.png sce_sys/livearea/contents/suscrip_es.png
  FILE sce_sys/livearea/contents/suscrip_en.png sce_sys/livearea/contents/suscrip_en.png
  FILE sce_sys/livearea/contents/suscrip_pt.png sce_sys/livearea/contents/suscrip_pt.png
  FILE sce_sys/livearea/contents/buscar_es.png sce_sys/livearea/contents/buscar_es.png
  FILE sce_sys/livearea/contents/buscar_en.png sce_sys/livearea/contents/buscar_en.png
  FILE sce_sys/livearea/contents/buscar_pt.png sce_sys/livearea/contents/buscar_pt.png
  FILE sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml
  FILE assets/ondas.bin assets/ondas.bin
  FILE assets/iconos.png assets/iconos.png
  FILE assets/licencias.txt assets/licencias.txt
  FILE assets/sonidos/mover.wav assets/sonidos/mover.wav
  FILE assets/sonidos/tecla.wav assets/sonidos/tecla.wav
  FILE assets/sonidos/aceptar.wav assets/sonidos/aceptar.wav
  FILE assets/sonidos/volver.wav assets/sonidos/volver.wav
  FILE assets/sonidos/negar.wav assets/sonidos/negar.wav
  FILE motor/assets/cacert.pem assets/cacert.pem
  FILE motor/assets/clients.json assets/clients.json
  FILE motor/assets/fonts/Roboto-Regular.ttf assets/fonts/Roboto-Regular.ttf
  FILE motor/assets/fonts/Roboto-Medium.ttf assets/fonts/Roboto-Medium.ttf
  FILE motor/assets/fonts/Roboto-Bold.ttf assets/fonts/Roboto-Bold.ttf
  FILE motor/assets/fonts/LICENSE-Roboto.txt assets/fonts/LICENSE-Roboto.txt
  FILE motor/assets/emoji/emoji.pak assets/emoji/emoji.pak
  FILE motor/assets/emoji/LICENSE-Twemoji.txt assets/emoji/LICENSE-Twemoji.txt
  ${NOTO_FILES})
