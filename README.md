# Ultimate Trainer (GTA VI, ScriptHook VI)

Trainer-Plugin `ultimate.asi` für ScriptHook VI. Quelltext in `src/`, Planung und Entscheidungen in `board/`.
Lizenz: GPL-3.0-or-later (`src/LICENSE`), fremde Bausteine in `src/THIRD_PARTY_NOTICES.md`.

Bauen (Visual Studio Build Tools, Ninja):

    cmake -S src -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    ctest --test-dir build

Ergebnis: `build/shvi/plugins/ultimate.asi`. Das Spiel und ScriptHook VI gehören nicht zu diesem Repository.
