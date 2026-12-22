#
# The base CMake build system configuration file for the project.
#
cmake_minimum_required(VERSION 3.10)
project(life
    VERSION
        0.0.1
    LANGUAGES
        C)

#
# Find the ncurses library
#
set(CURSES_NEED_NCURSES TRUE)
find_package(Curses REQUIRED)

#
# Disable all logging:
#
option(LIFE_NO_LOGGING "Do not emit a life.log file during the simulation" OFF)

#
# Initial size and expansion factor for the universe:
#
if(NOT LIFE_UNIVERSE_DELTA_SIZE)
    set(LIFE_UNIVERSE_DELTA_SIZE "100" CACHE STRING "Initial size and growth factor for the universe")
endif()

#
# If qsort is available, use that be default:
#
include(CheckSymbolExists)
check_symbol_exists(qsort "stdlib.h" HAVE_QSORT)
if(HAVE_QSORT)
  message(STATUS "Found qsort in stdlib.h")
endif()
option(LIFE_USE_SELECTION_QSORT "Use C library quick-sort for cell list" ${HAVE_QSORT})

#
# The program:
#
add_executable(life life.c)
target_compile_definitions(life
    PRIVATE
        LIFE_UNIVERSE_DELTA_SIZE=${LIFE_UNIVERSE_DELTA_SIZE})
if (LIFE_USE_SELECTION_QSORT)
    target_compile_definitions(life
        PRIVATE
            LIFE_USE_SELECTION_QSORT)
endif()
if (LIFE_NO_LOGGING)
    target_compile_definitions(life
        PRIVATE
            LIFE_NO_LOGGING)
endif()
target_link_libraries(life
     PUBLIC
         Curses)
