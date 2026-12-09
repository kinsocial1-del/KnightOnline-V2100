# Handoff prompt — Knight Online v2100 (copy everything below the line into a new chat)

---

Project: `C:\Users\benne\OneDrive\Desktop\Knight Online (v2100)` — Knight Online v2100 private-server install. Client is C++/MSBuild under `Client/` (solution built by `build.ps1`), server binaries prebuilt under `Server/bin/Release`. Windows 11, commands run in Git Bash.

Hard rules from me, they still apply:
- Never send synthetic mouse or keyboard input to my machine. Tell me what to click, then read `bin/Client/KnightOnlineLog.txt` yourself.
- `bin/Client/KnightOnlineLog.txt` is the primary evidence. It appends per session and ends with `// End writing log` on a clean exit. Do not claim anything renders unless the log or my screenshot proves it.
- Keep the INIs on 127.0.0.1. Do not change packet opcodes, encryption or struct layouts unless an explicit client/server mismatch proves it.
- `build.ps1` must end with 0 errors. Do not re-clone the repo. Do not touch the configured database unless I ask.
- Kill `KnightOnLine.exe` before building (otherwise LNK1104).

Commands:
- Build: `powershell.exe -NoProfile -ExecutionPolicy Bypass -File build.ps1` (takes a few minutes; output `bin/Client/KnightOnLine.exe`).
- Servers, start order, working dir `Server/bin/Release`: `LogInServer.exe`, wait 2 s, `AIServer.exe`, wait 3 s, `GameServer.exe`, wait 5 s. They often exit between turns — check `Get-Process LogInServer,AIServer,GameServer` first.
- Client: `bin/Client/KnightOnLine.exe` with `bin/Client` as working dir.
- Account `test` / `test1234`; characters `gfdgdg` (slot 0) and `sdfsdf` (slot 2, zone 21 = Moradon).
- Source files are latin-1 with CRLF. Edit them with a Python script that normalizes `\r\n` to `\n`, asserts no bare `\r`, and writes CRLF back; never anchor a replacement on comment text that contains mojibake.

Already fixed and proven in-game — do not redo these:
- Zone-load crash: `CN3Terrain`/`CN3TerrainPatch` now load both tile layouts and skip tile textures that failed to load.
- 1.08 GB `bad_alloc`: `CN3AnimControl::Load` read a garbage count. It is bounded now (count 0..4096, name length <1024); `CN3PMesh::Load` counts are validated; global `operator new` logs the failing size and caller stack. `LogThrowStack` is gone and `OnVectoredException` no longer dereferences `_ThrowInfo`.
- State-bar crash: `CUIStateBar::UpdateHP/UpdateMSP/UpdateExp` are NULL-guarded; `bin/Client/ui_tw/ka_statebar_tw.uif` was created from the `ui_en` one.
- `CLogWriter` rewritten: one shared handle with `FILE_SHARE_*`, a `CRITICAL_SECTION` via `InterlockedCompareExchange`, `_vsnprintf_s`, rotates to `.prev.txt` at 8 MB.
- `__ASSERT` (a bare `printf` in `Client/N3Base/My_3DStruct.h`, two copies near lines 1047 and 1055) now prints once per site per run instead of per character.
- The `NULL UI Component` flood was an ID mismatch between `bin/Client/ui_en/*.uif` and the dialog code, not a parent/child lookup bug. What was done:
  - `ui_en/co_changeclass_en.uif` replaced by `bin/Client/UI/co_changeclass.uif` (old kept as `.local-bak`) — it has `Btn_Class0/1`, `Text_Info0/1`.
  - `ui_en/co_change_en.uif` replaced by `bin/Client/UI/co_change.uif` (old kept as `.local-bak`) — it has `Btn_change`.
  - `UIStateBar.cpp`: the lookups asked for `Progress_HP_slow`/`Progress_HP_drop`; the loaded file has `Progress_HP_poison`/`Progress_HP_curse`, so the IDs were corrected.
  - `UITargetBar.cpp`: the whole dead `Progress_HP_*` debuff-bar region was deleted (that file has no such controls).
  - `UISkillTreeDlg.cpp`: the `string_8`/`string_9` rows were deleted (no shipped `.uif` has them); 14 asserts renamed to "skill tree row string missing".
  - `UIClassChange.cpp`: `Btn_Ok`/`Btn_Cancel` fall back to `Btn_Okm`/`Btn_Cancelm`, the only names any shipped variant has.
  - `CN3UIBase::GetChildByID` is back to a direct-children-only loop. A recursive version was tried and reverted — it fixed none of the asserts.

Open issues, in priority order:
1. T-pose. Root cause is asset data, already established: none of the ~434 `.n3anim` files under `bin/Client/Chr` parse as the classic record layout `[int count][int reserved][11 floats][int nameLen][name]`; the log shows nonsense frames (e.g. `frames 2.6e38..-0.0 at 0.00 fps`), so models stay in bind pose. `bin/Client/intro/intro.n3anim` does parse (`'loop' 0.00..650.00 at 30.00 fps`), so the loader is correct. Repeating-XOR and single-byte-XOR decryption attempts failed and the key is unknown. Do not re-litigate the loader. The fix is a classic unencrypted `Chr` animation set or the matching client build — tell me that instead of burning turns.
2. `NULL Item!!!` at `Client/WarFare/GameProcMain.cpp` around line 2013, item id 310180037: the ID is newer than the shipped `s_pTbl_Items_Basic`, so that inventory slot is blank. Data problem; needs item tables matching the server DB.
3. Not yet verified in game on the current build: the two `.uif` swaps, the poison/curse state bars, the OK/Cancel fallbacks, and chat `/town`. Ask me to log in, then read the log for remaining `NULL UI Component` lines.
4. Controls for a logged-in character (from `Client/WarFare/GameDef.h`): Enter opens chat (`/town`, then Enter), H command list, F10 help, I inventory, U character, K skills, M minimap, C sit, T run toggle, E auto-move, R continuous attack, F pick up, Z/X/V nearest target, F9 camera, 1-8 hotkeys, F1-F8 skill pages.

Method that works for any remaining UI message: for each `GetChildByID("X")` in a dialog's `Load`, confirm `X` really exists in the `.uif` that `Load` opens (search the binary for the ASCII id). Every `.uif` here shares the header `00 00 00 00 11 00 00 00 04 00 00 00`; `bin/Client/UI/` is an alternate set whose control IDs often match the code better, so copying a file over the `ui_en` name works — keep a `.local-bak`.

Healthy-run markers in the log: `CGameProcMain::Init: zone 21 initialised, failed=0` → `sending GameStart` → `MyInfo - slot` → `Normal NPC In` … and `// End writing log` at the end when the client exits cleanly.

Start by checking which processes are alive and whether `bin/Client/KnightOnlineLog.txt` ends with the footer, then ask me what to work on.
