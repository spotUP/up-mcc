# Cross toolchain for the 68000 and 68010 (A500, A600, A2000): cmake/amiga-68020.cmake with -m68000. The 68020 build holds
# bit field and long multiply/divide instructions, which crash those machines.
# Usage: cmake -S . -B build/amiga-68000 -G Ninja -DSEL_AMIGA=ON -DCMAKE_TOOLCHAIN_FILE=cmake/amiga-68000.cmake
set(AMIGA_CPU 68000)
include("${CMAKE_CURRENT_LIST_DIR}/amiga-68020.cmake")
