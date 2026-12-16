# PSP build of the port, kept apart from upstream: port/CMakeLists.txt is
# included unchanged and only its game targets (mvc2_game, mvc2_game_data)
# are used; the glue, host core and EBOOT are built here.
#   EMSDK=$PWD/private/toolchains/emsdk-brew cmake -S port/psp -B build/port-psp -G Ninja \
#         -DCMAKE_TOOLCHAIN_FILE=$PWD/port/cmake/psp-clang.cmake
#   EMSDK=$PWD/private/toolchains/emsdk-brew ninja -C build/port-psp mvc2_eboot
# See port/docs/PSP.md.
cmake_minimum_required(VERSION 3.20)
project(mvc2_psp C)
if(NOT MVC2_PSP)
  message(FATAL_ERROR "use -DCMAKE_TOOLCHAIN_FILE=port/cmake/psp-clang.cmake")
endif()
get_filename_component(MVC2_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(MVC2_APP OFF CACHE BOOL "the SDL2/GL app is not built for the PSP" FORCE)
add_subdirectory("${MVC2_ROOT}/port" upstream EXCLUDE_FROM_ALL)
# hsrc chA_a.c (src/, func_0016D4B0, the ending's legal text) stores floats through one
# extern array and copies them through the next (adjacent at link time);
# optimised, clang hoists the copy above the stores, since distinct globals
# cannot overlap for it, and glyphs get the previous glyph's UV rows (P34).
set_source_files_properties("${CMAKE_BINARY_DIR}/hsrc/src/chA_a.c" DIRECTORY "${MVC2_ROOT}/port"
  PROPERTIES COMPILE_OPTIONS "-O0")
find_package(Python3 REQUIRED COMPONENTS Interpreter)
# long object lists (psp-ar takes @file)
set(CMAKE_NINJA_FORCE_RESPONSE_FILE ON)
set(PSP_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(PSP_INC "${PSPDEV}/psp/include" "${PSPDEV}/psp/sdk/include")
# ---- glue: gen_link_glue.py through a wrapper that knows the PSP libs ------
set(GLUE "${CMAKE_BINARY_DIR}/psp_glue")
set(GLUE_SRCS "${GLUE}/mvc2_glue_data.c" "${GLUE}/mvc2_glue_stubs.c" "${GLUE}/mvc2_glue_table.c")
file(GLOB STUB_SRCS "${MVC2_ROOT}/port/stubs/*.c")
list(FILTER STUB_SRCS EXCLUDE REGEX "host_main\\.c$")   # POSIX runner; PSP: psp_main.c
get_filename_component(_llvm_bin "${CMAKE_C_COMPILER}" DIRECTORY)
add_custom_command(
  OUTPUT ${GLUE_SRCS} "${GLUE}/link_extra.rsp" "${GLUE}/stubs.csv" "${GLUE}/link_glue.csv"
         "${GLUE}/mvc2_host_protos.h"
  COMMAND ${CMAKE_COMMAND} -E env "PSPDEV=${PSPDEV}" "PATH=${_llvm_bin}:$ENV{PATH}"
          ${Python3_EXECUTABLE} "${PSP_DIR}/tools/psp_glue.py" glue
          --out "${GLUE}" --target i386 --sigs "${CMAKE_BINARY_DIR}/host_sigs.json"
          "$<TARGET_FILE:mvc2_game>"
  DEPENDS mvc2_game "${PSP_DIR}/tools/psp_glue.py" "${MVC2_ROOT}/port/tools/gen_link_glue.py"
          "${MVC2_ROOT}/port/tools/link_catalog.py" ${STUB_SRCS} "${MVC2_ROOT}/port/host/host_impl.csv"
  WORKING_DIRECTORY "${MVC2_ROOT}"
  COMMENT "psp_glue.py: BSS/data/stub glue for the PSP link")
# ---- host core (as upstream's mvc2_host_core, with the PSP libc headers) ---
file(GLOB HOST_CORE_SRCS CONFIGURE_DEPENDS "${MVC2_ROOT}/port/host/*.c")
# state_dump.c (P77) and fe_mesh.c (P96) are built from patched copies (port/psp/patches)
set(PATCHED "${CMAKE_BINARY_DIR}/patched")
list(FILTER HOST_CORE_SRCS EXCLUDE REGEX "/port/host/state_dump\\.c$")
add_custom_command(OUTPUT "${PATCHED}/port/host/state_dump.c" "${PATCHED}/port/tools/oracle/dump_format.h"
         "${PATCHED}/port/host/fe/fe_mesh.c"
  COMMAND ${CMAKE_COMMAND} -DROOT=${MVC2_ROOT} -DOUT=${PATCHED} -P "${PSP_DIR}/patches/apply_upstream_patches.cmake"
  DEPENDS "${PSP_DIR}/patches/apply_upstream_patches.cmake" "${MVC2_ROOT}/port/host/state_dump.c"
          "${MVC2_ROOT}/port/tools/oracle/dump_format.h" "${MVC2_ROOT}/port/host/fe/fe_mesh.c"
  COMMENT "PSP patches to upstream copies (port/psp/patches)")
list(APPEND HOST_CORE_SRCS "${PATCHED}/port/host/state_dump.c")
set(PLATFORM_CORE_SRCS "${MVC2_ROOT}/port/platform/fs.c" "${MVC2_ROOT}/port/platform/pad.c"
  "${MVC2_ROOT}/port/audio/tsd_client.c")
add_library(psp_host_core OBJECT ${HOST_CORE_SRCS} ${PLATFORM_CORE_SRCS})
target_include_directories(psp_host_core PRIVATE "${MVC2_ROOT}/port/stubs" "${MVC2_ROOT}/port/host"
  "${MVC2_ROOT}/port/platform" "${GLUE}")
target_include_directories(psp_host_core SYSTEM PRIVATE ${PSP_INC})
target_compile_options(psp_host_core PRIVATE -fno-common -Wall -Wno-unused-function)
# P122: game and host-core float arithmetic at run time, in the FPU's rounding
# mode (FCSR: toward zero, as the EE), never folded to nearest by the
# optimiser (cmake/psp-fp-cc.pl; the other ports: port/cmake/ps2fp-cc.pl).
option(MVC2_PSP_STRICT_FP "game float ops at run time (P122)" ON)
if(MVC2_PSP_STRICT_FP)
  set_target_properties(mvc2_game_code psp_host_core PROPERTIES
    C_COMPILER_LAUNCHER "${PSP_DIR}/cmake/psp-fp-cc.pl")
endif()
set_source_files_properties(${HOST_CORE_SRCS} PROPERTIES OBJECT_DEPENDS "${GLUE}/mvc2_host_protos.h")
# ---- psp-gcc (EABI32) objects: module entry, sceGu shims; the rest is o32 --
# XMB art (ICON0 + PIC1) from the user's ISO, dev builds only; the ELF never
# holds ISO art (the savedata icon is read from the EBOOT's ICON0 at runtime).
set(MVC2_ISO "${MVC2_ROOT}/Marvel vs. Capcom 2 - New Age of Heroes (USA).iso" CACHE FILEPATH "Retail ISO for XMB art")
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/psp_icon0.h"
  COMMAND python3 "${PSP_DIR}/tools/make_icon0.py" "${CMAKE_BINARY_DIR}/psp_icon0.h"
  DEPENDS "${PSP_DIR}/tools/make_icon0.py")
option(MVC2_RELEASE "release base EBOOT: never read MVC2_ISO (no XMB art, no game data)" OFF)
if(NOT MVC2_RELEASE AND EXISTS "${MVC2_ISO}")
  add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/xmb/ICON0.PNG" "${CMAKE_BINARY_DIR}/xmb/PIC1.PNG"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/xmb"
    COMMAND python3 "${PSP_DIR}/tools/xmb_art.py" "${MVC2_ISO}" "${CMAKE_BINARY_DIR}/xmb"
    DEPENDS "${PSP_DIR}/tools/xmb_art.py" "${MVC2_ISO}" VERBATIM)
  set(PBP_ICON0 xmb/ICON0.PNG)
  set(PBP_PIC1 xmb/PIC1.PNG)
  set(PBP_ART "${CMAKE_BINARY_DIR}/xmb/ICON0.PNG" "${CMAKE_BINARY_DIR}/xmb/PIC1.PNG")
