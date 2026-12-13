if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "Vita needs ARM32")
endif()
set(JPT_SEGMENTED_GUEST ON CACHE BOOL "" FORCE)
set(JPT_SMACKER_FFMPEG OFF CACHE BOOL "" FORCE)
set(JPT_LINUX_SDL_VIDEO ON CACHE BOOL "" FORCE)
set(JPT_LINUX_LAUNCHER OFF CACHE BOOL "" FORCE)
set(JPT_LIFT_IDS lift116)
add_compile_definitions(JPT_VITA_NATIVE=1)
add_compile_options(-fno-strict-aliasing -fsigned-char)
include_directories("${CMAKE_BINARY_DIR}/generated")

option(JPT_LINUX_LIFTED "compile and link the lifted guest (about a minute at -O0, several at -O2)" ON)
option(JPT_LINUX_SANITIZE "build the host and the suites with AddressSanitizer and UndefinedBehaviorSanitizer (the lifted guest stays plain)" OFF)
option(JPT_LINUX_SDL_VIDEO "build SDL3 with its video and joystick subsystems (the window and the gamepad)" ON)
option(JPT_LINUX_LAUNCHER "build the launcher (TRG Launcher over SDL3 and Dear ImGui) into the executable; needs JPT_LINUX_SDL_VIDEO" ON)
set(JPT_LINUX_GEN_OPT "-O1" CACHE STRING "optimisation of the lifted C")
set(PCRECOMP "${CMAKE_SOURCE_DIR}/external/pcrecomp" CACHE PATH "pcrecomp checkout (tools/fetch_pcrecomp.py)")

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")
set(JPT_REPO_ROOT "${CMAKE_SOURCE_DIR}")
include(JptLifts)
include(JptAudio)
if(NOT TARGET Threads::Threads)
  add_library(Threads::Threads INTERFACE IMPORTED)
  set_property(TARGET Threads::Threads PROPERTY INTERFACE_LINK_LIBRARIES pthread)
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(JPT_LINUX_WARNINGS -Wall -Wextra)
# No path of this machine in any artifact: debug info and __FILE__ name the source and build trees relatively.
set(JPT_LINUX_COMPAT -include ${CMAKE_SOURCE_DIR}/src/common/jpt_compat.h)
if(JPT_LINUX_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=undefined)
  add_link_options(-fsanitize=address,undefined)
endif()
add_compile_options(-ffile-prefix-map=${CMAKE_SOURCE_DIR}=. -ffile-prefix-map=${CMAKE_BINARY_DIR}=build)
if(FFMPEG_ROOT)
  add_compile_options(-ffile-prefix-map=${FFMPEG_ROOT}=ffmpeg)
endif()

# SDL3 from the pinned checkout, static: the window, the keyboard and mouse, the gamepad and the audio come from it and
# SDL chooses the window system and the audio driver itself.
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_RENDER ON CACHE BOOL "" FORCE)
set(SDL_GPU OFF CACHE BOOL "" FORCE)
set(SDL_CAMERA OFF CACHE BOOL "" FORCE)
set(SDL_HAPTIC OFF CACHE BOOL "" FORCE)
set(SDL_HIDAPI OFF CACHE BOOL "" FORCE)
set(SDL_POWER OFF CACHE BOOL "" FORCE)
set(SDL_SENSOR OFF CACHE BOOL "" FORCE)
set(SDL_DIALOG OFF CACHE BOOL "" FORCE)
set(SDL_TRAY OFF CACHE BOOL "" FORCE)
set(SDL_UNIX_CONSOLE_BUILD OFF CACHE BOOL "" FORCE)
set(SDL_VULKAN OFF CACHE BOOL "" FORCE)
set(SDL_OPENGL OFF CACHE BOOL "" FORCE)
set(SDL_OPENGLES OFF CACHE BOOL "" FORCE)
if(JPT_LINUX_SDL_VIDEO)
  set(SDL_VIDEO ON CACHE BOOL "" FORCE)
  set(SDL_JOYSTICK ON CACHE BOOL "" FORCE)
