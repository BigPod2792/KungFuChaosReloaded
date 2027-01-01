cmake_minimum_required(VERSION 3.20)

# Kung Fu Chaos - static recompilation.
#
# Needs C code generated from the player's own default.xbe: regen.ps1 writes it to
# src/recomp/gen, the launcher to its build folder (KFC_GEN_DIR). It is never part
# of this repository.
project(kungfuchaos C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX)

# The xboxrecomp toolkit with toolkit.patch applied (get-toolkit.ps1).
set(XBOXRECOMP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../xboxrecomp" CACHE PATH
    "Path to the patched xboxrecomp toolkit")
set(KFC_GEN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/recomp/gen" CACHE PATH
    "Folder with the generated C code")
# SDL2 for the controllers: its "devel VC" package, unpacked.
set(XBOXRECOMP_SDL2_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../sdl2" CACHE PATH "Unpacked SDL2-devel-*-VC package")
if(NOT EXISTS "${XBOXRECOMP_SDL2_DIR}/lib/x64/SDL2.lib")
    message(FATAL_ERROR "No SDL2 in ${XBOXRECOMP_SDL2_DIR}: see README.md")
endif()
add_subdirectory(${XBOXRECOMP_DIR} ${CMAKE_BINARY_DIR}/xboxrecomp)

# CONFIGURE_DEPENDS so that running the recompiler again picks up added and removed files.
file(GLOB RECOMP_GEN_SOURCES CONFIGURE_DEPENDS "${KFC_GEN_DIR}/*.c")
if(NOT RECOMP_GEN_SOURCES)
    message(FATAL_ERROR "No generated code in ${KFC_GEN_DIR}: run regen.ps1 first")
endif()

add_executable(${PROJECT_NAME} WIN32
    src/main.c
    src/recomp_manual.c
    src/profiler.c
    src/log_pump.c
    src/shader_setup.c
    src/options_menu.c
    src/pad_icons.c
    ${RECOMP_GEN_SOURCES}
)
target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${KFC_GEN_DIR}
    ${XBOXRECOMP_DIR}/include
)
target_link_libraries(${PROJECT_NAME} PRIVATE
    xboxrecomp
    d3d11
    dxgi
    dxguid
    $<IF:$<BOOL:${MINGW}>,xinput1_4,xinput>   # see the toolkit's src/input/CMakeLists.txt
    winmm
    ole32       # COM, for the icon pictures
    windowscodecs
    dbghelp     # names the guest function in a crash report
)

add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${XBOXRECOMP_SDL2_DIR}/lib/x64/SDL2.dll" "$<TARGET_FILE_DIR:${PROJECT_NAME}>"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/art/pads" "$<TARGET_FILE_DIR:${PROJECT_NAME}>/pads")

# A .pdb beside the exe gives crash reports and the profiler their function names.
if(MSVC)
    target_link_options(${PROJECT_NAME} PRIVATE /LARGEADDRESSAWARE /DEBUG /OPT:REF /OPT:ICF)
    target_compile_options(${PROJECT_NAME} PRIVATE /bigobj /MP6)
    target_compile_options(xbox_kernel PRIVATE /Zi)
elseif(MINGW AND CMAKE_C_COMPILER_ID STREQUAL "Clang")
    target_link_options(${PROJECT_NAME} PRIVATE -Wl,--pdb=)
endif()