else()
  message(STATUS "EBOOT without XMB art (MVC2_RELEASE or no MVC2_ISO)")
  set(PBP_ICON0 NULL)
  set(PBP_PIC1 NULL)
  set(PBP_ART "")
endif()
set(PSP_EABI_OBJS "")
foreach(f psp_entry psp_gu_shim psp_audio_hw psp_disc_io psp_save)
  set(_o "${CMAKE_BINARY_DIR}/${f}.o")
  add_custom_command(OUTPUT ${_o}
    COMMAND ${PSPDEV}/bin/psp-gcc -O2 -G0 -Wall -I${PSPDEV}/psp/sdk/include -D_PSP_FW_VERSION=600
            -I${CMAKE_BINARY_DIR} -c "${PSP_DIR}/host/${f}.c" -o ${_o}
    DEPENDS "${PSP_DIR}/host/${f}.c" "${PSP_DIR}/host/psp_entry.h" "${PSP_DIR}/host/psp_gu_shim.h" "${PSP_DIR}/host/psp_audio_hw.h" "${PSP_DIR}/host/psp_disc_io.h"
            "${PSP_DIR}/host/psp_save.h" "${CMAKE_BINARY_DIR}/psp_icon0.h")
  list(APPEND PSP_EABI_OBJS ${_o})
