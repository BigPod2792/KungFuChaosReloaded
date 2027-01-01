cmake_minimum_required(VERSION 3.20)

# Kung Fu Chaos - static recompilation, on the recomp framework (next to this folder).
# Needs C code generated from the player's own default.xbe: regen.ps1, or the launcher.
# It is never part of this repository.
project(kungfuchaos C)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(RECOMP_FRAMEWORK "${CMAKE_CURRENT_SOURCE_DIR}/../recomp-framework" CACHE PATH "The recomp framework")
include("${RECOMP_FRAMEWORK}/cmake/RecompGame.cmake")
recomp_game(kungfuchaos src/game.c src/recomp_manual.c src/options_menu.c)
