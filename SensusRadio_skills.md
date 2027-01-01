# Sensus Radio: Agent Handoff and Project Working Guide

> This is a project handoff document, not a system-level skill. It records observed results and design decisions from project work. Verify against the actual source before editing. Updated January 1, 2027; the current-status section supersedes older version-specific notes.

## Objective and collaboration notes

Build a native radio app for a **Volvo Sensus** infotainment system (IHU 3.2 target), installed via **SPA Homebrew / SPAppstore**, not Android Auto. A private M3U playlist supplies station names, `tvg-logo` artwork URLs, and stream URLs. Experimental AAC-LC HLS playback and a manual stereo tone test are implemented, but audible playback has **not** been confirmed on the IHU. Prefer minimal cellular data usage and avoid video data from HLS multiplexed streams where possible.

**Development workflow:**
- Give concrete, executable PowerShell instructions in **one combined copy/paste block** where practical, including edits, build, and verification. Do not drip-feed repeated inspections or promises of future work.
- Keep updates concise and avoid repeating progress summaries or instructions.
- Do not modify working components speculatively. Preserve backups and use targeted changes; test before publishing to the car.
- Normal radio UI has no manual Refresh button; Diagnostics provides **Retry Now**, a gear icon, and playlist URL editing.
- Private playlist URLs may appear in local logs and Diagnostics, but **never include the URL/token, playlist cache, or credentials in public artifacts**.
- USB import is preferred for initial setup; in-car URL entry is the fallback.

## Environment and paths

- Windows development root: `<workspace>\SensusRadio`.
- Original working v0.1 source: `SensusRadioNative`.
- v0.2 source: `SensusRadioNative-v0.2`.
- **Latest development source:** `SensusRadioNative`.
- Main sources: `core/main.c`, `core/api.c`, `core/app.h`, `core/net/http.c`, `core/net/permit.h`, `core/link.h`, `core/radio/radio_m3u.c`, `radio_download.c`, `radio_startup.c`, `radio_usb.c`, `view/main.cpp`, `view/network.cpp`, `view/stick_logs.cpp`, `view/shell.cpp`, `qml/main.qml`, `build.py`.
- Build: `python .\build.py host` for Windows `build/host/radiosvc.exe`; `python .\build.py ihu` for IHU `build/ihu/SensusRadio.exe` and `SensusRadioService.exe`; `python .\build.py package` builds full package. Python 3.10, Zig via `python -m ziglang`, PySide6 used for QML preview.
- Package ID `0x000000E7`; service API default port `47131`, loopback only. Windows test ports used 18766-18770. Manifest view `SensusRadio.exe`. Weather `PartNumber` `99535048AA` was inherited, relevant to VBF but not used for Homebrew ZIP.
- Public GitHub repo: `https://github.com/archon000/sensus-radio`; index `spappstore.json`, `discoverable:false`. v0.2.7 is the current test candidate; keep the Homebrew index version and package `ApplicationVersion` synchronized.
- Repo tool: `SPAppstore/tools/repo-tool.py` (not the SampleRepo copy, whose `test` path failed). Commands: `python $tool check <repo>` and `python $tool test <repo> --keep`.
- USB is FAT32. Private config path on the stick: `SensusRadio\playlist-url.txt`. Car app private data: `\HDD3\Qt\0x000000E7\data\playlist-url.txt`; cache `stations.m3u`.
- Keep actual playlist URLs/tokens out of this handoff and public repo; keep private configuration outside the repository.

## Confirmed achievements and tests

### v0.1
- Native QML view compiled and launched successfully in the vehicle. Previous/Next and ListView scrolling worked. No audio.
- `WeatherShell` internal class retained for fragile hand-written Qt meta-object/ABI; don't rename casually.
- Homebrew repository validated and simulated installation passed.