endforeach()
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/psp_vfpu.o"   # P88: VFPU kernels (clang cannot assemble VFPU)
  COMMAND ${PSPDEV}/bin/psp-gcc -c "${PSP_DIR}/host/psp_vfpu.S" -o "${CMAKE_BINARY_DIR}/psp_vfpu.o"
  DEPENDS "${PSP_DIR}/host/psp_vfpu.S")
list(APPEND PSP_EABI_OBJS "${CMAKE_BINARY_DIR}/psp_vfpu.o")
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/psp_me_stub.o"   # P114 spike: ME reset stub
  COMMAND ${PSPDEV}/bin/psp-gcc -c "${PSP_DIR}/host/psp_me_stub.S" -o "${CMAKE_BINARY_DIR}/psp_me_stub.o"
  DEPENDS "${PSP_DIR}/host/psp_me_stub.S")
list(APPEND PSP_EABI_OBJS "${CMAKE_BINARY_DIR}/psp_me_stub.o")
# The ~16k EE data units go in through an archive (their paths overflow the
# command line collect2 builds), whole: every unit is kept, as upstream links
# them all; --sort-section=name puts them in EE order regardless.
add_library(psp_game_data STATIC $<TARGET_OBJECTS:mvc2_game_data>)
set_target_properties(psp_game_data PROPERTIES LINKER_LANGUAGE C)
# Audio (P31): port/audio's mixer unchanged, audio_psp.c in place of the SDL
# audio.c, out through sceAudio (psp_audio_hw.c).
set(PSP_AUDIO_SRCS "${MVC2_ROOT}/port/audio/audio_psp.c" "${MVC2_ROOT}/port/audio/adx.c"
  "${MVC2_ROOT}/port/audio/dcse.c" "${MVC2_ROOT}/port/audio/hdbank.c" "${MVC2_ROOT}/port/audio/resample.c"
  "${MVC2_ROOT}/port/audio/synth.c" "${MVC2_ROOT}/port/audio/tsd.c" "${MVC2_ROOT}/port/audio/vag.c"
  "${MVC2_ROOT}/port/audio/mix_psp.c" "${MVC2_ROOT}/port/audio/vag_psp.c" "${PSP_DIR}/host/psp_audio.c")
# Renderer: r_gu.c (sceGu) behind upstream's frontend binding fe_render.c,
# which is compiled unchanged; decode.c (TIM2) is GL-free.
set(PSP_RENDER_SRCS "${MVC2_ROOT}/port/render/r_gu.c" "${MVC2_ROOT}/port/render/decode.c"
  "${MVC2_ROOT}/port/render/r_gu_char.c" "${MVC2_ROOT}/port/render/r_gu_mesh.c" "${MVC2_ROOT}/port/render/r_gu_me.c" "${MVC2_ROOT}/port/host/fe/fe_render.c" "${MVC2_ROOT}/port/host/fe/fe_char.c"
  "${PATCHED}/port/host/fe/fe_mesh.c")
