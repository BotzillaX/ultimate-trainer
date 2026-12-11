# Third-party notices – Ultimate Trainer

Ultimate Trainer is licensed under the **GNU General Public License, version 3 or (at your option) any later
version** (`GPL-3.0-or-later`), see `LICENSE` (copied unchanged from ScriptHook VI, SHA256
`bfde1fd94c3b17b89fbbfa6321660c8284f631bf126db1e0a32c897944a842db`). When the trainer is passed on, its
complete source code goes with it (Kevin, entscheidungen.md 08.12., Weg B).

Every place in the code that follows a template carries a comment `Quelle: <Repo> <Datei>:<Zeile>`.

## ScriptHook VI (modpapi) – GPL-3.0-or-later
- Source: https://github.com/modpapi/scripthook-vi, commit `bfb9a3e` (local copy `D:\VIctory-build\shvi-core-bfb9a3e\src`).
- "Copyright (C) 2026 the ScriptHook VI contributors." (README.md, section License)
- Used: the SDK headers `sdk/include/shvi/*` (compiled into the plugin, including the generated
  `natives_full.hpp`), the build function `sdk/cmake/ShviMod.cmake`, and the sample trainer
  `samples/trainer/*` as template (plugin entry, script loop, command file, feature registry idea).

## r17-mod-Trainer (unser Fork von ScriptHook VI) – GPL-3.0-or-later
- Pad-Leser übernommen: `samples/trainer/trainer_main.cpp:131-182` (ReadPad, XInput) und `samples/trainer/ps_pad.hpp`
  (PlayStation-HID) -> `pad_direct.cpp/.h`; Tipp-Regel `samples/trainer/trainer.hpp:2624-2627` -> `input.cpp`.

## Chiev VI (Lechefdev/chiev-vi) – GPL-3.0-or-later
- Derived from ScriptHook VI (Chiev `NOTICE`: "Copyright (C) 2026 the Chiev VI contributors. Licence: GNU General
  Public License, version 3 or later").
- Used as template (idea, own structure): settings file format "name value" (`samples/trainer/trainer.hpp:4581-4608,
  4714-4727`).

## gta6-larp-trainer (Nitrous-0xide) – GPL-3.0
- Verfahren übernommen: 500-ms-Sperre zwischen Teleports (trainer.hpp:667-679). Der Befund zum Absturz nach direkten Koordinaten-Sprüngen (README.md:166-173) bestimmt den Standardweg des Teleports.

## enVI / VIper (realKarasu/enVI) – LGPL-2.1-or-later (the used part)
- Source: https://github.com/realKarasu/enVI. The repository root is GPL-3.0 (`LICENSE`, README.md "Licence"), but the
  used file lies in the sub-project VIper, which is **LGPL-2.1-or-later** (`menu/viper/LICENSE`,
  `menu/viper/Cargo.toml:10`, `menu/viper/mods/examples/trainer/Cargo.toml:6`, `menu/viper/README.md:164`).
  LGPL-2.1 §3 lets this be used under the GNU GPL, so it fits our GPL-3.0-or-later.
- Used (data, own structure): weapon item hashes, names and categories from
  `menu/viper/mods/examples/trainer/src/logic.rs:138-149, :173-291` -> `weapon_list.inc` (Paket D2).
  Read as template: the read-before-disable order of `scripthook-vi/samples/trainer/trainer.hpp:1363` and
  `menu/viper` `controls.rs` (input.cpp).

## ragetools/vi-data – no licence stated
- Source: https://github.com/ragetools/vi-data, commit `83e3ab2`. GitHub reports no licence for it, and its README
  names none (checked 08.12.2026 via the GitHub API).
- Used only **indirectly**, through ScriptHook VI's GPL-3 file `samples/trainer/trainer_models.inc` (generated from it,
  see MOD `tools/entity_names/README.md:14`): vehicle/ped model names and classes (`spawn_models.inc`), weather type
  names (`f_world.cpp`), timecycle modifier names (`f_misc.cpp`). These are identifiers of the game itself, no code.
- Open point for Kevin: no licence = only the names are taken (as MOD does), nothing else from vi-data is copied.

## GTA VI NativeDB – CC BY 4.0
- The native names, hashes and signatures in `natives_full.hpp` are generated from the NativeDB data of ScriptHook VI.
- Attribution as requested in `nativedb/README.md` of ScriptHook VI:
  > GTA VI NativeDB from [ScriptHook VI](https://github.com/modpapi/scripthook-vi), licensed under
  > [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
- Not changed by us.

## Kerosene (ACDevkit/Kerosene) – MIT
Ideas from Kerosene are used in later packages (e.g. NoClip, settings, menu timing; see bauplan.md). Its licence notice:

```
MIT License

Copyright (c) 2026 ACDevkit and the Kerosene contributors (https://github.com/ACDevkit/Kerosene, https://kerosene.gg)

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```
Kerosene location data (CC BY 4.0) is **not** used so far (bauplan §1: only if used).

## Not used as code
MenyooVI, ShadesMenu, LimitGrenadierEsteem and other projects without a licence: ideas only, never code (entscheidungen.md).

No licence here grants any rights to GTA VI, its files or third-party trademarks.