### v0.2
- Native M3U C parser built and tested with station names, artwork URLs, and stream URLs. Playlist contents are private and must not be copied into public artifacts.
- `GET /api/stations` returns station name, logo, URL; `GET /api/status` basic service status. Weather API routes removed; unused Weather code still compiles in core. `http_get()` uses existing BearSSL HTTPS client, `cacert.pem` required in `app` directory. Windows test successfully downloaded and cached 37 stations.
- Startup worker: with cache, wait **60 seconds** after service start before automatic refresh; without cache, download immediately. Failure retry schedule 15s, 30s, then 60s. Cached stations served immediately; QML polls 3s when empty, 15s when loaded and retains selection by stream URL. This is a Windows-tested implementation, not a verified car-network implementation.
- USB importer in `core/radio/radio_usb.c` scans `\UH0` through `\UH7` for `SensusRadio\playlist-url.txt`, saves it only when private data URL absent. Simulated USB import and persistence after USB removal both passed. Dynamic USB discovery was discussed but not applied.
- View service launcher uses OpenIHU `ihu_spawn()` in `view/stick_logs.cpp`; `CreateProcessW` desktop `STARTUPINFO` types were unavailable. `view/network.cpp` included, `permit_start()` called; `PERMIT_MAP` renamed `SensusRadioPermit`, `LINK_MAP` renamed `SensusRadioLink`. Network permissions **not yet confirmed on car**.
- Minimal v0.2 package included 11 files: `SensusRadio.exe`, `SensusRadioService.exe`, `ManifestFile.ini`, `cacert.pem`, `qml/main.qml`, four icons, LICENSE and THIRD-PARTY. Homebrew `repo-tool check` and `test --keep` passed (359 KB ZIP, 11 files). Filename and text-content scans found no private URL/token, but not a full binary audit.
- v0.2 published to GitHub and Homebrew recognizes it. In the vehicle, **v0.2 QML launched but station list was empty**, showing misleading “Waiting for internet connection...”. Actual cause unresolved: service may not start, USB config import may fail, or IHU network permit may fail. USB `SensusRadio-logs` folder was created before launch but remained empty. Do not claim car networking works.

### v0.2.1 (historical)
- New source copy `SensusRadioNative-v0.2.1` created from v0.2. Native Windows and IHU builds succeeded repeatedly.
- QML Diagnostics overlay accessed via **gear icon at top right** (no extra row). PySide6 screenshots confirmed gear, Back, and service-unavailable detection (`HTTP status 0` when service absent). With Windows service, Diagnostics showed connected, 37 stations, config saved, cache available, download success.
- Native `GET /api/diagnostics` reports `service`, `configured`, `cache`, `state`, `retrySeconds`, `lastCount`, `lastError`. Native `POST /api/retry` requests immediate retry. Worker was corrected to **stay alive after success**; Windows test confirmed waiting with 58s, Retry accepted true, then success/37 stations within 5s. Avoid re-testing this unless code changes.
- Added native `GET /api/url` (returns saved URL) and `POST /api/url?url=<encoded>` (validates HTTPS, writes private `playlist-url.txt`, triggers retry), plus QML URL display, Edit URL, Save, Cancel in Diagnostics. Both Windows and IHU builds passed. Isolated Windows test with `https://example.com/test-playlist.m3u` returned `Saved: True`, `URL matches: True`; download failed as expected for example.com. **URL editor/keyboard behaviour on the vehicle was not verified.**
- QML preview launcher `preview_radio.py` uses PySide6 QQuickView (768x1024). `python $dev\preview_radio.py` blocks until window closes; expected.
- Old Weather-named executables may remain in `build/ihu` from prior builds; do not package them. `core/main.c` still logs “Weather 0.1.0 starting”; harmless inherited string, not evidence Weather service is running.

## Historical implementation risks and next actions (v0.2.1 snapshot)

1. **Primary priority at that time:** Diagnose why v0.2 had no stations on the vehicle. Publish a carefully tested diagnostics build after finishing and validating API/QML, not a speculative networking rewrite.
2. Current diagnostics are partly superficial: `lastError` is generic (“Playlist download failed”), and no actual recent sanitized log viewer yet. On-screen diagnostics should clearly distinguish service down, missing URL, network permit, TLS, server error, and retries.
3. `GET /api/url` exposes URL to local loopback UI. `POST /api/url` uses query string and 4KB request buffer; acceptable for short URL but URL may enter local HTTP request logs. Avoid publishing URL. Consider body-based POST later, not mandatory for initial diagnostic build.
4. Retry worker uses `volatile` shared fields, not synchronization primitives; API handler may block on synchronous `/api/refresh` (old endpoint still present) while startup worker runs. Remove or guard old synchronous route to prevent overlapping downloads before vehicle release. Ensure Retry Now cannot queue duplicate concurrent downloads and status reflects real state.
5. `pl_write_all()` writes `.tmp`, flushes, deletes destination, then renames. Downloader makes `.bak` before updating; verify failure recovery. Native parser caps at 100 stations, URL 2048 chars; service allocations need IHU validation.
6. QML may still show Previous/Next as enabled with zero stations; modulo-zero guarded but visual disabled state needed. QML currently may only compare stream URLs when deciding to refresh names, so name-only changes might not display.
7. Car USB mount naming `\UH0`..`\UH7` not verified. Log-copy `FindFirstFileW(L"\UH*")` didn't copy files on actual car. Avoid further untested USB changes until diagnostics establish cause.
8. v0.2.1 **not published at that time**. Build and package via explicit minimal copy of known files, verify `ManifestFile.ini` and ZIP content, run repo-tool validation/test and scan for actual playlist tokens before GitHub push. v0.2.0 was the installed rollback baseline.
9. When a source bundle is unavailable, inspect the current workspace and request the relevant files; do not assume access to another machine's filesystem.

