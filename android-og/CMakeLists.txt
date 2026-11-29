# The native SHANKPIT lobby for Android: the same C client the desktop builds, compiled with the NDK.
cmake_minimum_required(VERSION 3.22)
project(shankpit_og C)

get_filename_component(SHANKPIT ${CMAKE_CURRENT_LIST_DIR}/.. ABSOLUTE)
set(DEPS ${CMAKE_CURRENT_LIST_DIR}/third_party)
if(NOT EXISTS ${DEPS}/SDL2/CMakeLists.txt)
    message(FATAL_ERROR "run android-native/scripts/fetch_deps.sh first")
endif()

# --- third party: SDL2 (shared, with its Android glue), SDL2_ttf (FreeType vendored), gl4es -----------------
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

add_library(main SHARED
    ${LOBBY_FILES}
    ${SHANKPIT}/apps/lobby/src/editor_widget_stub.c            # NOTES panel needs EDITOR.GAME; not in the APK yet
    ${SHANKPIT}/packages/pellegrino_browser_embed/phone_browser_stub.c
    ${SHANKPIT}/packages/simulation/touch_rules.c              # PARENA mod: what a thumb means
    ${SHANKPIT}/apps/lobby/src/android_touch.c
    ${SHANKPIT}/apps/lobby/src/android_platform.c
    ${SHANKPIT}/apps/lobby/src/android_glu.c)

target_include_directories(main PRIVATE
    ${SHANKPIT}/packages/common ${SHANKPIT}/packages/simulation ${SHANKPIT}/packages/render
    ${SHANKPIT}/packages/world ${SHANKPIT}/packages/goldenband ${SHANKPIT}/packages/reflux
    ${SHANKPIT}/apps/lobby/src
    ${DEPS}/inc ${DEPS}/gl4es/include)
target_compile_definitions(main PRIVATE _REENTRANT)
target_compile_options(main PRIVATE -w -O2 -fno-strict-aliasing)
target_link_libraries(main PRIVATE SDL2 SDL2_ttf GL m log android)
