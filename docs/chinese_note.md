> **这是开发过程中的原始日志,不是整理过的文档。**
>
> 它按时间顺序记录了当时的尝试、猜测和错误结论,其中一部分**后来被证伪了**
> —— 保留原样是为了留下推理过程,不是因为每一句都还成立。
>
> 想看结论,请去 **[pitfalls-zh.md](pitfalls-zh.md)**(根因、修法、方法论)
> 和 **[REBUILD.md](REBUILD.md)**(从零重建)。那两份才是维护中的文档。
>
> 引用本文任何技术判断之前,先去那两份里对一遍。

---

# NOLF Chinese localization working notes

## 2026-07-19 - source recovery and Unicode bridge repair

- The active `Custom\\NOLF_CN_GDI.REZ` was treated as the authoritative stable
  package.  Its embedded `CSHELL.DLL` was extracted to
  `_work\\release_build\\CSHELL_from_active_rez.dll` and its SHA-256 is
  `D6D1B7EB34FB87299A6EB30555818508EFEF877B05C7B48CB64BA4C41472902E`.
  This exactly matches `_work\\release_build\\CSHELL_proven_reference.dll`.
- The recovered `cshell_proxy_smoke.cpp` had regressed to writing variable-size
  UTF-8 directly into `LoadStringA` buffers, plus an invisible trailing space.
  Those engine buffers are sized for short English strings and this caused
  corruption such as the extra trailing `E` visible in menu items.
- Recovered source now uses its surviving compact four-byte Unicode token map:
  `LoadStringA` returns a token and the existing hooked GDI measure/draw paths
  expand it to the original Unicode text.  No active game package was replaced.
- Next artifact must be a separately named test REZ, built and validated before
  changing `Custom\\NOLF_CN_GDI.REZ`.

## 2026-07-19 - packaging helper compatibility

- `rez_replace.py` printed one Chinese status label.  In the CP932 command
  console this raised `UnicodeEncodeError` before the test package was written.
  Both status labels are now ASCII only; packaging behaviour is otherwise
  unchanged.  The first independently named test package was successfully
  written and its embedded DLL hash matches the rebuilt token-recovery DLL.

## 2026-07-19 - isolated recovery launcher

- Added a build-only `NOLF_LAUNCH_TOKEN_RECOVERY_TEST` switch to the launcher
  source.  When enabled it loads `Custom\\NOLF_CN_GDI_TOKEN_RECOVERY_TEST.REZ`;
  normal launchers still load the stable `Custom\\NOLF_CN_GDI.REZ`.  This keeps
  source recovery tests from overwriting or changing the stable patch.
- The first test-launcher compile exposed a missing `user32.lib` linker input
  for its display/DPI APIs.  This was a build-only failure; the game was not
  started and no release files were changed.
- Rebuilt the isolated launcher with `user32.lib`; its non-launching `--probe`
  check exits successfully.  Test entry point:
  `Test NOLF Chinese Token Recovery (1080p Fullscreen).exe`.
- Candidate package:
  `Custom\\NOLF_CN_GDI_TOKEN_RECOVERY_TEST.REZ`, containing a rebuilt
  `CSHELL.DLL` whose SHA-256 is
  `42D8172765C94E5A289B308D2ED7C3D13B20880C6D286802B8D6B989B59E8D4B`.

## 2026-07-19 - token format correction and windowed recovery test

- The first recovery test proved that four binary ESC tokens are not accepted
  by all CShell menu paths: they were displayed as CP932 garbage.  Stable GDI
  diagnostics previously showed the compatible printable token form
  `~0012~`; the recovered bridge now emits and parses six-byte `~FFFF~`
  tokens instead.
- The next recovery launcher is built with `NOLF_LAUNCH_WINDOWED=1`: it keeps
  the game at 1920x1080 windowed and relies on Windows scaling, avoiding
  exclusive fullscreen.
- Rebuilt the isolated test package with the printable-token DLL
  (`35D5D1BA6A97932049630BCB0A56BD029DBC230151CBE36C5C517EC4CDCD9370`) and
  verified the new windowed test launcher with `--probe`.  The authoritative
  `Custom\\NOLF_CN_GDI.REZ` remains unchanged.

## 2026-07-19 - multiline resource handling

- Confirmed from the active CRES resources that mission briefing strings use
  real UTF-16 line-feed characters, not literal `\\n` text.  A whole-resource
  token bypasses the engine's normal pre-split path, so `TextOutW` received the
  controls directly and displayed the whole briefing as one line.
- Added explicit CR, LF, CRLF and U+2028 splitting to token measurement and
  rendering.  Each physical line now has its own cached GDI draw and line
  height, preserving blank lines and paragraph breaks.

## 2026-07-19 - formatted resource strings

- Strings containing NOLF `FormatString` markers such as `%1!d!` or `%1!s!`
  must not be replaced with an opaque token before the engine sees them.
  The recovered proxy now leaves only these format-bearing resources in UTF-8
  for the engine formatter; all ordinary Chinese resources retain the safe
  printable-token path.  The GDI hooks then decode the formatter's UTF-8
  result for drawing.
- Rebuilt the same isolated test REZ with newline and format-marker handling;
  its embedded DLL is `CSHELL_ascii_token_controls.dll` with SHA-256
  `F5A0A514CCD526F9F5C38FA51BA13945B571CD5225221AD27AE5277DC2AB3F8A`.

## 2026-07-19 - preserve layout controls in the bridge

- Manual multiline drawing split text correctly but drew subsequent lines
  outside the original UI control's clip rectangle.  The bridge now tokenizes
  individual non-empty lines while retaining the original CR, LF or CRLF bytes
  between them.  This returns row layout, clipping and blank-line handling to
  the game's own UI code.