set_source_files_properties("${MVC2_ROOT}/port/host/fe/fe_render.c" "${MVC2_ROOT}/port/host/fe/fe_char.c" "${PATCHED}/port/host/fe/fe_mesh.c" PROPERTIES OBJECT_DEPENDS "${GLUE}/mvc2_host_protos.h")
# P104: r_gu_me.c also runs on the Media Engine: no libc calls, no jump tables
set_source_files_properties("${MVC2_ROOT}/port/render/r_gu_me.c" PROPERTIES COMPILE_OPTIONS "-ffreestanding;-fno-builtin;-fno-jump-tables")
# the patched fe_mesh.c's relative includes ("../host.h") resolve from upstream's fe/
set_property(SOURCE "${PATCHED}/port/host/fe/fe_mesh.c" APPEND PROPERTY INCLUDE_DIRECTORIES "${MVC2_ROOT}/port/host/fe")
add_executable(mvc2_psp ${STUB_SRCS} ${GLUE_SRCS} ${PSP_EABI_OBJS} ${PSP_RENDER_SRCS} ${PSP_AUDIO_SRCS}
  "${PSP_DIR}/host/psp_main.c" "${PSP_DIR}/host/libc_o32.c" "${PSP_DIR}/host/psp_fpu.c"
  "${PSP_DIR}/host/psp_prof.c" "${PSP_DIR}/host/psp_fe_sync.c" "${PSP_DIR}/host/psp_packet.c" "${PSP_DIR}/host/psp_disc.c" "${PSP_DIR}/host/psp_script.c" "${PSP_DIR}/host/psp_ee_hwm.c" "${PSP_DIR}/host/psp_ee_heap.c" "${PSP_DIR}/host/psp_memprofile.c" "${PSP_DIR}/host/psp_ee_arena.c" "${PSP_DIR}/host/psp_saveui.c" "${PSP_DIR}/host/psp_1p.c" "${PSP_DIR}/host/psp_btncfg.c" "${PSP_DIR}/host/psp_wide.c" "${PSP_DIR}/host/psp_load.c" "${PSP_DIR}/host/psp_stage.c" "${PSP_DIR}/host/psp_savetext.c" "${PSP_DIR}/host/psp_credits.c" "${PSP_DIR}/host/psp_pose80.c" "${PSP_DIR}/host/psp_layers.c" "${PSP_DIR}/host/psp_reslist.c" "${PSP_DIR}/host/psp_mesh_state.c" "${PSP_DIR}/host/psp_prof_scene.c" "${PSP_DIR}/host/psp_node_draw.c" "${PSP_DIR}/host/psp_walk.c" "${PSP_DIR}/host/psp_libm.c" "${PSP_DIR}/host/psp_me.c" "${MVC2_ROOT}/port/platform/platform_psp.c"
  $<TARGET_OBJECTS:psp_host_core>)
target_include_directories(mvc2_psp PRIVATE "${MVC2_ROOT}/port/stubs" "${PSP_DIR}/host"
  "${MVC2_ROOT}/port/host" "${MVC2_ROOT}/port/platform" "${GLUE}")
target_include_directories(mvc2_psp SYSTEM PRIVATE ${PSP_INC})
target_compile_options(mvc2_psp PRIVATE -fno-common)
target_link_libraries(mvc2_psp PRIVATE "-Wl,--whole-archive" psp_game_data "-Wl,--no-whole-archive"
  mvc2_game pspkubridge pspgu pspdebug pspdisplay pspge pspctrl psprtc psppower pspaudio psputility pspdmac m)
