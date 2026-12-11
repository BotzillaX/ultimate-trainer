# Ultimate Trainer (GTA VI, ScriptHook VI plugin) - GPL-3.0-or-later, see LICENSE. Owner: Paket A.
#
# Build exactly like a mod made with the ScriptHook VI SDK (MOD sdk/cmake/ShviMod.cmake:1-6, :102-181):
#   cmake -S D:/fdg/ultimate-trainer/src -B D:/fdg/ultimate-trainer/build -G Ninja -DCMAKE_BUILD_TYPE=Release
#   cmake --build D:/fdg/ultimate-trainer/build
# in a "vcvars64" shell of VS 2022 BuildTools (same toolchain as D:\VIctory-build\shvi-core-bfb9a3e-build.log).
# Output: <build>/shvi/plugins/ultimate.asi (+ .pdb). Nothing here installs into the game folder.
cmake_minimum_required(VERSION 3.24)
project(ultimate_trainer LANGUAGES C CXX)

# MOD = modpapi/scripthook-vi at commit bfb9a3e (bauplan.md header), local copy. Only the SDK part is used:
# no FetchContent, no download.
set(SHVI_SDK_ROOT "D:/VIctory-build/shvi-core-bfb9a3e/src" CACHE PATH "ScriptHook VI source tree (commit bfb9a3e)")
include(${SHVI_SDK_ROOT}/sdk/cmake/ShviMod.cmake)

# ShviMod.cmake:174-180: with enable_testing() every mod gets "<mod>_sim", the offline simulator (no game).
enable_testing()

shvi_add_mod(ultimate
  SOURCES
    plugin_main.cpp
    tick.cpp
    settings.cpp
    testcmd.cpp
    # Paket B
    input.cpp
    pad_direct.cpp  # direkter Pad-Leser aus r17-mod (XInput + PlayStation-HID)
    menu.cpp
    # Paket C
    move_core.cpp
    f_noclip.cpp
    f_teleport.cpp
    # Paket D
    f_player.cpp
    f_vehicle.cpp
    f_weapons.cpp
    f_world.cpp
    f_spawn.cpp  # Paket D2
    f_misc.cpp
  INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}
  NO_INSTALL
  # No "ut: tick" expectation: the per-second line uses the real steady clock (MOD trainer_main.cpp:25-28),
  # and shvi_sim runs its frames in far less than one real second.
  # "noclip selftest ok": NoClip-Steuerung wie im alten Trainer (r17-mod trainer.hpp:2708-2738), feste Faelle in
  # f_noclip.cpp SelfTest() - shvi_sim hat keinen Spieler, der Flug selbst laeuft dort nie (08.12.).
  SIM_ARGS --frames 300 --bind-all --expect "ut: load ABI" --expect "ut: settings loaded" --expect "ut: started"
           --expect "noclip selftest ok")

# Same warning level as the MOD tree uses for its own sources (MOD CMakeLists.txt:28). Warnings are not errors.
target_compile_options(ultimate PRIVATE /W4)