- Rebuilt the isolated test REZ with `CSHELL_line_token_bridge.dll`
  (`EB92391F47D1C0639BA33CECA591900C04DAA7CA2ECF60DD49242ACF9FE42A37`).

## 2026-07-19 - subtitle clipping and weight tuning

- Increased the engine-facing right-side text extent reserve from 4 to 12
  logical pixels.  This leaves the subtitle control enough clip space for the
  final CJK glyph on long lower-left cinematic captions.
- Reduced only legacy bold requests from weight 700 to 600.  Normal 400-weight
  text is unchanged, so the subtitle and menu strokes become one step lighter
  without making ordinary UI text thin.
- Rebuilt only the isolated token-recovery test package.  Its embedded DLL is
  `CSHELL_subtitle_extent_weight.dll`
  (`E586B0A73CF1564FA2314CCEE239F6FCA9620DB571657CA34300405044149422`), and
  `Custom\\NOLF_CN_GDI_TOKEN_RECOVERY_TEST.REZ` now has SHA-256
  `9F128868B2E22865783EF85CF8EB03A632E5D3FE11A68AB65C31343E4B8AB0FE`.
  The stable `Custom\\NOLF_CN_GDI.REZ` was not changed.

## 2026-07-19 - formatted strings and CJK typography pass

- Fixed the remaining ANSI/UTF-8 boundary in `FormatString` resources.  A
  translated template containing `%1!s!`, `%2!d!`, and similar NOLF markers
  is now emitted as compact printable tokens for its Chinese literal pieces,
  with the placeholder bytes left intact for the original formatter.  This
  prevents the formatter from corrupting multibyte UTF-8 near dynamic values
  such as mission time, ratings, pickup notices, and end-of-mission stats.
- Adjusted only the proxy font presentation: legacy condensed width is widened
  by 10 percent and all CJK text now selects the bundled regular weight
  instead of the notably heavier bold outline.  Font height and UI controls
  remain game-owned, so this does not resize dialogue panels.
- Rebuilt only `Custom\\NOLF_CN_GDI_TOKEN_RECOVERY_TEST.REZ` with
  `CSHELL_format_bridge_typography.dll`
  (`29F1D620B8AB73F70D3E35634F76716A14284317EF1B6C8C0EE4739073A0B24D`).
  The test REZ SHA-256 is
  `B4B063EA581185DD6D790B0260CA5B7C721E45CD8693250C01D10B8E18A50859`;
  stable `Custom\\NOLF_CN_GDI.REZ` remains unchanged.

## 2026-07-19 - long HUD objective clip reserve

- Increased the engine-facing right text extent reserve from 12 to 28 logical
  pixels.  The upper-left objective HUD has a stricter text clip rectangle
  than the menu and cinematic controls; the added invisible width preserves
  the final glyph in long translated objectives without moving their origin.
- Rebuilt only the isolated test REZ with `CSHELL_hud_extent.dll`
  (`98903EAE57ACEE04EB3050809235D4852732E405457438E1E08CB27A5FE141F3`).
  The new test REZ SHA-256 is
  `15F41D29B5BD21DB3C24CF7897910A8B1002DA56D7C83971FD8923A192DB4779`;
  stable `Custom\\NOLF_CN_GDI.REZ` was not changed.

## 2026-07-19 - HUD proxy bitmap right edge

- The wider engine extent alone did not correct the upper-left objective's
  final glyph because the proxy bitmap itself retained only 6 pixels after the
  GDI advance.  Enlarged that internal transparent right padding to 24 pixels
  so the source DIB retains a glyph's final painted stroke before it is blitted
  into the HUD clip rectangle.
- Rebuilt only the isolated test REZ with `CSHELL_hud_bitmap_padding.dll`
  (`E0DED61175BDB379A9DA835E57851ED7E5DFE2EA02A94C3F50A0E457D9BA020A`).
  The test REZ SHA-256 is
  `7C96D3C6458E2B2281ED4A17145E43AB2A50DE626942DB2306617FE15713FDB0`;
  stable `Custom\\NOLF_CN_GDI.REZ` was not changed.

## 2026-07-19 - source-only recovery backup prepared

- Prepared `C:\\Games\\NOLF\\NOLF_CN_Source_Backup` for public source backup.
  It contains the current proxy and launcher sources, proxy export definition,
  REZ replacement helper, reproducible isolated-test build scripts, this note,
  and recovery documentation.
- The source backup deliberately excludes game executables, REZ archives,
  compiled DLL/EXE output, runtime logs, and bundled OTF files.  No stable or
  test game package was modified while preparing the backup folder.

## 2026-07-19 - source backup build verified

- Ran `tools\build_token_test.cmd` and `tools\build_test_launcher.cmd` against
  `C:\Games\NOLF`. Both x86 build steps completed and regenerated only the
  isolated token-recovery test REZ and its 1080p windowed test launcher.
  Stable `Custom\NOLF_CN_GDI.REZ` was not changed.

## 2026-07-19 - story text recovery audit

- Verified that the current Chinese story/UI strings were not lost with the
  deleted build workspace: they remain as UTF-16 resources in the `CRES`
  entry inside `Custom\NOLF_CN_GDI.REZ` (for example, `单人游戏`,
  `任务简报`, and the long objective text were found there). The rebuilt
  `CSHELL` proxy supplies Unicode rendering only; it is not the translation
  database. A future editable workflow should extract, edit, and reinsert a
  copied `CRES` resource, never hex-edit the live REZ or overwrite the stable
  package while testing.