# --sort-section=name: the .data.ee_<address> sections in EE order (R18).
# --wrap: o32 replacements and PSP-side hooks (port/psp/host).
target_link_options(mvc2_psp PRIVATE -no-pie "@${GLUE}/link_extra.rsp" -Wl,--sort-section=name
  -Wl,--wrap=fseeko -Wl,--wrap=fputs -Wl,--wrap=fputc -Wl,--wrap=ps2_float_set_nearest
  -Wl,--wrap=mvc2_frame -Wl,--wrap=func_0012F460 -Wl,--wrap=func_001E42A0
  -Wl,--wrap=func_003D6FF0 -Wl,--wrap=func_00170D30 -Wl,--wrap=func_003D7400
  -Wl,--wrap=func_003D7640 -Wl,--wrap=func_0012DD90 -Wl,--wrap=func_00170D70
  -Wl,--wrap=func_003ECD00 -Wl,--wrap=func_003F0500 -Wl,--wrap=fl_clay_draw


 -Wl,--wrap=fe_render_init -Wl,--wrap=func_003DF850 -Wl,--wrap=func_003DF0C0 -Wl,--wrap=func_00420BF0
  -Wl,--wrap=func_00412260 -Wl,--wrap=func_0041BB30 -Wl,--wrap=fe_sync_state
  -Wl,--wrap=func_003F0500__game -Wl,--wrap=func_003EA660 -Wl,--wrap=func_003EBA40
  -Wl,--wrap=fe_sync_handle -Wl,--wrap=func_00170170
  -Wl,--wrap=synth_render -Wl,--wrap=rs_stream_run -Wl,--wrap=hd_bank_load
  -Wl,--wrap=vag_decode -Wl,--wrap=vag_free -Wl,--wrap=dcse_apply
  -Wl,--wrap=func_001044E0 -Wl,--wrap=host_ee_heap_base -Wl,--wrap=host_ee_heap_top
  -Wl,--wrap=func_003F09C0 -Wl,--wrap=func_003F0C60 -Wl,--wrap=func_003DB9E0   # P75, P138: psp_ee_arena.c (peaks, quicker alloc)
  -Wl,--wrap=func_0041DF70 -Wl,--wrap=func_0041EE80
  -Wl,--wrap=func_00130040 -Wl,--wrap=func_0038B2E0 -Wl,--wrap=func_00128CA0 -Wl,--wrap=func_00149690 -Wl,--wrap=func_00149020 -Wl,--wrap=func_00149380 -Wl,--wrap=func_003D4C10 -Wl,--wrap=func_0012F6F0 -Wl,--wrap=func_004216F0 -Wl,--wrap=func_0038B8C0 -Wl,--wrap=func_003D4950 -Wl,--wrap=func_0016B440
  -Wl,--wrap=mkdir -Wl,--wrap=sceGeListUpdateStallAddr
  -Wl,--wrap=func_003DCDC0 -Wl,--wrap=func_003F55B0 -Wl,--wrap=func_003DCD40 -Wl,--wrap=func_00176230 -Wl,--wrap=func_003F15A0 -Wl,--wrap=func_00119098   # P138: psp_load.c
  -Wl,--wrap=func_001046D8 -Wl,--wrap=func_003DD030 -Wl,--wrap=func_0041BBB0 -Wl,--wrap=func_00331350 -Wl,--wrap=func_0033AD60 -Wl,--wrap=func_00330820 -Wl,--wrap=func_00330380 -Wl,--wrap=func_00341DF0   # P141: psp_stage.c
  -Wl,--wrap=func_00195B40 -Wl,--wrap=func_001817E0   # P123, P42: psp_pose80.c, psp_layers.c
  -Wl,--wrap=func_001538B0 -Wl,--wrap=func_001537D0 -Wl,--wrap=func_00152400 -Wl,--wrap=func_00143A60 -Wl,--wrap=func_003E0530   # P98: psp_node_draw.c, psp_packet.c
  -Wl,--wrap=func_00151A90   # P99: psp_walk.c
  -Wl,--wrap=sinf -Wl,--wrap=cosf -Wl,--wrap=__truncdfsf2   # P42: psp_libm.c (musl, as the browser port), psp_fpu.c
  # P91 scene-step timers (psp_prof_scene.c)
  -Wl,--wrap=func_0016D130 -Wl,--wrap=func_00153710 -Wl,--wrap=func_00153590 -Wl,--wrap=func_001536C0 -Wl,--wrap=func_00152AD0 -Wl,--wrap=func_001534D0 -Wl,--wrap=func_00153390 -Wl,--wrap=func_00153350 -Wl,--wrap=func_00153250 -Wl,--wrap=func_00153310 -Wl,--wrap=func_003ED1C0 -Wl,--wrap=func_00153A40 -Wl,--wrap=func_0016DF90 -Wl,--wrap=func_00123090 -Wl,--wrap=func_00151A20 -Wl,--wrap=func_001520E0 -Wl,--wrap=func_00122FE0 -Wl,--wrap=func_00123060 -Wl,--wrap=func_0016E080)
# P101: each function in its own section, and the hottest ones first in
# .text (16 KB I-cache): hot_order.ld is generated by tools/hot_order.py from
# the call counts of a -DMVC2_PSP_HOTPROF=ON build (psp_hot.c, PSP.md).
foreach(t mvc2_game_code psp_host_core mvc2_psp)
  target_compile_options(${t} PRIVATE -ffunction-sections)
endforeach()
option(MVC2_PSP_HOTPROF "count calls per function (hot.txt) for tools/hot_order.py" OFF)
if(MVC2_PSP_HOTPROF)
  foreach(t mvc2_game_code psp_host_core mvc2_psp)
    target_compile_options(${t} PRIVATE -finstrument-functions-after-inlining)
  endforeach()
  target_sources(mvc2_psp PRIVATE "${PSP_DIR}/host/psp_hot.c")
