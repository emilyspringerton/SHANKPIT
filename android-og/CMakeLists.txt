# The native SHANKPIT lobby for Android: the same C client the desktop builds, compiled with the NDK.
cmake_minimum_required(VERSION 3.22)
project(shankpit_og C)

get_filename_component(SHANKPIT ${CMAKE_CURRENT_LIST_DIR}/.. ABSOLUTE)
set(DEPS ${CMAKE_CURRENT_LIST_DIR}/third_party)
if(NOT EXISTS ${DEPS}/SDL2/CMakeLists.txt)
    message(FATAL_ERROR "run android-native/scripts/fetch_deps.sh first")
endif()

# --- third party: SDL2 (shared, with its Android glue), SDL2_ttf (FreeType vendored), gl4es -----------------
# OG_NATIVE: no Java at all. The framework's NativeActivity hosts us, and libSDL2.so is our own native/og_sdl.c (the SDL calls the
# lobby makes, on EGL/AInputQueue/AAudio) instead of real SDL2, whose Android port cannot run without its SDLActivity Java.
option(OG_NATIVE "NativeActivity + og_sdl (no Java) instead of SDLActivity + SDL2" OFF)
set(GLUE ${ANDROID_NDK}/sources/android/native_app_glue)
if(OG_NATIVE)
    add_library(SDL2 SHARED native/og_sdl.c)
    target_include_directories(SDL2 PRIVATE ${DEPS}/inc ${GLUE})
    target_compile_options(SDL2 PRIVATE -O2 -Wall -Wno-unused-parameter)
    target_link_libraries(SDL2 PRIVATE EGL aaudio android log dl)
else()
    set(SDL_STATIC OFF CACHE BOOL "" FORCE)
    set(SDL_SHARED ON CACHE BOOL "" FORCE)
    set(SDL_TEST OFF CACHE BOOL "" FORCE)
    add_subdirectory(${DEPS}/SDL2 SDL2 EXCLUDE_FROM_ALL)

    set(SDL2TTF_VENDORED ON CACHE BOOL "" FORCE)
    set(SDL2TTF_HARFBUZZ OFF CACHE BOOL "" FORCE)
    set(SDL2TTF_SAMPLES OFF CACHE BOOL "" FORCE)
    set(SDL2TTF_INSTALL OFF CACHE BOOL "" FORCE)
    set(BUILD_SHARED_LIBS ON CACHE BOOL "" FORCE)
    set(SDL2_DIR ${DEPS}/SDL2 CACHE PATH "" FORCE)
    add_subdirectory(${DEPS}/SDL2_ttf SDL2_ttf EXCLUDE_FROM_ALL)
endif()

set(NOX11 ON CACHE BOOL "" FORCE)
set(USE_ANDROID_LOG ON CACHE BOOL "" FORCE)
set(STATICLIB OFF CACHE BOOL "" FORCE)
# NO_INIT_CONSTRUCTOR: gl4es must be initialised AFTER the GL context exists (android_platform_post_context calls
# initialize_gl4es()), and this also makes that symbol exported instead of hidden.
add_compile_definitions(NO_INIT_CONSTRUCTOR)
add_subdirectory(${DEPS}/gl4es gl4es EXCLUDE_FROM_ALL)
# gl4es names its library libGL.so.1 and writes it into its own tree; Android only packages plain lib*.so.
set_target_properties(GL PROPERTIES SUFFIX ".so" LIBRARY_OUTPUT_DIRECTORY "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}")

# --- the lobby: the Makefile stays the single source of truth for the file list -----------------------------
execute_process(COMMAND make -s -C ${SHANKPIT} print-lobby-src
                OUTPUT_VARIABLE LOBBY_LIST OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE RC)
if(NOT RC EQUAL 0)
    message(FATAL_ERROR "make print-lobby-src failed")
endif()
separate_arguments(LOBBY_LIST)
set(LOBBY_FILES "")
foreach(f ${LOBBY_LIST})
    list(APPEND LOBBY_FILES ${SHANKPIT}/${f})
endforeach()

add_library(shankpit_og SHARED
    ${LOBBY_FILES}
    ${SHANKPIT}/apps/lobby/src/editor_widget_stub.c            # NOTES panel needs EDITOR.GAME; not in the APK yet
    ${SHANKPIT}/packages/pellegrino_browser_embed/phone_browser_stub.c
    ${SHANKPIT}/packages/simulation/touch_rules.c              # PARENA mod: what a thumb means
    ${SHANKPIT}/apps/lobby/src/android_touch.c
    ${SHANKPIT}/apps/lobby/src/android_platform.c
    ${SHANKPIT}/apps/lobby/src/android_glu.c)

# SURVIVAL = Hamr World: PARENA's survival game, native, one prebuilt object per ABI (packages/hamr_world/README.md)
set(HAMR_WORLD_OBJ ${SHANKPIT}/packages/hamr_world/hamr_world-${CMAKE_ANDROID_ARCH_ABI}.o)
if(EXISTS ${HAMR_WORLD_OBJ})
    target_sources(shankpit_og PRIVATE ${HAMR_WORLD_OBJ})
    target_compile_definitions(shankpit_og PRIVATE HAMR_WORLD_NATIVE)
else()
    message(WARNING "no Hamr World object for ${CMAKE_ANDROID_ARCH_ABI}: SURVIVAL stays the old mode")
endif()