## 2026-07-19 - editable EN/ZH text workspace

- Added a recoverable text workflow: `CRES` string tables can now be extracted
  from the original English and stable Chinese REZ files, exported as
  `translations\NOLF_en_zh.json`, edited, then written into a copied CRES with
  Windows resource APIs.
- Exported 5,602 English/Chinese pairs and verified a no-edit round trip: the
  CRES re-exported from the edited test package exactly matches the source JSON
  entry list. Added a separate `NOLF_CN_GDI_TEXT_TEST.REZ` and 1080p windowed
  text-test launcher; the stable GDI REZ SHA-256 remains
  `4E78B8449FF0F99E485737D43FE4C1FFD70DEF829245692ABED69CF958AE0AC3`.
- Rewrote the public source-backup README in Chinese, documenting editing
  rules, rebuild commands, and excluded game assets.

## 2026-07-19 - TSV text-table workflow

- Converted the editable public translation table to UTF-8-with-BOM TSV for
  spreadsheet editing. `NOLF_en_zh.tsv` retains all 5,602 ID/language/English/
  Chinese rows, while literal newlines, tabs and backslashes are represented
  as `\n`, `\t` and `\\` so one game string always remains one spreadsheet row.
- The export/import utility and isolated text-test builder now use the TSV as
  the default; JSON remains a local ignored compatibility format only.

## 2026-07-19 - TSV quote compatibility

- Fixed the TSV emitter and reader to use standards-compliant tab-delimited
  CSV quoting. English strings such as `"H.A.R.M. vs. UNITY" only` are now
  emitted with doubled quote characters, preventing spreadsheet import errors
  such as "Trailing quote on quoted field is malformed".
- Refreshed the TSV after the fix and saved the pre-fix local copy under the
  ignored `NOLF_CN_Source_Backup\build` folder. Strict CSV parsing and a full
  5,602-row TSV -> CRES -> TSV round trip both passed; the stable package was
  not modified.

## 2026-07-21 - Final TSV import preparation

- Validated the completed 5,602-row TSV, then corrected three accidental
  `\m` sequences (IDs 11310, 11378, and 11639) to the intended `\n` line
  breaks. The importer now rejects invalid backslash escapes with a TSV line
  number instead of silently writing them into the game text.

## 2026-07-21 - Final-test launcher HD auto detection

- Updated the final text-test launcher to use 1080p windowed mode and detect
  installed HD packages automatically: a complete X4 set takes priority, then
  a complete X2 set, otherwise the ordinary non-HD game starts. Partial packs
  are intentionally ignored to avoid missing-texture launches.

## 2026-07-21 - 16:9 DPI-safe windowed fit

- Added a windowed 16:9 fitting mode for the final test launcher. It uses the
  DPI-virtualized logical desktop size, so 4K at 200% remains 1920x1080 while
  a 2880x1800 laptop at 200% becomes 1440x810 with letterboxing instead of a
  cropped 1920x1080 surface.

## 2026-07-21 - Universal borderless 16:9 launcher

- Replaced the ordinary visible window with a DPI-virtualized black backdrop
  and a centered, borderless 16:9 LithTech window. The same launcher now fills
  16:9 displays, letterboxes 16:10 displays, and pillarboxes 21:9/32:9
  displays without exposing the desktop, stretching, or cropping the game.
- Added the required `gdi32.lib` link dependency for the black backdrop and
  rebuilt `Test NOLF Chinese Text Editing (1080p Windowed).exe` successfully.
- Fixed the launcher wait path to pump its Windows message queue while the
  game runs. This prevents Windows marking the black letterbox host as hung;
  also removed all remaining extended window-frame styles from the LithTech
  game window.

## 2026-07-21 - Unified right-edge text safety margin

- Increased the GDI proxy's right-side bitmap and engine-layout safety bands
  so the final Chinese glyph or punctuation is not sheared in mission cards,
  difficulty descriptions, mission selection text, or top-left objectives.
- The text-test package build now recompiles and embeds the current CSHELL
  proxy automatically, so its behavior matches the edited source rather than
  testing an older DLL copied from the stable package.

## 2026-07-21 - Physical-resolution 16:9 windowed test launcher

- Added a separate text-test launcher that opts into real physical display
  pixels, detects the current monitor size, fits a 16:9 surface inside it with
  black bars as needed, and retains automatic X4/X2 HD-pack detection. It is
  isolated from the existing DPI-virtualized 1080p launcher for comparison.

## 2026-07-21 - Isolated GDI-to-GPU bridge capability probe

- Added an experimental, separately packaged D3D7 bridge to the CSHELL proxy.
  It reuses the existing GDI proxy startup path, arms `d3d.ren`'s
  `DirectDrawCreateEx` import, follows `IDirectDraw7 -> IDirect3D7 ->
  CreateDevice`, and hooks `IDirect3DDevice7::EndScene`.
- Phase 1 deliberately leaves every production GDI Chinese draw untouched and
  only uploads/draws one small Chinese D3D7 texture marker. This tests device
  discovery, texture upload, final-frame ordering, and scene/device rebuilds
  without risking the stable package or text layout.
- Built the isolated package `Custom\NOLF_CN_GDI_GPU_BRIDGE_TEST.REZ` and the
  auto-HD, 1080p 16:9 windowed launcher
  `Test NOLF GPU Chinese Bridge Probe (1080p Windowed).exe`. The normal test
  package and stable `NOLF_CN_GDI.REZ` are not modified by this experiment.

## 2026-07-21 - GPU bridge probe state-isolation correction