elseif(EXISTS "${PSP_DIR}/hot_order.ld")
  target_link_options(mvc2_psp PRIVATE "-Wl,--section-ordering-file=${PSP_DIR}/hot_order.ld")
  set_property(TARGET mvc2_psp APPEND PROPERTY LINK_DEPENDS "${PSP_DIR}/hot_order.ld")
endif()
# Debug: log entry to the functions listed in debug/psp_crumbs.S (hardware
# hang hunting): -DMVC2_PSP_CRUMBS=ON.
option(MVC2_PSP_CRUMBS "log entry to the functions in debug/psp_crumbs.S" OFF)
if(MVC2_PSP_CRUMBS)
  set(_crumbs_s "${PSP_DIR}/debug/psp_crumbs.S")
  set_source_files_properties("${_crumbs_s}" PROPERTIES LANGUAGE C COMPILE_OPTIONS "-xassembler-with-cpp")
  target_sources(mvc2_psp PRIVATE "${_crumbs_s}" "${PSP_DIR}/debug/psp_crumb.c")
  file(STRINGS "${_crumbs_s}" _crumb_lines REGEX "^    CRUMB ")
  foreach(l IN LISTS _crumb_lines)
    string(REGEX REPLACE "^    CRUMB ([A-Za-z0-9_]+).*" "\\1" _fn "${l}")
    target_link_options(mvc2_psp PRIVATE "-Wl,--wrap=${_fn}")
  endforeach()
endif()
# Diagnostic heap map (psp_heapmap.c): -DMVC2_PSP_HEAPMAP=ON, dumped with DRAWLOG.
option(MVC2_PSP_HEAPMAP "track malloc blocks for [heapmap] logs" OFF)
if(MVC2_PSP_HEAPMAP)
  target_sources(mvc2_psp PRIVATE "${PSP_DIR}/host/psp_heapmap.c")
  target_link_options(mvc2_psp PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc
    -Wl,--wrap=memalign -Wl,--wrap=free)
endif()
# Relocatable PRX (PSPSDK BUILD_PRX=1): custom firmware on 6.xx cannot place a
# static ELF at its fixed 0x08804000 (error 800200D9 on a PSP-2000 with ARK-4).
option(MVC2_PSP_PRX "link the game as a relocatable PRX (needed on hardware)" ON)
if(MVC2_PSP_PRX)
  target_link_options(mvc2_psp PRIVATE -specs=${PSPDEV}/psp/sdk/lib/prxspecs
    -Wl,-q,-T${PSPDEV}/psp/sdk/lib/linkfile.prx ${PSPDEV}/psp/sdk/lib/prxexports.o)
  set(PSP_MODULE_CMDS
    COMMAND ${PSPDEV}/bin/psp-fixup-imports -o mvc2_psp.elf mvc2_psp
    COMMAND ${PSPDEV}/bin/psp-prxgen mvc2_psp.elf mvc2_psp.prx)
  set(PSP_MODULE mvc2_psp.prx)
else()
  set(PSP_MODULE_CMDS
    COMMAND ${PSPDEV}/bin/psp-fixup-imports -o mvc2_psp.elf mvc2_psp
    COMMAND ${PSPDEV}/bin/psp-strip mvc2_psp.elf -o mvc2_psp.strip.elf)
  set(PSP_MODULE mvc2_psp.strip.elf)
endif()
# ---- EBOOT.PBP: fixup imports, PRX/strip, SFO (MEMSIZE=1: Slim memory), pack --
add_custom_command(OUTPUT "${CMAKE_BINARY_DIR}/EBOOT.PBP"
  ${PSP_MODULE_CMDS}
  COMMAND ${PSPDEV}/bin/mksfoex -d MEMSIZE=1 "MvC2 PSP" PARAM.SFO
  COMMAND ${PSPDEV}/bin/pack-pbp EBOOT.PBP PARAM.SFO ${PBP_ICON0} NULL NULL ${PBP_PIC1} NULL ${PSP_MODULE} NULL
  DEPENDS mvc2_psp ${PBP_ART} WORKING_DIRECTORY "${CMAKE_BINARY_DIR}")
add_custom_target(mvc2_eboot ALL DEPENDS "${CMAKE_BINARY_DIR}/EBOOT.PBP")