else()
  set(SDL_VIDEO OFF CACHE BOOL "" FORCE)
  set(SDL_JOYSTICK OFF CACHE BOOL "" FORCE)
endif()
add_subdirectory("${CMAKE_SOURCE_DIR}/external/SDL" "${CMAKE_BINARY_DIR}/SDL" EXCLUDE_FROM_ALL)

option(JPT_SEGMENTED_GUEST "Exercise the Vita guest memory backend in the existing Linux HLE" OFF)
if(JPT_SEGMENTED_GUEST)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(JPT_SEGMENTED_INCLUDE "${CMAKE_BINARY_DIR}/segmented-include")
  execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/vita-runtime/patch_header.py"
    "${PCRECOMP}/runtime/recomp32/recomp_types.h" "${JPT_SEGMENTED_INCLUDE}/recomp_types.h"
    COMMAND_ERROR_IS_FATAL ANY)
  include_directories(BEFORE "${JPT_SEGMENTED_INCLUDE}")
  add_compile_definitions(JPT_VITA_SEGMENTED=1)
  add_library(jpt_host64 STATIC vita-runtime/guest_memory_segmented.c vita-runtime/guest_ptr_segmented.c
    src/host64/guest_thunks.c vita-runtime/host_lock.c)
else()
  add_library(jpt_host64 STATIC
    src/host64/guest_memory.c src/host64/guest_ptr.c src/host64/guest_thunks.c src/host64/host_os_posix.c)
endif()
target_include_directories(jpt_host64 PUBLIC src/host64 ${PCRECOMP}/runtime/win32hle)
target_compile_options(jpt_host64 PRIVATE ${JPT_LINUX_WARNINGS})
if(JPT_SEGMENTED_GUEST)
  target_compile_options(jpt_host64 PRIVATE -Wno-error=misleading-indentation)
endif()
target_link_libraries(jpt_host64 PUBLIC Threads::Threads)

# The window icon, embedded so the executable needs no icon theme or AppImage integration (packaging/icons/app-icon-256.png).
set(JPT_APP_ICON_C ${CMAKE_BINARY_DIR}/generated/jpt_app_icon.c)
add_custom_command(OUTPUT ${JPT_APP_ICON_C}
  COMMAND ${CMAKE_COMMAND} -DINPUT=${CMAKE_SOURCE_DIR}/packaging/icons/app-icon-256.png -DOUTPUT=${JPT_APP_ICON_C}
          -DSYMBOL=jpt_app_icon_png -P ${CMAKE_SOURCE_DIR}/cmake/embed_binary.cmake
  DEPENDS ${CMAKE_SOURCE_DIR}/cmake/embed_binary.cmake ${CMAKE_SOURCE_DIR}/packaging/icons/app-icon-256.png
  COMMENT "embedding the window icon")
set_source_files_properties(${JPT_APP_ICON_C} PROPERTIES COMPILE_OPTIONS "-w")

add_library(jpt_common_linux STATIC
  src/common/jpt_hash.c src/common/jpt_game_version.c src/common/jpt_lift_meta.c src/common/jpt_string_table.c
  src/common/jpt_restored_audio.c src/common/jpt_cheats.c src/common/jpt_config.c src/common/jpt_display.c
  src/common/jpt_gamepad.c src/common/jpt_prompt_text.c src/common/jpt_l10n.c src/common/jpt_tr.c
  src/common/jpt_video_subtitles.c src/common/jpt_user_data.c src/common/jpt_port.c src/common/jpt_gpu.c src/common/jpt_monitors_sdl.c src/common/jpt_app_identity.c ${JPT_APP_ICON_C} src/common/jpt_fs_posix.c src/common/jpt_vpath.c
  src/common/jpt_custom_level.c src/common/jpt_endgame.c src/common/jpt_sky.c src/common/jpt_picture.c src/common/jpt_lit.c src/common/jpt_texhw.c src/common/jpt_szdd.c src/common/jpt_scene.c src/common/jpt_level_features.c src/common/jpt_level_compat.c src/common/jpt_content_exclusion.c src/common/jpt_alloc.c src/common/jpt_groff.c src/common/jpt_level_world.c src/common/jpt_save.c src/common/jpt_level_gate.c src/common/jpt_level_session.c src/common/jpt_launch_handoff.c
  src/common/jpt_reg_store.c src/common/jpt_sync.c src/common/jpt_renderer.c src/common/jpt_present_policy.c
  src/common/jpt_render_queue.c src/common/jpt_worker_pool.c src/common/jpt_blob_cache.c src/common/jpt_frame_pacer.c src/common/jpt_perf_policy.c)