- The first live probe leaked legacy D3D7 fixed-function state into NOLF's
  next draw batches, producing corrupted world geometry. The experimental
  probe now captures and reapplies a complete `D3DSBT_ALL` state block around
  its one marker draw, with the former narrow manual restore retained only as
  a driver-compatibility fallback.
- Rebuilt only `NOLF_CN_GDI_GPU_BRIDGE_TEST.REZ` and its matching launcher.
  The stable package and ordinary text-test package remain unchanged.

## 2026-07-21 - GPU bridge experiment paused before draw injection

- Full D3D7 state-block restoration did not prevent scene corruption on the
  actual NOLF `d3d.ren` renderer. The fault is therefore the injected
  `DrawPrimitive` path itself, not the current Chinese text resources.
- Disabled the probe's texture creation and all GPU draw/state changes. The
  experimental package now only observes D3D7 device/EndScene lifecycle in
  its log; it cannot alter game graphics. Do not treat this as a usable GPU
  backend or a performance improvement.

## 2026-07-21 - DirectDraw proxy architecture probe (no-draw)

- Added DDrawCompat as a **reference-only** third-party checkout under
  `NOLF_CN_Source_Backup\third_party\DDrawCompat` (0BSD). It is not copied
  into the game directory and is not combined with the existing GDI proxy.
- Verified with `link /dump /imports` that NOLF's `d3d.ren` imports only
  `DirectDrawCreate`, `DirectDrawCreateEx`, and `DirectDrawEnumerateA` from
  `ddraw.dll`.
- Added `ddraw_forward_probe.cpp`: a minimal 32-bit local `ddraw.dll` that
  forwards exactly those three exports into the real Windows system DLL.
  It does not wrap COM objects, alter a surface/device, or issue any draw.
- Built the isolated launcher `Test NOLF DDraw Forward Probe (1080p Windowed).exe`.
  It temporarily stages the probe only while `lithtech.exe` runs and removes
  it on game exit; it refuses to overwrite any pre-existing game-local
  `ddraw.dll`. The stable REZ, normal GDI DLL, and ordinary launchers are
  unchanged.

## 2026-07-21 - DirectDraw probe: d3dim700 dynamic export correction

- The first forward-probe test revealed that `d3dim700.dll` dynamically
  resolves `AcquireDDThreadLock` from the local `ddraw.dll`; this dependency
  is absent from `d3d.ren`'s static import list and initially caused the
  missing-entry-point dialog.
- Added zero-draw forwards for `AcquireDDThreadLock` and
  `ReleaseDDThreadLock`, rebuilt the probe DLL, and verified both names in
  its x86 export table. No stable game files were changed.
- Corrected the probe log writer to emit real CRLF line endings instead of
  literal `\\r\\n` characters; the next run appends readable lines.

## 2026-07-21 - DirectDraw probe: complete Windows export forward set

- A second `d3dim700.dll` loader dialog exposed another dynamically resolved
  private export: `DDInternalUnlock`. This confirms that forwarding only
  NOLF's visible imports is insufficient for a local `ddraw.dll` proxy.
- Rebuilt the isolated probe with the complete 22-name export set from the
  installed 32-bit Windows `ddraw.dll`, including `DDInternalLock`,
  `DDInternalUnlock`, `CompleteCreateSysmemSurface`, `D3DParseUnknownCommand`
  and the other private helpers.
- Public DirectDraw APIs are type-forwarded after loading the real system DLL.
  Undocumented helper exports use x86 jump thunks, preserving their unknown
  original call signatures and stack cleanup. This remains zero-draw and does
  not modify the stable GDI Chinese DLL or any REZ package.

## 2026-07-21 - DirectDraw device-wrapper trace (stage 2, zero draw)

- Added a separate `Test NOLF DDraw Device Trace (1080p Windowed).exe` and
  `build_ddraw_device_trace.cmd`; it stages a distinct temporary probe DLL,
  so the stable launchers and the stage-1 forward probe are unchanged.
- This probe clones only the vtables of the created `IDirectDraw7`,
  `IDirect3D7`, and `IDirect3DDevice7` objects. It records the device creation
  chain and aggregates the game's own `DrawPrimitive` and
  `DrawIndexedPrimitive` calls once per 600 frames.
- It submits no geometry, creates no texture, alters no D3D state, and does
  not feed text through this path. Performance therefore is expected to match
  the GDI version at this stage; the purpose is selecting a safe GPU renderer
  insertion point before implementing one.

## 2026-07-21 - Device-trace compatibility rollback

- Live testing showed that cloning the `IDirect3DDevice7` vtable causes NOLF
  to terminate immediately after device creation, despite the hooks only
  forwarding calls. The trace launcher now stops at device discovery and
  leaves the newly created device entirely unmodified.
- Rebuilt only `Test NOLF DDraw Device Trace (1080p Windowed).exe` and its
  isolated temporary `ddraw.dll`. This is a safe architecture probe, not a
  performance patch; actual Chinese rendering remains the stable GDI path.

## 2026-07-21 - Device-discovery verification

- The compatibility-safe trace was run successfully. It observed two complete
  `IDirectDraw7 -> IDirect3D7 -> IDirect3DDevice7` creation chains, which is
  consistent with NOLF recreating the D3D device during startup.
- No further vtable replacement will be used for this renderer. Any GPU text
  experiment beyond this point must use explicit COM object wrappers that keep
  D3DIM700's original device vtable untouched.

## 2026-07-21 - D3D factory COM-wrapper pass-through (stage 3, zero draw)

