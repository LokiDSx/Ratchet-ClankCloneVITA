cmake_minimum_required(VERSION 3.20)
project(ratchet_clone_vita CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# PS Vita only: the game core is the shared C++ port of Clone Home, the platform
# layer lives in src_vita/ (vita2d presentation, SceCtrl input, SDL2_mixer audio,
# stdio on ux0:data).
if(NOT VITA)
  message(FATAL_ERROR "Build this for the PS Vita, with -DCMAKE_TOOLCHAIN_FILE=${VITASDK}/share/vita.toolchain.cmake")
endif()

include("${VITASDK}/share/vita.cmake")

# vitasdk ships SDL2 .pc files, but arm-vita-eabi-pkg-config is a shell script
# that CMake cannot run on Windows, so the same flags are set directly here.
set(VITA_PREFIX "${VITASDK}/arm-vita-eabi")
set(SDL2_INCLUDE_DIRS "${VITA_PREFIX}/include" "${VITA_PREFIX}/include/SDL2")

file(GLOB GEN_SRC CONFIGURE_DEPENDS src/gen/*.cpp)

add_executable(ratchet_clone_vita
  src/assets.cpp
  src/gfx.cpp
  src/engine.cpp
  src/jrt.cpp
  src_vita/main.cpp
  src_vita/platform_vita.cpp
  src_vita/display_vita.cpp
  src_vita/input_vita.cpp
  third_party/stb/stb_image_impl.cpp
  third_party/puff/puff.c
  ${GEN_SRC}
)

target_include_directories(ratchet_clone_vita PRIVATE
  src
  src_vita
  third_party/stb
  third_party/puff
  ${SDL2_INCLUDE_DIRS}
)
target_compile_options(ratchet_clone_vita PRIVATE -O2 -Wall -Wno-unused-variable -Wno-unused-but-set-variable)
target_link_libraries(ratchet_clone_vita PRIVATE
  vita2d
  SDL2_mixer
  SDL2
  SceGxm_stub SceDisplay_stub SceCtrl_stub SceAppMgr_stub SceAppUtil_stub
  SceAudio_stub SceAudioIn_stub SceSysmodule_stub SceIofilemgr_stub
  SceCommonDialog_stub SceTouch_stub SceHid_stub SceMotion_stub
  ScePower_stub SceProcessmgr_stub SceKernelThreadMgr_stub m
)

set(VITA_TITLE_ID "RACH00001")
set(VITA_APP_NAME "Ratchet and Clank - Clone Home")
vita_create_self(ratchet_clone_vita_self ratchet_clone_vita UNCOMPRESSED)
vita_create_vpk(ratchet_clone_vita.vpk ${VITA_TITLE_ID} ratchet_clone_vita_self
  VERSION 01.00
  NAME ${VITA_APP_NAME}
  FILE ${CMAKE_CURRENT_SOURCE_DIR}/src_vita/sce_sys/icon0.png sce_sys/icon0.png
       ${CMAKE_CURRENT_SOURCE_DIR}/src_vita/sce_sys/pic0.png sce_sys/pic0.png
)