target_include_directories(jpt_common_linux PUBLIC src/common)
target_sources(jpt_common_linux PRIVATE src/common/jpt_geometry_bridge.c src/common/jpt_guest_dep.c)
target_compile_options(jpt_common_linux PRIVATE ${JPT_LINUX_WARNINGS} ${JPT_LINUX_COMPAT})
target_link_libraries(jpt_common_linux PUBLIC SDL3::SDL3-static m)

# Native Vita software renderer: no Vulkan driver is available on the console.
add_library(jpt_vulkan_linux INTERFACE)
target_include_directories(jpt_vulkan_linux INTERFACE src/vulkan third_party/vulkan)
set(JPT_RECOMP_DEFINES RECOMP_LOCAL_REGS RECOMP_X87_RING RECOMP_X87_RING_DEPTH RECOMP_ICALL_SITE_RANGE)
set(AUDIO_DIR ${CMAKE_SOURCE_DIR}/src/host/audio)
set(JPT_AUDIO_CORE ${AUDIO_DIR}/audio_policy.c ${AUDIO_DIR}/audio_pacer.c ${AUDIO_DIR}/audio_mixer.c ${AUDIO_DIR}/audio_spatial.c
  ${AUDIO_DIR}/audio_sync.c ${AUDIO_DIR}/dsound_compat.c)
set(JPT_LINUX_FONT_C ${CMAKE_BINARY_DIR}/generated/lx_font_data.c)
add_custom_command(OUTPUT ${JPT_LINUX_FONT_C}
  COMMAND ${CMAKE_COMMAND} -DINPUT=${CMAKE_SOURCE_DIR}/external/imgui/misc/fonts/DroidSans.ttf -DOUTPUT=${JPT_LINUX_FONT_C}
          -DSYMBOL=lx_font_data -P ${CMAKE_SOURCE_DIR}/cmake/embed_binary.cmake
  DEPENDS ${CMAKE_SOURCE_DIR}/cmake/embed_binary.cmake ${CMAKE_SOURCE_DIR}/external/imgui/misc/fonts/DroidSans.ttf
  COMMENT "embedding the text face")
# The translated text and the restored audio, embedded as in the Windows build (assets/translations, assets/restored_audio).
function(jpt_embed_directory glob_expr list_file source_file symbol)
  file(GLOB inputs CONFIGURE_DEPENDS ${glob_expr})
  list(SORT inputs)
  file(CONFIGURE OUTPUT ${list_file} CONTENT "${inputs}")
  add_custom_command(OUTPUT ${source_file}
    COMMAND ${CMAKE_COMMAND} -DINPUT_LIST=${list_file} -DOUTPUT=${source_file} -DSYMBOL=${symbol}
            -P ${CMAKE_SOURCE_DIR}/cmake/embed_files_c.cmake
    DEPENDS ${list_file} ${inputs} ${CMAKE_SOURCE_DIR}/cmake/embed_files_c.cmake
    COMMENT "embedding ${symbol}")