- Added `Test NOLF DDraw Factory Wrapper (1080p Windowed).exe` and
  `build_ddraw_factory_wrapper.cmd`. It stages a separate temporary `ddraw.dll`;
  the stable GDI package, normal launchers, and REZ files are untouched.
- Unlike the rejected stage-2 device vtable copy, this build uses explicit C++
  COM wrappers for `IDirectDraw7` and `IDirect3D7`, with reference counting and
  `QueryInterface` forwarding. The created `IDirect3DDevice7` is deliberately
  returned as the original raw object for this first compatibility pass.
- The wrapper submits no text or geometry, changes no Direct3D state, and makes
  no GDI changes. It is only a safety checkpoint for a later device-wrapper
  renderer; visual output and performance should match the current GDI build.

## 2026-07-21 - D3DDevice7 COM-wrapper trace (stage 4, zero draw)

- Added `Test NOLF DDraw Device COM Wrapper (1080p Windowed).exe` and
  `build_ddraw_device_wrapper.cmd`, again with its own temporary proxy DLL.
- This replaces the returned `IDirect3DDevice7` with an explicit COM forwarding
  object that implements all Device7 methods. It is fundamentally different
  from the rejected copied-vtable hook: D3DIM700's original device vtable and
  object memory remain untouched.
- The only instrumentation is a once-per-600-frame aggregate of NOLF's own
  `DrawPrimitive` / `DrawIndexedPrimitive` calls from `EndScene`. The wrapper
  creates no texture or surface, submits no geometry, and changes no D3D/GDI
  state. A live compatibility run is required before any rendering work here.

## 2026-07-21 - D3DDevice7 pre-EndScene state-block marker (stage 5)

- Added `Test NOLF DDraw Device Marker (1080p Windowed).exe` and its isolated
  build script/proxy DLL. This is not part of the normal launch path.
- The test renders only a small solid magenta rectangle at the top-left, before
  NOLF's original `EndScene` call while the scene is still active. It captures
  the full D3D7 state block immediately before the draw and applies it again
  before forwarding to the original `EndScene`.
- This directly tests the two failure causes of the earlier overlay attempt:
  drawing after the scene had ended and incomplete manual state restoration.
  It still allocates no text texture and does not change the stable GDI build.

## 2026-07-21 - D3DDevice7 static GPU Chinese texture proof (stage 6)

- Added `Test NOLF DDraw GPU Text Texture (1080p Windowed).exe` and
  `build_ddraw_device_texture.cmd`. Like all previous probes it temporarily
  stages its own `ddraw.dll`, then removes it when the game exits.
- The probe creates one 320x64 GDI bitmap only once, uploads it as a D3D7
  texture, and draws the resulting static Chinese text before NOLF's original
  `EndScene`. It captures and restores the complete D3D7 state block around
  every draw; no game text, REZ file, stable GDI proxy, or normal launcher is
  changed.
- This is a compatibility proof for a true GPU text path, not a replacement
  Chinese renderer yet. A successful run must show a blue top-left label with
  `GPU 中文纹理测试`, keep the world intact, and leave no root `ddraw.dll` after exit.

### 2026-07-21 correction: texture creation timing

- The first live texture run reported `D3DERR_SCENE_END_FAILED` (`0x887602FB`)
  from NOLF's original `EndScene` on every frame. The red marker test did not
  have this failure, so the static texture allocation/lock inside an already
  active scene was identified as the unsafe operation.
- The same isolated launcher now creates, uploads, and `PreLoad`s its immutable
  text texture from the wrapper's `BeginScene` path, before NOLF opens the real
  scene. The `EndScene` path only binds and draws the pre-existing texture,
  then restores the full state block. This remains experimental and does not
  alter the normal GDI package.

### 2026-07-21 - D3DDevice7 texture resource-only isolation (stage 7)

- The revised stage-6 texture probe still returned `0x887602FB` from NOLF's
  original `EndScene` on every frame, so moving allocation to `BeginScene` was
  not sufficient. The static texture path must not be used as a renderer yet.
- Added `Test NOLF DDraw Texture Resource Probe (1080p Windowed).exe` and
  `build_ddraw_texture_resource_probe.cmd`. It creates, uploads, and preloads
  the same 320x64 Chinese texture before `BeginScene`, but deliberately never
  binds it, changes D3D state, or submits any primitive. This narrows the next
  live result to texture-resource creation versus texture binding/drawing.
- The launcher is isolated: it temporarily stages only its own experimental
  `ddraw.dll` and deletes it after the game exits. It does not modify the
  stable GDI proxy, text REZ, normal launchers, or game files.

### 2026-07-21 - D3DDevice7 texture bind-only isolation (stage 8)

- Stage 7 was played successfully: it created and preloaded the test texture
  while every logged original `EndScene` returned `0x00000000`. Texture
  allocation/upload is therefore compatible with this D3D7 path.
- Added `Test NOLF DDraw Texture Bind Probe (1080p Windowed).exe` and
  `build_ddraw_texture_bind_probe.cmd`. It captures the game's complete D3D7
  state, calls only `SetTexture(0, testTexture)`, restores the state block, and
  then forwards the original `EndScene`. It changes no texture-stage state and
  submits no geometry. The result isolates texture binding from textured draw
  setup and is not a normal game renderer.

### 2026-07-21 - D3DDevice7 texture UV geometry isolation (stage 9)

- The stage-8 live log showed one original `EndScene` return of
  `0x887602FB` immediately after the first transient texture bind, followed by
  long normal operation with `0x00000000`; the user observed no visible damage.
  Texture binding is therefore not completely inert at first use, but is not
  the source of the persistent stage-6 corruption by itself.
