# PresentMon v2.6.1 runtime provenance

- Upstream: `https://github.com/GameTechDev/PresentMon`, official tag `v2.6.1`.
- Source commit: `95d0312ab564d89f4b98278a3501ba347259f6cb`; source tree `88504671cba4be84da821bf0648c63b11f0366c1`.
- API: 3.4. The public API2 header, metric enum, query implementation, and ClawHUD API2 clients are unchanged.
- Build: Visual Studio 2022 Build Tools 17.14.51, MSVC 14.44.35207, WiX Toolset 3.14.1.8722; Release x64; pinned `x64-windows-static` manifest dependencies from baseline `120deac3062162151622ca4860575a33844ba10b`; `PMON_UCI_SDK_DIR` unset.
- Generated upstream build ID: full source commit above, short ID `95d0312`, `PM_BID_DIRTY false`. Release builds define `NDEBUG`; upstream reports the API build configuration as `rel`.
- Wrapper MSI: ProductVersion `2.6.1`; ProductCode `{9E94FF5A-240F-47A0-9570-739E63989353}`; stable UpgradeCode `{4E9BE59E-7CC7-4F8F-BD00-22A44EC8B9A9}`; per-machine x64; MajorUpgrade authoring retained.
- Previous 2.6.0 wrapper MSI was extracted from the PR base commit's Git history for the upgrade matrix; SHA-256 `72efde8ac2f5f49d52a790d826d7666ca2f9d15e36add483370cc8e6ceeaf90e`.
- The decompiled wrapper embeds `WixCA` (240408 bytes, SHA-256 `78860e15e474cc2af7ad6e499a8971b6b8197afb8e49a1b9eaaa392e4378f3a5`). The deferred elevated `WixQuietExec` start action is sequenced after `StartServices`, uses the service component install condition, and ignores start failure. No console query window or unconditional fatal start action is present.
- Built merge module SHA-256: `0f02d1830ad52967b3d787845a60114ff935acb660b923eb805dd0b35a145b56`.
- Extracted MSI payload:
  - `PresentMonService.exe` 2.6.1.0; SHA-256 `2f8f533a9b589a306cb9e21628a7c645f673c4bed8379dad4fa17d6d633064f9`.
  - `PresentMonAPI2.dll` 2.6.1.0; SHA-256 `ae88b00f61aa8d50b89599e6f0a1b4c94438dca702dd851510926dd3cda0de7f`.
  - `ddETWExternal.xml`; SHA-256 `7aa7f8194a0fe5b2a713a610f7c3a22c74e82bffdb7b13582bc97a8ed23389b7`.
  - No UCI payload. The upstream shared service name and install folder remain unchanged.
- `PresentMonAPI2Loader.dll` is 2.6.1.0. `SHA256SUMS.txt` records its hash and the wrapper MSI hash. The temporary smoke client defaults to requiring API 3.4, build ID `95d0312` / config `rel`, and a non-null session closed successfully; its explicit `--compatible-build` mode checks API/session compatibility without pinning the build hash for the optional newer-runtime downgrade scenario.
- Header hash check: both ClawHUD snapshots and the official v2.6.1 `IntelPresentMon/PresentMonAPI2/PresentMonAPI.h` have identical text; the different measured SHA-256 values (`b6826ac4f56885b6be0fcfee9ff762cf7b9c3076a6b390c67fda3af29b78426f` and the work-order value `bbe00dde96bb55b74c59ad16dcf69133c6b9a55785340004b5812504ba089c69`) result from LF versus CRLF line endings. The headers were retained unchanged.

## Validation evidence and limits

- A clean v2.6.1 upstream checkout, pinned vcpkg dependencies, ServiceMergeModule, API2 loader, wrapper MSI, smoke client, and desktop diagnostic built successfully.
- WiX `dark.exe` decompilation and cabinet extraction confirmed MSI identity, custom-action linkage/condition, embedded `WixCA`, and the three expected payload files and versions.
- Smoke stub checks: successful `pmOpenSession` with a null handle returns exit code 3; a non-null session closes successfully and returns exit code 0. With a healthy API/session stub reporting a different Release build hash, default mode returns 3, `--compatible-build` returns 0, and an unexpected argument returns 3.
- The current machine is not elevated and has no `PresentMonSharedService` installed. Clean install, actual 2.6.0-to-2.6.1 upgrade, same-version repair/reinstall, live loader smoke, and game telemetry lifecycle checks remain unexecuted. No runtime installation result is claimed.
- No Intel signature is claimed.