endfunction()
set(JPT_LINUX_TRANSLATIONS_C ${CMAKE_BINARY_DIR}/generated/lx_translations.c)
set(JPT_LINUX_RESTORED_C ${CMAKE_BINARY_DIR}/generated/lx_restored_audio.c)
jpt_embed_directory("${CMAKE_SOURCE_DIR}/assets/translations/*.txt" ${CMAKE_BINARY_DIR}/generated/lx_translations.txt
                    ${JPT_LINUX_TRANSLATIONS_C} lx_translation_files)
jpt_embed_directory("${CMAKE_SOURCE_DIR}/assets/restored_audio/*" ${CMAKE_BINARY_DIR}/generated/lx_restored_audio.txt
                    ${JPT_LINUX_RESTORED_C} lx_restored_audio_files)
set(JPT_STREAM_SOURCES src/host/stream_pack.c src/host/stream_vfile.c src/host/tpa_merge.c src/linux/linux_assets.c
                       ${JPT_LINUX_TRANSLATIONS_C} ${JPT_LINUX_RESTORED_C})
# The host features written against guest_abi.h (src/host/guest_abi.h): the same sources the Windows host builds, over the Linux
# implementation of that interface (src/linux/linux_host.c, linux_overrides.c).
set(JPT_GUEST_FEATURE_SOURCES src/host/geometry_guest.c
  src/host/guest_features.c src/host/endgame.c src/host/ai_activities.c src/host/guest_regs.c src/host/host_code.c src/host/scene_options.c src/host/terrain_shadows.c src/host/ce_gameplay.c src/host/active_ai.c src/host/active_ai_policy.c src/host/ai_vocals.c src/host/scene_scripts.c src/host/sky_layers.c src/host/texhw_guest.c src/host/level_actions.c src/host/level_actions_world.c src/host/level_actions_policy.c src/host/level_session.c src/host/script_engine.c
  src/host/patch117.c src/host/patch117_objects.c src/host/patch117_physics.c src/host/patch117_player.c
  src/host/patch117_rules.c src/host/patch117_policy.c src/host/physics_fixes.c src/host/physics_watch.c
  src/host/physics_watch_policy.c src/host/terrain_quality.c src/host/engine_heaps.c src/host/level_abort.c src/host/missing_textures.c src/host/widescreen.c src/host/fov_policy.c
  src/host/perf_sections.c src/host/frame_metrics.c src/host/frame_pacing.c src/host/resource_workers.c src/host/override_registry.c src/host/cheats.c src/host/cheats_policy.c src/host/console_cheats.c src/host/console_cheats_policy.c src/host/skip_intro.c
  src/host/debug_menu.c src/host/debug_menu_policy.c src/host/objectives.c src/host/custom_level_guide.c
  src/host/objective_policy.c src/host/overlay.c src/host/overlay_policy.c
  src/host/overlay_text.c src/host/guest_ui_actions.c src/host/water_kernels.c
  src/linux/linux_host.c src/linux/linux_overrides.c src/linux/linux_engine.c src/linux/linux_features.c src/linux/linux_panel.c src/host/l10n.c)
# Dear ImGui and the host's panel code (src/host/debug_menu_panel.cpp, the one the Windows host draws with) over a CPU backend
# (src/host/imgui_software.cpp). C++17 without exceptions or RTTI; the C++ runtime is linked statically, so the executable needs no
# libstdc++ of the machine.
set(JPT_IMGUI_DIR ${CMAKE_SOURCE_DIR}/external/imgui)
add_library(jpt_imgui_linux STATIC ${JPT_IMGUI_DIR}/imgui.cpp ${JPT_IMGUI_DIR}/imgui_draw.cpp ${JPT_IMGUI_DIR}/imgui_tables.cpp
  ${JPT_IMGUI_DIR}/imgui_widgets.cpp)