- Added `Test NOLF DDraw Texture UV Geometry Probe (1080p Windowed).exe` and
  `build_ddraw_texture_uv_geometry_probe.cmd`. It creates/preloads the same
  texture, binds it, and submits a small top-left `TEX1` rectangle, but forces
  the color and alpha stages to use vertex diffuse color. It should display a
  solid magenta rectangle and must not sample the texture, set sampler filters,
  or use texture alpha. This isolates textured vertex geometry from actual
  texture sampling.

### 2026-07-21 - D3DDevice7 TEX1 geometry result (stage 9)

- The stage-9 live test was not playable: its `TEX1` rectangle caused the
  original D3D7 `EndScene` to return `0x887602FB` continuously from frame 1,
  corrupting the rendered scene. Because texture sampling had been disabled,
  this isolates the incompatibility to injected textured vertex geometry/state
  on this NOLF D3D7 path, not to the Chinese bitmap itself.
- This probe remains diagnostic only and must not be used as a renderer or as a
  normal launcher. The stable GDI package remains unchanged.

### 2026-07-21 - DirectDraw render-target Blt isolation (stage 10)

- Added `Test NOLF DDraw Surface Blt Probe (1080p Windowed).exe` and
  `build_ddraw_surface_blt_probe.cmd`. It prepares the same fixed 320x64 test
  source before a scene begins, then, after the game has called its own
  `EndScene`, obtains the render-target surface and calls `IDirectDrawSurface7::Blt`.
- Unlike stage 9, this path never calls `SetTexture`, changes D3D7 render state,
  or submits D3D vertices. It is a fixed opaque-block safety test only; a clean
  result would justify exploring a surface-copy overlay, not claim that GPU
  Chinese rendering has been completed.

### 2026-07-21 - DirectDraw render-target Blt result and ColorKey test (stage 11)

- Stage 10 was stable in a long live run: the fixed opaque block was visible,
  all sampled original `EndScene` returns after initialization were
  `0x00000000`, and the game world remained intact. A post-scene DirectDraw
  surface copy is therefore viable on this driver path.
- Added `Test NOLF DDraw Surface Blt ColorKey Probe (1080p Windowed).exe` and
  `build_ddraw_surface_blt_colorkey_probe.cmd`. It uses the same post-EndScene
  `IDirectDrawSurface7::Blt`, but creates black-backed Chinese glyphs and sets
  black as the source color key. The expected visible result is only the text
  `GPU 中文透明 Blt 测试`, without the opaque rectangle; it still never changes
  D3D7 device state or submits injected geometry.

### 2026-07-21 - ColorKey result and alpha capability test (stage 12)

- The stage-11 runtime log reported `0x80004001` (`E_NOTIMPL`) from the
  `DDBLT_KEYSRC` call itself. The missing top-left text is therefore not a
  text-generation or black-key mismatch: this render target does not implement
  source-colour-key Blt. Retrying another key colour would not change that.
- Added `Test NOLF DDraw Surface Blt Alpha Probe (1080p Windowed).exe` and
  `build_ddraw_surface_blt_alpha_probe.cmd`. It keeps the stable post-EndScene
  surface-copy route but uses `DDBLT_ALPHASRCCONSTOVERRIDE` with constant alpha
  128. Expected result: the same 320x64 blue Chinese test block at roughly
  50% opacity. This is only a capability check and does not alter the stable
  GDI release.
### 2026-07-21 - GPU 逐像素透明字形层（阶段 13）

- 已从固定的半透明色块进入实际文字合成路径：测试层先用 GDI 生成字形覆盖率，再转换为背景 Alpha=0、字形带覆盖率 Alpha 的 32 位 ARGB 源图。
- 新增 `Test NOLF GPU Chinese Glyph Alpha (1080p Windowed).exe` 与 `NOLF_CN_Source_Backup\tools\build_gpu_chinese_glyph_alpha.cmd`。该版本只在原始 `EndScene` 完成后通过 DirectDraw `Blt` + `DDBLT_ALPHASRC` 贴图，不改动 D3D7 渲染状态，也不提交额外几何体。
- 此阶段用于验证真正 GPU 中文合成所需的逐像素透明能力；稳定后下一步将把固定测试字替换为 CSHELL 已翻译文本的运行队列与缓存。

### 2026-07-21 - 阶段 13 资源隔离修正

- 首次逐像素 Alpha 运行会破坏场景纹理。日志显示 Blt 本身成功；问题来自测试源面同时标记为 `DDSCAPS_TEXTURE` 并执行 `IDirect3DDevice7::PreLoad`，它进入了 LithTech 的 D3D7 纹理资源管理路径。
- 已改为 `DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY` 的独立 Blt 源面，并移除 `PreLoad`。它不再是 D3D 纹理，也不会参与游戏贴图的迁移或逐出。

### 2026-07-21 - 阶段 14：不依赖 Alpha 的透明字形 Blt

- 本机 DirectDraw 驱动对 `DDBLT_ALPHASRC` 返回成功但没有实际应用逐像素 Alpha，所有源像素被当作不透明复制，因此阶段 13 会显示整块白色矩形。
- 已把同一测试程序改为两次 `DDBLT_ROP`：先以黑字白底掩码执行 `SRCAND`，再以白字黑底字形执行 `SRCPAINT`，等价于 `(目标 AND 掩码) OR 字形`。该路径不依赖色键、Alpha 或 D3D 状态。
- 当前为二值透明字形兼容性验证；稳定 GDI 版未作改动。若驱动不支持这两个 ROP，将停止继续在该 DirectDraw 后处理路线叠加功能。

### 2026-07-21 - GPU 绘制路线封存

