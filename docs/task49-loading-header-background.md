# Task 49 — loading screen: keep `MENU_INTEL`, fix the black background

Status: **see `dev/tasks/task49-loading-header-background/task49-loading-header-background.md` for the
final status line**. Spec: `dev/tasks/task49-loading-header-background/task49-loading-header-background.md`.
Branch `main`, one commit, **not pushed** (owner-away policy).

Build: `BO1 5383fe4-dirty 2026-11-28T11:00:21Z Release Win32`,
`build\Release\BO1Zombies.exe` 11,620,864 B, SHA-256
`FE7BBF1BD214754955FE94D9543C740D23D842AA8330E5571C5306B93E18F236`.
Build log `%TEMP%\opencode\t49-build-b.log`; only the pre-existing C4359/C4369 header warnings and
libvpx LNK4099 messages (`main` does not carry Task 41's suppression).

## Owner report and symptom

During a zombie map load the header was the raw key `MENU_INTEL`, often over black. The owner
confirmed the header must stay **exactly** `MENU_INTEL` (underscore included) and that the black
background is the defect.

Pre-fix reproduction, headless hidden client, 800x600, `+set loc_warnings 1 +set bo1_menudump
connect +devmap zombie_cod5_prototype` (`build\run\task49-base-nacht`, log
`main\console-saved.log`):

- `bo1_menudump: connect/4 '' type 1 ... text '@MENU_INTEL'` — one item; on screen it read
  `UNLOCALIZED @MENU_INTEL` in red (`docs/shots/task49-...` baseline JPGs are in
  `build\run\task49-base-nacht\main\screenshots\`).
- `bo1_headless: main thread waits for localize 'MENU_INTEL' (entry missing, remote screen update -1)`
  then **699** `WARNING: Could not translate string "MENU_INTEL"` lines in one 25 s load.
- `loading screen still art for 'zombie_cod5_prototype': loadscreen_zombie_cod5_prototype`;
  `headless: not playing the loading video ... (no window); keeping the still loading art`.
- Back-buffer shots: `bo1_2000.jpg` 198,161 B = comic art + header; `bo1_4000.jpg` **8,227 B =
  fully black**; `bo1_6000.jpg` 149,146 B = game. `bo1_waitnames` showed the names panel and
  hid at `fade=1.00`.

Diagnostic-only instrumentation (new `bo1_loadscreen_debug`, default 0) in
`build\run\task49-diag-nacht` and `task49-diag-pentagon` classified the black interval before any
behaviour change:

```
bo1_loadscreen: set map='zombie_cod5_prototype' material='loadscreen_zombie_cod5_prototype' default=0 missing=0
bo1_loadscreen: frame conn=5 map='zombie_cod5_prototype' material='loadscreen_zombie_cod5_prototype' default=0 missing=0 wait=1
loading screen: first world frame ready
bo1_waitnames: hidden t=14672 sv=1701 host conn=10 hud=1 fade=0.99 names='CLIENT'
```

`sharedUiInfo.loadingScreen` is a **real** material (`default=0 missing=0`) from the first lookup on
both Nacht and the DLC map — the missing-stub theory is not the cause on these maps. The black shot
at 3–4 s is after `CA_ACTIVE` and under the SP intro fade (`Fade in ... 1250` = 500 ms hold + 750 ms
fade), when the connect menu is no longer painted. The two causes are therefore separate: a missing
localize entry for the header, and a post-progress fade gap.

`zombie_cod5_factory` (WaW DLC) hit an unrelated hidden-client GPU driver crash
(`nvd3dum.dll 0xC0000005`, report `20261128-115600-5383fe4-dirty-client`, exit 3) after the art had
resolved; BO1's `zombie_pentagon` was used as the DLC map for the remaining checks. This crash is
not one of the known ledger signatures (cscr_stringlist(142), com_constantconfigstrings(99),
r_image(225), ui_shared(817)).

## Root cause and fix

1. **Header** — `src/stringed/stringed_hooks.cpp`: new `bo1_loading_header` (bool, default 1, flags 0,
   registered in `SEH_InitLanguage`) guards `BO1_LoadingHeader()`. The helper accepts `MENU_INTEL`
   and `@MENU_INTEL`, logs **one** `bo1_loadingheader: pinned 'MENU_INTEL' ...` line, and returns the
   literal before `GetString()` / `DB_FindXAssetHeader()`. It is called at the top of
   `SE_GetString_FastFile`, `SEH_StringEd_GetString` and `SEH_SafeTranslateString`, so the UI text path
   (`UI_SafeTranslateString` -> `SEH_StringEd_GetString`) and the direct exe-string path both keep the
   exact literal even if a zone later provides a translation. No menu asset or fastfile was touched.

2. **Material retry** — `src/ui/ui_shared.cpp`: `UI_SetLoadingScreenMaterial` remembers the map in
   `s_loadingScreenMap` and delegates to `UI_UpdateLoadingScreenMaterial`, called every loading frame
   from `UI_DrawMapLevelshot`. The retry uses the same test as `Com_IsMissingMaterial`
   (`Material_IsDefault` **or** the asset database's `default` stub texture table, now non-static and
   declared in `common.h`); it logs `bo1_loadscreen: <map> resolved '<name>' (missing=0)` once per map
   load, or `bo1_loadscreen: <map> has no art yet; retrying each loading frame` when the zone has not
   streamed the art in. If a map genuinely has no art, the header/status stays visible instead of a
   bare black screen.

3. **Post-progress gap** — `src/cgame/cg_sp_hud.cpp`: the connect menu stops being painted at
   `CA_ACTIVE`, and `CG_SP_DrawScreenFade` then draws a black quad for ~1.25 s. A new
   `s_task49IntroFade` flag, set only by `CG_SP_ScreenFadeIn` at `CL_FirstSnapshot` (not by scripted
   `CG_SP_ScreenFade`), draws `sharedUiInfo.loadingScreen` as a full-screen `UI_DrawHandlePic` **after**
   the fade quad with `alpha = fade->alpha`, plus the literal `MENU_INTEL` and a short `LOADING...`
   status. The art cross-fades out as the world fades in, so there is no black-only frame between the
   last loading frame and the game. `src/qcommon/common.cpp` tracks `Com_MapLoadWaitingForFirstFrame`
   from load start to the first world frame (also on headless clients, which start no video).

No `bo1_clientCommands` or `bo1_testclient_*` switch was used on the playable headed host; the headed
input was real SendInput through `tools`' proven `task8-input.ps1` helper.

## Evidence

JPGs, all 800x600, in `docs\shots\` and in `%TEMP%\opencode\` (copies):

| file | source | shows |
|---|---|---|
| `task49-headed-nacht-loading.jpg` | headed Nacht, F12 at window+~2 s | comic art + header `MENU_INTEL` + waiting panel |
| `task49-headed-nacht-game.jpg` | headed Nacht, F12 at window+~8 s | first game frame |
| `task49-headed-dlc-noart.jpg` | headed DLC (`zombie_pentagon`) | black with header `MENU_INTEL` and a status tip before art arrives |
| `task49-headed-dlc-game.jpg` | headed DLC | first game frame |
| `task49-headless-nacht-loading.jpg` | headless `task49-fix-nacht` `bo1_2000.jpg` | loading art + exact header |
| `task49-headless-nacht-gap.jpg` | headless `bo1_3500.jpg` | former black gap now shows art + `MENU_INTEL` + `LOADING...` |
| `task49-headless-dlc-loading.jpg` / `task49-headless-dlc-gap.jpg` | headless `task49-fix-pentagon` | same on the DLC map |

Logs: `build\run\task49-{base,diag,fix}-*`, `build\run\task49-headed-*`,
`build\run\task49-mp-regress`, `build\run\task49-fe-quit`, `build\run\task49-{2pc,10p}-*`, plus the
saved `console-saved.log` / `headed.log` in each folder. Helpers:
`%TEMP%\opencode\t49-{byteedit,build,input,multi}.ps1`; headed input used the proven
`%TEMP%\opencode\task8-input.ps1`.

## Validation

| check | command / run | result |
|---|---|---|
| headless Nacht (1p) | `tools/headless.ps1 -Zombies -Client -ClientMode 800x600 -RunDir build\run\task49-fix-nacht -Commands "+set loc_warnings 1 +set bo1_loadscreen_debug 1 +set bo1_menudump connect +devmap zombie_cod5_prototype" -ShotsAtMs "1000 2000 3000 3500 4000 4500 5000 6000 8000" -AutoQuitMs 14000` | exit 0; **0** `MENU_INTEL` warnings (699 before); `bo1_loadingheader: pinned 'MENU_INTEL' ...` once; `bo1_loadscreen: zombie_cod5_prototype resolved 'loadscreen_zombie_cod5_prototype' (missing=0)`; `bo1_loadscreen: intro fade overlay art='loadscreen_zombie_cod5_prototype' alpha=1.00`; no 8,227 B black shot in the gap |
| headless DLC (1p) | same with `+devmap zombie_pentagon`, `build\run\task49-fix-pentagon` | exit 0; 0 `MENU_INTEL` warnings; `loadscreen_zombie_pentagon` resolved; overlay drawn; no black-only gap shot |
| headed 800x600 Nacht | `tools/headed.ps1 -Commands "+set loc_warnings 1 +set bo1_loadscreen_debug 1 +set bo1_autoquit 50000 +devmap zombie_cod5_prototype" -Mode 800x600` + `task8-input.ps1 -Action screenshots` (real SendInput, window focused via AppActivate/AttachThreadInput) | exit 0 after 61 s; header on the loading JPG reads exactly `MENU_INTEL`; `loading screen: showing the loading video`; `Fade in ... 1250`; overlay line; no `MENU_INTEL` warning; 0 device-loss lines |
| headed 800x600 DLC | same with `+devmap zombie_pentagon`, `build\run\task49-headed-dlc` | exit 0 after 53 s; header `MENU_INTEL` even in the early no-art shot; art resolves; first game frame captured |
| 2p | `build\run\task49-2pc-{host,joiner1}` (`+connect 127.0.0.1:29060`) | host and joiner exit 0; host log shows `Going from CS_FREE to CS_CONNECTED ... num 2`, `bo1_waitnames: 2 names`; no real `Com_ERROR`/assert (the matches are dvar names in config dumps) |
| 10p | `build\run\task49-10p-*` (host + 9 headless joiners) | host log `bo1_waitnames: 10 names`, 10 `Going from CS_FREE to CS_CONNECTED`; all 10 processes exit 0; 0 `MENU_INTEL` warnings and 0 device-loss lines; three joiners log the expected `Com_ERROR: Server Disconnected - Server quit` when the host autoquits first |
| MP regression | `tools/headless.ps1 -RunDir build\run\task49-mp-regress -Commands "+set bo1_zombies 0 +set loc_warnings 1 +devmap mp_mountain" -AutoQuitMs 12000` | exit 0; `Server: mp_mountain`; no `MENU_INTEL` warning; no device loss |
| front end + quit | `tools/headless.ps1 -Zombies -RunDir build\run\task49-fe-quit -Commands "+set bo1_skip_press_any_key 1 +wait 3000 +quit" -AutoQuitMs 9000` | exit 0; front-end zones load and unload, no device loss |

`WARNING: Could not translate` is **not** zero globally with `loc_warnings 1`: two unrelated,
pre-existing warnings remain (`@MENU_FILESHARE_MOSTRECENT` at boot and `WEAPON_DEFAULTWEAPON` on a
default weapon). `MENU_INTEL` warnings are zero on every fixed run; those other keys are outside
this task's scope.

## Limitations

- `zombie_cod5_factory` (WaW DLC) aborted the **hidden headless client** in `nvd3dum.dll` after the
  loading art resolved; BO1's DLC map `zombie_pentagon` was used for the full DLC validation. This is a
  harness/GPU-driver crash, not one of the known ledger signatures and not reproduced on the headed
  playable host.
- The exact RPN/localize asset still has no entry; the header is pinned by returning the literal, so
  a zone that later adds a translation will not change it (as the owner requested).
- No menu asset, fastfile or MP comparison run was changed; the heavy `task14-loading-screen` branch
  was not merged.
- The intro-fade overlay is cgame code gated to `CG_SP_ScreenFadeIn`; scripted fades are untouched.
  `bo1_loading_header 0` restores the stock translation path for `MENU_INTEL`.