## Source/technical pitfalls learned

- `Get-Content` without `-Raw` returns an array; regex checks should use `-Raw`.
- Windows PowerShell 5.1 `Set-Content -Encoding UTF8` writes BOM, which made `spappstore.json` fail validation. Use `[System.IO.File]::WriteAllText(path, text, (New-Object System.Text.UTF8Encoding($false)))`.
- `ctype.h` unavailable in minimal IHU SDK; native parser uses custom whitespace helper.
- `pl_thread` requires callback `void (*)(void *)`, not `int (*)(void *)`.
- No `sb_int()` in buffer library; format numbers using `st_fmt` and append via `sb_str`.
- IHU SDK does not define desktop `STARTUPINFO`/`STARTUPINFOW`; use existing `ihu_spawn()`.
- Windows `radiosvc.exe` may remain running and block linking with Permission denied; stop only the matching development executable before rebuilding.
- `http_url_ok()` permits HTTPS externally, HTTP only to localhost when explicitly enabled; the private HTTPS playlist worked with `cacert.pem` (137 roots loaded).
- Avoid printing URL/token in public artifacts; local logs permitted by user. Never include private config in GitHub repo.
- A successful native compilation does not validate QML runtime. Use PySide6 preview and actual car test.
- Distinguish confirmed Windows tests from unverified vehicle behavior.

## Agent response discipline

Deliver concise updates with concrete next actions. Prefer a combined, executable PowerShell block for related edits, build, and verification. Do not claim a feature works until its runtime test passes, and do not repeat successful tests unless code changes require it.

## Historical v0.2.1 Development Update

### Confirmed achievements

- Windows and IHU builds successful.
- IHU service: 284 KB; application: 36 KB.
- Clean application package: approximately 661 KB.
- Homebrew ZIP: 377258 bytes, containing 16 files.
- Windows HTTPS test loaded 137 certificate roots.
- Playlist download succeeded with 37 stations.
- HTTPS redirects through Dropbox worked.
- Native diagnostics API and Retry Now tested successfully on Windows.
- Live service log available through GET /api/log.
- Manual playlist URL editing implemented.
- USB configuration importer preserved.
- Synchronous /api/refresh endpoint removed to prevent overlapping downloads.
- Homebrew repository validation and installation simulation passed.

### Approved interface

- Half-screen radio interface uses two columns.
- Left: Current Station, Previous/Next, download speed and audio buffer placeholders.
- Right: scrollable Station List with highlighted selection.
- Diagnostics uses a 60/40 two-column layout.
- Long errors and playlist URL appear on the left.
- Short status fields appear on the right.
- Retry Now and Back are positioned in the diagnostics header.
- Service log spans the full width below the diagnostic fields.
- Playlist status displays Loaded (N stations).
- URL editor has a visible bordered input box.
- Windows preview defaults to 768x540; --full uses 768x1024.
- Actual IHU dimensions come from view/shell.cpp.

### Technical lessons learned

1. Windows PowerShell 5.1 requires both System.IO.Compression and System.IO.Compression.FileSystem assemblies for ZipFile.
2. PowerShell here-string closing delimiters must start at column one.
3. Avoid broad regex source modifications. Validate exact matches before writing and preserve backups.
4. Windows service test paths are mapped beneath the --root directory.
5. The certificate bundle belongs in the simulated HDD3/Qt/0x000000E7/app directory.
6. pl_open() needs FILE_SHARE_READ | FILE_SHARE_WRITE when reading the active radio.log.
7. Stop the matching radiosvc.exe process before rebuilding the Windows executable.
8. build.py package rebuilds the IHU package, not the Windows host executable.
9. ManifestFile.ini uses UTF-16 encoding.
10. AppStatus = "Debug" is recommended for known-working Homebrew compatibility.
11. Do not rename WeatherShell because of its Qt meta-object dependencies.
12. Keep private playlist URLs and tokens out of public repositories.
13. A successful Windows test does not establish that networking works on the IHU.
14. Avoid repetitive troubleshooting and speculative changes to working components.