- 运行阶段 14 后，左上角没有任何有效字形输出，证实该驱动路径的 ROP 合成同样不能作为可靠透明文字方案。
- 已将所有 DDraw/GPU 探针源码、构建脚本、构建目录、试验 EXE、日志和中间产物封存到 `NOLF_CN_Source_Backup\archive\gpu_render_experiments_2026-07-21`；没有删除资料。
- 稳定 GDI 代理源码、汉化 DLL、翻译文本与正式启动器保持原位。后续中文修复以 GDI 版为基线；GPU 路线仅在将来具备完整设备包装实现条件时再恢复。

### 2026-07-21 - GDI 汉化正式版封包

- 以稳定的 GDI 代理 `src\cshell_proxy_smoke.cpp` 为正式版基线，已将 `translations\NOLF_en_zh.tsv` 的最新文本全量导入 `Custom\NOLF_CN_GDI.REZ`。
- 导入后由 CRES 反导出校验：TSV 与正式包均为 5,602 条双语字符串，缺失 0 条、内容差异 0 条。
- 根目录生成两个正式启动器：`NOLF Chinese - 1080p Windowed Fullscreen Auto HD.exe`（1080P 渲染）和 `NOLF Chinese - Native Resolution Windowed Fullscreen Auto HD.exe`（物理屏幕分辨率渲染）。两者均为无边框窗口化全屏、保持 16:9；21:9、32:9、16:10 屏幕以黑边适配，不拉伸、不裁切。
- 两个启动器都自动检测 `Custom` 下完整的高清包：完整 X4（COMMON1/2、TEX1-4、FIX）优先；否则使用完整 X2（COMMON、TEX1-2、FIX）；不完整或未安装高清包时自动启动普通版。X4 与 X2 同时存在时优先 X4。
- 新增正式构建脚本 `NOLF_CN_Source_Backup\tools\build_release_package.cmd` 和 `build_release_launchers.cmd`；已让脚本将对象文件输出到 `build`，不再在游戏根目录遗留编译残留。
- 已将正式版前的测试启动器、测试 REZ、旧测试构建脚本、旧中间构建文件和导入前备份包归档到 `NOLF_CN_Source_Backup\archive\pre_release_gdi_2026-07-21`，并写入归档说明；当前活动文件未移动。

### 2026-07-21 - GDI 弹窗布局测量修正

- 修正 `src\cshell_proxy_smoke.cpp` 中 `GetTextExtentPoint32A` 代理的右侧布局余量：由 80 像素降为 12 像素。
- 原 80 像素余量原本用于避免中文末字被 LithTech 裁切，但它同时被游戏用于确认框的居中计算和尺寸计算，导致中文提示偏左、确认框异常放大。
- 代理位图自身保留的 96 像素透明尾部不变；仅缩小回传给游戏布局系统的安全边距，以兼顾末字防裁切和正常的弹窗尺寸。
- 已重新构建并部署活动正式包 `Custom\NOLF_CN_GDI.REZ`。

### 2026-07-21 - GDI 超长中文提示自动换行

- 确认框异常放大的根因不是尾部留白，而是 LithTech 直接用代理回传的单行文字宽度推导整个弹窗尺寸；较长中文提示会把该宽度撑得远大于原英文。
- 代理现在会对超过 40 个可见字符的逻辑段落按安全宽度自动分行，并在 `GetTextExtentPoint32A` 测量、超采样绘制和备用 `TextOutW` 绘制中共用同一组分行结果；已有的 `CR`、`LF`、`CRLF` 和 `U+2028` 手动换行仍会保留。
- 这项修改针对性能页音频滤波确认等长提示，目标是收窄异常的大弹窗，同时保持实际文字行数与游戏布局报告一致。

### 2026-07-22 - GDI 提示框、单行字幕与调试控制台最终修正（已实机验证）

- 没有改动任何翻译文本。硬件光标确认提示保留原译文（37 个可见字符）。
- 自动换行阈值由 40 调整为 36；确认框行宽固定为 520 逻辑像素。末尾为 `?` 或 `？` 的长确认提示即使在测量阶段带有一行高裁剪区，也强制使用确认框换行路径，因此硬件光标确认框与音频滤波确认框会正常收窄。
- 固定单行高的 HUD／字幕控件不自动拆行，而是向引擎回报完整单行宽度；这修正了训练提示第二行在游戏裁剪区中不可见的问题。
- 调试控制台的 ANSI 诊断行实际由 72 像素 `NCN01` 字体写入纹理，但控制台仍以旧 16 像素行距推进，因而发生重叠。`DrawCompactConsoleText` 仅在该 68--76 像素 ANSI 路径中临时选用 32 像素紧凑字体；Unicode 中文 UI 与 Modernizer 版本标签不受影响。
- 已重新构建并实机验证 `Custom\NOLF_CN_GDI.REZ`；该单一 REZ 文件即为应放入汉化补丁包的文件。
### 2026-07-22 - 左下角任务日期／地点卡片与载入画面字距尝试（已回退）

- 没有改动翻译文本。首关地点卡片仍使用 ID 6011：`1967年9月11日晚9:30\n苏联西伯利亚，伊尔库茨克以外10英里`。
- 第一版只增加 28 像素测量余量，实机确认无法突破地点行的旧英文裁剪框，已废弃该单独方案。
- 后续“整卡 Unicode token＋解除裁剪”的实机结果会让地点第二行消失；`72x32` 载入标题字体的 120% 横向放宽也会令载入画面文字消失。两项实现均不兼容，已全部回退。
- 当前活动包恢复到上述尝试前的已验证版本：地点第二行与载入画面文字均正常显示；不会将这次失败实现放入发布包。