target_include_directories(jpt_imgui_linux SYSTEM PUBLIC ${JPT_IMGUI_DIR})
set_target_properties(jpt_imgui_linux PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_compile_definitions(jpt_imgui_linux PRIVATE IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS)
target_compile_options(jpt_imgui_linux PRIVATE -w -fno-exceptions -fno-rtti)
add_library(jpt_panel_model_linux STATIC src/host/minimap.c src/host/minimap_terrain.c src/host/compass_policy.c src/host/debug_menu_layout.c)
target_include_directories(jpt_panel_model_linux PUBLIC src/host)
target_compile_options(jpt_panel_model_linux PRIVATE ${JPT_LINUX_WARNINGS} ${JPT_LINUX_COMPAT})
target_link_libraries(jpt_panel_model_linux PUBLIC jpt_common_linux)
add_library(jpt_panel_linux STATIC src/host/debug_menu_panel.cpp src/host/imgui_software.cpp)
target_include_directories(jpt_panel_linux PUBLIC src/host)
target_include_directories(jpt_panel_linux PRIVATE src/common)
set_target_properties(jpt_panel_linux PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_compile_options(jpt_panel_linux PRIVATE -Wall -Wextra -fno-exceptions -fno-rtti -include ${CMAKE_SOURCE_DIR}/src/common/jpt_compat.h)
target_link_libraries(jpt_panel_linux PUBLIC jpt_imgui_linux jpt_panel_model_linux)

add_library(jpt_linux_core STATIC ${JPT_STREAM_SOURCES} src/linux/linux_hle.c src/linux/linux_paths.c src/linux/linux_log.c vita-runtime/vita_crash.c src/linux/linux_shutdown.c src/linux/linux_guest_quit.c src/linux/linux_spine.c src/linux/linux_msvcrt.c src/linux/linux_modules.c src/linux/linux_msvcrt_io.c src/linux/linux_user32.c src/linux/linux_advapi32.c src/linux/linux_signatures.c src/linux/linux_processor.c src/linux/linux_window.c src/linux/linux_screen.c src/linux/linux_gdi32.c src/linux/linux_text.c src/linux/linux_stb_truetype.c ${JPT_LINUX_FONT_C} src/linux/linux_dsound.c src/linux/linux_smack.c src/linux/linux_video_subtitles.c src/linux/linux_mouse.c src/linux/linux_guest_ui.c src/linux/linux_overlay.c src/linux/linux_quick.c src/linux/linux_hostkeys.c src/linux/linux_settings.c src/host/guest_ui_model.c src/host/host_policy.c src/host/ce_policy.c src/host/window_title.c ${JPT_GUEST_FEATURE_SOURCES} ${JPT_AUDIO_CORE} ${AUDIO_DIR}/sdl_audio.c ${JPT_SMACKER_PORTABLE_SOURCES} src/linux/linux_ddraw.c src/linux/linux_d3d.c src/linux/linux_d3d_target.c src/linux/linux_d3d_guest.c vita-runtime/vita_software.c src/host/ce_effects.c src/host/ddraw/d3d_translate.c src/host/ddraw/target_sync.c src/linux/linux_lz32.c src/linux/linux_resource.c)
if(JPT_LINUX_SDL_VIDEO)
  target_sources(jpt_linux_core PRIVATE src/linux/linux_sdl_window.c src/linux/linux_gamepad.c src/host/pad_sdl.c src/host/gamepad_policy.c src/host/gamepad_ui.c src/host/gamepad_menu.c src/host/frontend_layout.c src/host/frontend_assets.c src/host/frontend_art.c src/host/frontend_plaque.c src/host/frontend_text_stb.c src/host/loading_layout.c src/host/pad_glyphs.c src/host/save_preview.c src/host/frontend_hd.c src/host/loading_hd.c src/linux/linux_frontend.c src/linux/linux_card.c)
  target_compile_definitions(jpt_linux_core PUBLIC JPT_LINUX_SDL_VIDEO=1)
endif()
target_include_directories(jpt_linux_core PUBLIC src/linux src/host src/common)
target_include_directories(jpt_linux_core PRIVATE external/imgui)
target_include_directories(jpt_linux_core PUBLIC ${AUDIO_DIR} src/host/video)
jpt_smacker_use_ffmpeg(jpt_linux_core)
set_source_files_properties(src/linux/linux_crash.c PROPERTIES COMPILE_DEFINITIONS _GNU_SOURCE)
set_source_files_properties(src/host/save_preview.c PROPERTIES COMPILE_OPTIONS "-I${CMAKE_SOURCE_DIR}/external/SDL/src/video")
set_source_files_properties(src/linux/linux_stb_truetype.c ${JPT_LINUX_FONT_C} ${JPT_LINUX_TRANSLATIONS_C} ${JPT_LINUX_RESTORED_C} PROPERTIES COMPILE_OPTIONS "-w")
target_include_directories(jpt_linux_core SYSTEM PUBLIC ${PCRECOMP}/runtime/recomp32)
target_compile_definitions(jpt_linux_core PUBLIC ${JPT_RECOMP_DEFINES})
target_compile_options(jpt_linux_core PRIVATE ${JPT_LINUX_WARNINGS} ${JPT_LINUX_COMPAT})
target_link_libraries(jpt_linux_core PUBLIC jpt_script jpt_panel_linux jpt_vulkan_linux jpt_host64 jpt_common_linux jpt_profile_linux)


add_library(jpt_profile_linux STATIC src/host/active_profile.c src/host/profiles/guest_profile_data.c)
target_include_directories(jpt_profile_linux PUBLIC src/host)
target_link_libraries(jpt_profile_linux PUBLIC jpt_common_linux)
target_compile_options(jpt_profile_linux PRIVATE ${JPT_LINUX_WARNINGS} ${JPT_LINUX_COMPAT})


add_subdirectory(cmake/squirrel ${CMAKE_BINARY_DIR}/squirrel)
# Only English 1.0.116 is included initially. Unpack the hash-verified upstream artifact.
jpt_unpack_lifts("${CMAKE_SOURCE_DIR}")
add_library(jpt_lifted_objects OBJECT ${lift116_SOURCES})
target_include_directories(jpt_lifted_objects PRIVATE ${JPT_SEGMENTED_INCLUDE} ${PCRECOMP}/runtime/recomp32 src/common)
target_compile_definitions(jpt_lifted_objects PRIVATE ${JPT_RECOMP_DEFINES})
target_compile_options(jpt_lifted_objects PRIVATE -w -O0)
add_library(jpt_vita_guest STATIC $<TARGET_OBJECTS:jpt_lifted_objects>
  src/linux/linux_lift.c src/linux/linux_boot.c src/linux/linux_override_table.c)
target_compile_options(jpt_vita_guest PRIVATE ${JPT_LINUX_WARNINGS} ${JPT_LINUX_COMPAT})
target_link_libraries(jpt_vita_guest PUBLIC jpt_linux_core)
add_executable(trespasser_vita vita-runtime/vita_main.c)
target_compile_definitions(trespasser_vita PRIVATE JPT_LINUX_GUEST=1)
target_link_libraries(trespasser_vita PRIVATE jpt_vita_guest SceSysmem_stub SceIofilemgr_stub SceProcessmgr_stub SceCommonDialog_stub ScePower_stub)
# VitaSDK may not ship libatomic. Only link it if the toolchain provides it;
# unresolved atomic operations must still fail the real executable link.
find_library(JPT_VITA_ATOMIC_LIBRARY atomic)
if(JPT_VITA_ATOMIC_LIBRARY)
  target_link_libraries(trespasser_vita PRIVATE ${JPT_VITA_ATOMIC_LIBRARY})
endif()
target_link_options(trespasser_vita PRIVATE "-Wl,-T,${CMAKE_SOURCE_DIR}/vita-runtime/sce_gap.ld")
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)
vita_create_self(eboot.bin trespasser_vita)
set(VITA_MKSFOEX_FLAGS "${VITA_MKSFOEX_FLAGS} -d ATTRIBUTE2=12")
vita_create_vpk(Trespasser-Engine.vpk JPTV00002 eboot.bin VERSION 00.02 NAME "Trespasser Engine Experimental")
