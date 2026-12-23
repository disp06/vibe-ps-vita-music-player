cmake_minimum_required(VERSION 3.16)

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  if(DEFINED ENV{VITASDK})
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain file")
  else()
    message(FATAL_ERROR "Please define VITASDK to point to your SDK path!")
  endif()
endif()

project(vibe C)
include("${VITASDK}/share/vita.cmake" REQUIRED)

set(VITA_APP_NAME "Vibe")
set(VITA_TITLEID  "VIBE00001")
if(NOT DEFINED VIBE_VERSION)
  set(VIBE_VERSION "01.57")
endif()
set(VITA_VERSION "${VIBE_VERSION}")
# ATTRIBUTE: 0x8000 no communication zone, 0x8 keep running when deactivated
# (background audio), 0x80000 no system suspend (power button blanks instead)
set(VITA_MKSFOEX_FLAGS "${VITA_MKSFOEX_FLAGS} -d PARENTAL_LEVEL=1 -d ATTRIBUTE=0x88008")

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Os -ffunction-sections -fdata-sections -ffast-math -Wall -Wno-unused-parameter -std=gnu11")

set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,--gc-sections")
add_executable(vibe
  src/es.c src/main_vita.c src/app.c src/panel.c src/saver.c src/ui.c src/font.c src/shape.c src/i18n.c src/gfx_common.c src/gfx_vita.c
  src/skin_metro.c src/skin_retro.c src/skin_minimal.c
  src/player.c src/decoder.c src/dec_mp3.c src/dec_ogg.c src/dec_flac.c src/dec_wav.c
  src/cue.c src/playlists.c src/display_state.c src/stats.c
  src/dsp.c src/kbd.c
  src/sys_vita.c src/config.c src/browser.c)

# Older VitaSDK images do not expose the optional product revision query.
# Keep the model family and other engineering readouts on those builds.
file(STRINGS "${VITASDK}/arm-vita-eabi/include/psp2/vshbridge.h" VIBE_PSCODE
     REGEX "_vshSblAimgrGetPscode[(]")
if(VIBE_PSCODE)
  target_link_libraries(vibe SceVshBridge_stub_weak)
else()
  target_compile_definitions(vibe PRIVATE VIBE_NO_PSCODE)
endif()

target_link_libraries(vibe
  vita2d png jpeg z bz2 mpg123 vorbisfile vorbis ogg FLAC curl mbedtls mbedx509 mbedcrypto z zstd pthread m SceNet_stub SceNetCtl_stub
  SceSysmem_stub SceAVConfig_stub SceRegistryMgr_stub SceDisplay_stub SceGxm_stub SceCtrl_stub SceTouch_stub SceAudio_stub ScePower_stub
  SceSysmodule_stub SceCommonDialog_stub SceAppUtil_stub SceAppMgr_stub SceRtc_stub
  SceShellSvc_stub SceKernelDmacMgr_stub SceIofilemgr_stub)

find_program(VIBE_PYTHON NAMES python3 python REQUIRED)
add_custom_command(TARGET vibe POST_BUILD
  COMMAND ${VIBE_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/tools/local_branches.py $<TARGET_FILE:vibe> VERBATIM)
vita_create_self(eboot.bin vibe UNSAFE STRIPPED)
vita_create_vpk(vibe.vpk ${VITA_TITLEID} eboot.bin
  VERSION ${VITA_VERSION}
  NAME ${VITA_APP_NAME}
  FILE assets/roots.pem assets/roots.pem
  FILE sce_sys/icon0.png sce_sys/icon0.png
  FILE sce_sys/livearea/contents/bg.png sce_sys/livearea/contents/bg.png
  FILE sce_sys/livearea/contents/startup.png sce_sys/livearea/contents/startup.png
  FILE sce_sys/livearea/contents/template.xml sce_sys/livearea/contents/template.xml
  FILE assets/fonts/OFL-OpenSans.txt assets/fonts/OFL-OpenSans.txt
  FILE assets/fonts/OFL-ShareTechMono.txt assets/fonts/OFL-ShareTechMono.txt
  FILE assets/fonts/OFL-NotoSans.txt assets/fonts/OFL-NotoSans.txt
  FILE assets/fonts/scripts.bin assets/fonts/scripts.bin)