# BIG_O's music: GFD's soundtrack, the same way (packages/kikoryu_music/README.md)
set(KIKORYU_MUSIC_OBJ ${SHANKPIT}/packages/kikoryu_music/kikoryu_music-${CMAKE_ANDROID_ARCH_ABI}.o)
if(EXISTS ${KIKORYU_MUSIC_OBJ})
    target_sources(shankpit_og PRIVATE ${KIKORYU_MUSIC_OBJ})
    target_compile_definitions(shankpit_og PRIVATE KIKORYU_MUSIC)
endif()

target_include_directories(shankpit_og PRIVATE
    ${SHANKPIT}/packages/common ${SHANKPIT}/packages/simulation ${SHANKPIT}/packages/render
    ${SHANKPIT}/packages/world ${SHANKPIT}/packages/goldenband ${SHANKPIT}/packages/reflux
    ${SHANKPIT}/apps/lobby/src
    ${DEPS}/inc ${DEPS}/gl4es/include)
target_compile_definitions(shankpit_og PRIVATE _REENTRANT)
target_compile_options(shankpit_og PRIVATE -w -O2 -fno-strict-aliasing)
if(OG_NATIVE)
    target_link_libraries(shankpit_og PRIVATE SDL2 GL m log android)   # the lobby's Android build makes no TTF_ calls
else()
    target_link_libraries(shankpit_og PRIVATE SDL2 SDL2_ttf GL m log android)
endif()

# --- BEDROCK RACERS: the race server and the race bot, as Android executables -----------------------------------
# The CONSTRUCT hub's race cabinet (apps/lobby/src/race_host.c) runs shank_server --race and N shank_racebot as child
# processes, as on desktop. An app may only exec files from its native library dir, so both are built as PIE executables
# named lib*.so and dropped into a generated jniLibs folder (app/build.gradle adds it); useLegacyPackaging extracts them
# next to libshankpit_og.so, where the lobby finds them (dladdr). Same source lists as the Makefile.
execute_process(COMMAND make -s -C ${SHANKPIT} print-server-src
                OUTPUT_VARIABLE SERVER_LIST OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE RC_S)
execute_process(COMMAND make -s -C ${SHANKPIT} print-racebot-src
                OUTPUT_VARIABLE RACEBOT_LIST OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE RC_B)
if(NOT RC_S EQUAL 0 OR NOT RC_B EQUAL 0)
    message(FATAL_ERROR "make print-server-src / print-racebot-src failed")
endif()
separate_arguments(SERVER_LIST)
separate_arguments(RACEBOT_LIST)
list(TRANSFORM SERVER_LIST PREPEND ${SHANKPIT}/)
list(TRANSFORM RACEBOT_LIST PREPEND ${SHANKPIT}/)
if(NOT OG_EXE_DIR)
    set(OG_EXE_DIR ${CMAKE_BINARY_DIR}/og-exe)
endif()
add_executable(shank_server_exe ${SERVER_LIST})
add_executable(shank_racebot_exe ${RACEBOT_LIST})
foreach(t shank_server_exe shank_racebot_exe)
    target_include_directories(${t} PRIVATE
        ${SHANKPIT}/packages/common ${SHANKPIT}/packages/simulation ${SHANKPIT}/packages/render
        ${SHANKPIT}/packages/world ${SHANKPIT}/packages/goldenband ${SHANKPIT}/packages/reflux)
    target_compile_definitions(${t} PRIVATE _REENTRANT)
    target_compile_options(${t} PRIVATE -w -O2 -fno-strict-aliasing)
    target_link_libraries(${t} PRIVATE m log)
endforeach()
set_target_properties(shank_server_exe PROPERTIES OUTPUT_NAME shank_server PREFIX lib SUFFIX .so
                      RUNTIME_OUTPUT_DIRECTORY ${OG_EXE_DIR})
set_target_properties(shank_racebot_exe PROPERTIES OUTPUT_NAME shank_racebot PREFIX lib SUFFIX .so
                      RUNTIME_OUTPUT_DIRECTORY ${OG_EXE_DIR})

# --- the launcher: libmain.so is what SDLActivity loads first and calls SDL_main in -----------------------------
# It owns crash capture + automatic upload to IDUNA and dlopen()s the real game, so a game that cannot even load
# is still reported. The game is a separate SHARED target, packaged next to it.
set(ENABLE_PROGRAMS OFF CACHE BOOL "" FORCE)
set(ENABLE_TESTING OFF CACHE BOOL "" FORCE)
set(USE_SHARED_MBEDTLS_LIBRARY OFF CACHE BOOL "" FORCE)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
add_subdirectory(${DEPS}/mbedtls mbedtls EXCLUDE_FROM_ALL)
add_library(main SHARED launcher/launcher.c launcher/report.c)
target_include_directories(main PRIVATE launcher)
target_compile_definitions(main PRIVATE OG_VERSION="$ENV{SHANKPIT_ANDROID_VERSION_NAME}")
target_link_libraries(main PRIVATE mbedtls mbedx509 mbedcrypto log)
if(OG_NATIVE)
    target_sources(main PRIVATE ${GLUE}/android_native_app_glue.c)
    target_include_directories(main PRIVATE ${GLUE})
    target_compile_definitions(main PRIVATE OG_NATIVE=1)
    target_link_libraries(main PRIVATE SDL2 android)
    target_link_options(main PRIVATE -u ANativeActivity_onCreate)   # the glue's entry point; nothing in our code calls it
endif()
add_dependencies(main shankpit_og shank_server_exe shank_racebot_exe)  # built and packaged together; the game is dlopen()ed,
# the two executables are exec()ed by the race cabinet (AGP builds only library targets, so they hang off main)