### Release and repository details

- PackageID: 0x000000E7.
- Target: Volvo Sensus IHU 3.2.
- Published v0.2.0: ApplicationVersion 5.
- Staged v0.2.1: ApplicationVersion 6.
- Existing Git repository: SensusRadio-Validation.
- Staging repository: SensusRadio-v0.2.1-Staging.
- Homebrew validation: passed.
- Simulated installation: passed, 16 files.

### Privacy verification

The staged v0.2.1 ZIP was inspected.

- No playlist-url.txt.
- No stations.m3u.
- No favorites.json.
- No known private playlist URL patterns found in scanned text files.

SHA256:
60F3448576C9E80CC11182D92B42677C4F207005A756F4A53381594F7327B2C7

This was a filename and readable-text scan, not a complete binary security audit.

### Remaining work

1. Stage v0.2.1 in the existing Git repository.
2. Validate the updated repository.
3. Test v0.2.1 on the vehicle.
4. Determine whether service startup, USB configuration import and network permissions work on the IHU.
5. Do not assume Windows networking results apply to the car.
6. Audio playback is experimental and has not yet been confirmed audible on the IHU.

### Agent working instructions

- Provide one concise response per turn.
- Prefer one combined, executable PowerShell block.
- Preserve working source code and create backups.
- Do not repeat successful tests without a reason.
- Do not publish or install automatically.
- Distinguish Windows-tested functionality from car-tested functionality.

## Current Learnings - v0.2.7 (2027-01-01)

### Update lifecycle

- The view starts `SensusRadioService.exe` as a separate process. The named service mutex prevents parallel instances; a version-aware handover protocol now handles supported upgrades without force-killing processes.
- A vehicle run showed the view and service on different versions; after a full vehicle shutdown and restart they matched. The current safe recovery is to lock the car and allow it to shut down fully before reopening the app.
- v0.2.7 compares the packaged view version with the live service version. A mismatch appears on the main screen and in Diagnostics with a recovery instruction.
- The mismatch warning explains that a clean handover is attempted when supported, with full vehicle shutdown as the fallback.
- v0.2.7 publishes its service version and listens for a named handover event. A newer service requests shutdown only when the running version differs, waits up to 30 seconds for the old service to stop, then starts normally.
- The handover asks the old service to stop radio playback and its playlist-refresh worker before exiting. A stop failure leaves the old service running; the newer service times out rather than force-killing it.
- v0.2.6 and earlier lack handover metadata and a listener; the first update from those versions still needs a full vehicle shutdown/restart.
- `tests/test_service_handover.py` verifies that same-version launches leave the existing service alone, a version mismatch triggers replacement, and a legacy service without metadata is not killed.
- `build.py package` embeds the version from `app.conf` into the packaged QML; keep the version marker intact so the mismatch check stays accurate.

### Artwork and playback controls

- The M3U parser extracts `tvg-logo`, and `/api/stations` returns it as `logo`. QML must preserve that field and bind it to `Image.source` for both current-station and playlist rows.
- Remote artwork is requested asynchronously by Qt Quick. A local-image UI test passes, but loading external HTTPS artwork on the IHU remains unverified.
- The compact transport row is Previous, Play/Stop, Next. The player API supports start and stop, not true pause/resume; do not label stop/restart as pause.

### Audio status and validation

- The view requests mute-off before the manual tone test and stream output. Audio buffer diagnostics and successful-HTTP/body-transfer error reporting were improved.
- Host/IHU compilation does not establish audible output. On the car, test the manual tone first while parked at low volume, then an AAC-LC station such as XITE, and export fresh logs.
- Music Choice HE-AAC/SBR remains unsupported. Prior logs also showed stream connection/body failures and intermittent audio ownership denial.
- v0.2.7 host/IHU builds and 14 focused handover, USB, HLS, and UI tests passed. No v0.2.7 car test has yet confirmed audio output, external artwork loading, or the IHU handover behavior.