### 2026-07-22 - 左下角地点行独立裁剪修正（待实机确认）

- 不改动 TSV 译文，也不再合并任务卡片的两行 token；游戏仍负责原有的日期／地点换行，因此保持第一行、第二行和载入画面的既有显示流程。
- 对首行为“月／日＋时间”的任务卡片，代理仅标记第一条换行后的地点 token。`TextOutA` 绘制这个已标记地点行时以 `SaveDC`／`SelectClipRgn(NULL)` 临时绕过旧英文宽度裁剪，绘制结束立即 `RestoreDC`；日期行、弹窗、字幕和 Loading 均不走此路径。
- 已重新构建活动包 `Custom\NOLF_CN_GDI.REZ`，等待实机确认地点全文可见且其他界面不回归。

### 2026-07-22 - 任务地点行固定画布适配（待实机确认）

- 上述“临时解除裁剪区域”实机无效，且后续读取摩洛哥任务会闪退；已撤回。根因是任务卡片本身分配的离屏位图仍为原英文宽度，解除 GDI 裁剪无法扩大该物理位图。
- 最初按所有日期／地点卡片标记会影响摩洛哥 ID 6000 的三行卡片，并造成任务开场与 ESC 菜单文字消失；该泛化识别已回退。
- 后续只标记 ID 6011（西伯利亚）第二行的 70% 横向缩放，虽能显示全文，但同样会导致后续载入菜单文字消失。该 token 标记与临时字体选择路径不具备安全性，已全部移除。
- 当前活动包和源码恢复到地点行缩放前的稳定 GDI 路径：Loading、任务开场和 ESC 菜单保持正常；西伯利亚地点行暂时维持旧英文画布造成的截断。译文没有改动。

### 2026-07-22 - 任务卡三行地点译文最终解决（已实机验证）

- 任务卡原生支持三行并会自动滚动；无需修改 GDI 代理的裁剪、token 标记或字体选择逻辑。
- ID 6011 的译文改为三行：`1967年9月11日晚9:30\n苏联西伯利亚\n伊尔库茨克以外10英里`。原句语义完整，且实机显示正常。
- 已按 TSV 执行全量 CRES 导入并重新构建 `Custom\NOLF_CN_GDI.REZ`。所有此前的地点行缩放实验均已移除，摩洛哥任务、Loading 与 ESC 菜单保持正常。

### 2026-07-22 - 正式版关闭代理诊断日志

- 正式构建默认不定义 `NOLF_DIAGNOSTIC_LOGGING`，`LogLine` 为无操作；游戏不会再创建或追加 `NOLF_CN\proxy_smoke.log`。
- 如需排查问题，只能显式定义该编译开关并构建专用诊断版；该开关不用于正式发布包。

## 2026-07-22 正式发布前整理

- 新建 `无人永生_简体中文_正式发布包`：仅保留当前稳定 GDI 汉化、Modernizer、字体、`dinput.dll` 及两个正式启动器，供覆盖干净游戏测试。
- 新建 `无人永生_简体中文_工程备份与归档`：保存源码、历史补丁、GPU 实验、运行期文件与当前稳定快照；GPU 路线继续封存，不纳入正式包。

### 2026-07-24 - 装备选择候选列表局部布局修正（已实机验证）

- 根因是 `FolderWeapons`、`FolderGadgets`、`FolderMods` 的候选列表受固定 `ListRect=(60,175,280,350)` 限制。槽位较多时第一条中文候选项已经超过底边，渲染循环会在第一项处停止，因此下半部分完全没有文字。
- 最终方案不重编 Modernizer DLL、不改字体、不改翻译文本，只把上述三个文件夹的 `ListRect.bottom` 从 `350` 延伸到 `420`。用户已确认候选列表恢复显示，其他界面的中文字号保持正常。
- 公共构建不分发完整 Modernizer 布局。`build_candidate_layout_from_modernizer.py` 从用户本机 `Custom\MODERNIZER.REZ` 提取并局部修改布局，`merge_layout_rez.py` 再将它合并进本机生成的 `NOLF_CN_GDI.REZ`。
- 两个工具都在纯 ASCII 临时目录中调用旧版 `LithRez.exe`，避免安装路径含中文时出现假性的磁盘错误。`build_release_package.cmd` 要求通过 `NOLF_LITHREZ` 指定用户自己的 SDK 工具路径。

### 2026-07-24 - 原生／4K 装备候选列表列为已知问题

- 上述局部布局修正的正式支持目标为 1920×1080，并已实机验证。
- 4K 原生分辨率下，旧界面的中文控件行高会随实际渲染分辨率变化，固定逻辑矩形仍可能在槽位较多时容不下第一条候选项，因此下方列表可能完全不显示。
- 未将任何分辨率专用坐标写入正式启动器。原生分辨率启动器继续保留，但这一页面在高分辨率下属于已知兼容性问题。

### 2026-07-24 - 完整布局覆盖回归与回滚

- 首次发布合并错误地使用了 REZ 内同名废弃布局载荷，造成 ESC、载入提示、HUD 和字幕消失，并伴随偶发载入闪退，现已从稳定包回滚。
- `rez_entry.py` 的末尾名称查找只适合唯一的顶层 CRES／CSHELL，不得用于提取可能存在历史副本的嵌套 `LAYOUTNEW`。
- 安全工具改为调用 LithRez 从当前目录树提取实际加载的 Modernizer 布局，仅修改三个 `ListRect`。该方案在完成 ESC、载入、HUD、字幕和装备列表全套回归前不作为正式发布内容。
