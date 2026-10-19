# ScriptCS — Script-DLL Workspace

`ScriptCS` is the C-language workspace that builds the compiled scene-script
modules the engine attaches at runtime. Each scene module is a 32-bit Windows
DLL (`scriptcs/_gamerelease/<module>.dll`) carrying the script metadata and
function bodies the game's script engine loads and runs.

The module is split into three CMake targets:

```
ScriptCS/
├── CMakeLists.txt            # C project; MultiThreadedDLL; adds the three subdirs
├── ScriptRuntime/            # common runtime type descriptions
├── AllLevels/                # shared "Alllevels_*" scripts (linked into every scene DLL)
├── Hideout/                  # the level-specific Hideout.dll target
└── Docs/                     # reversing memory bank (authoritative contracts)
```

## ScriptRuntime

A static library holding the **common script-DLL runtime type descriptions** —
the C-facing mirrors of the Glacier script metadata structures. Every scene
DLL and the shared-script layer include this header.

`ScriptRuntime/include/ScriptRuntime/ScriptRuntime.h` defines:

- `SCRIPTCREATOR`, `STATECONTROLLER`, `FUNCTIONCONTROLLER`,
  `SAVEGAMESTATICS`, `SCRIPTIMPORT` — the compiled-script metadata emitted by
  the script compiler and read by the engine.
- `SCRIPTFUNCTIONS` (0x6C) and `INTERNALSCRIPTFUNCTIONS` — the engine→script
  function table (ordinal 1) and the running-thread link (ordinal 2).
- `TODO_PTR` — the placeholder for any pointer still resolving into
  unreversed script code (`#define TODO_PTR NULL`).

Field order is frozen to match the Glacier engine structs; never reorder.

## AllLevels

A static library of the **shared "Alllevels_*" scripts** — the common script
set linked into every scene module. It declares and defines the 11 shared
`SCRIPTCREATOR`s (`Alllevels_Baseboid`, `Alllevels_Bird`, `Alllevels_Rat`,
`Alllevels_Levelcontrol`, `Alllevels_Perceptionconverter`,
`Alllevels_Basefunc`, `Alllevels_Vehicles_Car`, `Alllevels_Human`,
`Alllevels_Civilian`, `Alllevels_Armed`, `Alllevels_Guard`).

Each header declares one script's `SCRIPTCREATOR`; `source/AllLevels.c`
defines them with the recovered metadata (name, script/state variable sizes,
initial state controller, parent creator). Unresolved function-pointer fields
are `TODO_PTR` pending per-script body reversal. Ported script *code* lives
per script (e.g. `source/Alllevels_Baseboid.c`, `source/Alllevels_Bird.c`);
their `FUNCTIONCONTROLLER` records stay in `source/AllLevels.c` as the
parent-side anchors the `Hideout_*` children chain through.

`AllLevels/ScriptCreator.h` is a compatibility shim that re-exports the type
definitions from `ScriptRuntime` — existing includes keep working.

## Hideout

The **level-specific Hideout.dll target** (`SHARED`). It is the real
`Hideout.dll` the engine attaches for the Hideout level.

- `Hideout.def` — declares the four engine ordinal exports
  `SF @1`, `ISF @2`, `Scripts @3`, `ScriptImports @4`.
- `source/Scripts.c` — defines the contract tables: the zero-filled
  `SCRIPTFUNCTIONS`/`INTERNALSCRIPTFUNCTIONS` instances, the `Scripts`
  creator list (14 creators in PC_Hideout order, `[0] = 14`,
  null-terminated), and the `void*[0x2CC]` `ScriptImports` import block.
- `source/Hideout.c` — defines the three level-specific `SCRIPTCREATOR`s:
  `Hideout_Levelcontrol`, `Hideout_Canary`, `Hideout_Happyrat`.
- `source/DllMain.c` — `DllMain` returning `TRUE` for all reasons
  (shape-compatible with the original).

### Runtime scripts and loader errors

The reconstructed script modules are incomplete and are **not deployed to the
running game**. Building `ReHitman` or `GlacierTests` must not copy, replace or
delete DLLs in the application's `scriptcs/_gamerelease` directory. Keep the
original game scripts supplied by the user there. `OverrideScriptPath` remains
supported; the loader does not redirect either path to the reconstructed module.

`Hideout` stays in its own CMake output directory. Tests load `$<TARGET_FILE:Hideout>`
directly and only verify DLL loading and ordinal exports; that does not establish
that its creators or script implementations are complete. For example,
`Alllevels_Bird::Initialize` is still null in the reconstructed module. Do not
replace that missing implementation with a no-op or silently deploy this DLL.

Original scripts can depend on `MSVCR71.dll`. Error 126 may mean that this runtime
is missing even when `Hideout.dll` itself exists; using incomplete reconstructed
scripts is not a remedy for a missing original runtime dependency.

For error 126 (`ERROR_MOD_NOT_FOUND`), check both the resolved scene DLL and
its imported dependencies. `AttachSceneScripts` reports whether the requested
file exists and formats the localized Windows error for the current console
code page, or UTF-8 when redirected. It does not try alternate script paths
or suppress failed loads.

The removed `ReHitmanScripts` target previously overwrote the runtime Hideout DLL.
If it already ran, restore the original DLL from the user's game files. Removing
the target prevents future overwrites but cannot reconstruct that original file.
Tests do not depend on, or alter, the user's runtime script directory.

### Binary contract

The engine attaches the DLL as follows: allocate the script heap → fill the
`SF` table → clear `ISF` and point the engine's own `ISF` at it → read the
`Scripts` creator list → overwrite the `ScriptImports` block with the 716
`ScriptInterfaces` → run every creator's `Initialize()`. `SF` and
`ScriptImports` are runtime-patched, so they must live in writable `.data`;
`Scripts` is read-only.

## Docs

The `Docs/` directory is the reversing memory bank. Start with
`MEMORY_BANK.md`, then read `SCRIPTCS_CONTRACT.md` (module layout + binary
contract), `SCRIPT_ENGINE.md` (host-side engine mechanics), and
`SCRIPT_INTERFACE.md` (the 716 script-callable functions).
