# Native control panels: programmer's style guide

Use the supplied Engineer and Tactical EXEs as visual/interaction references when building another Windows control panel. Favor the optimized C++ Engineer implementation as the rendering baseline.

## What this transfer contains

The combined portable ZIP contains both apps, adjacent JSON settings, and shared license notices. Each original standalone ZIP contains its own app. Fonts and artwork are embedded in the EXEs: Engineer includes the brass slider-grip PNG and Russo One font; Tactical draws its controls with native shapes and embeds Russo One. No loose image/font files are needed to run them.

The combined transfer ZIP also includes all C++ source/header/include files for context under `Source/Engineer/native-cpp-optimized/src/` and `Source/Tactical/src/`, including source tests and rendering checks. Start with these files when reading or adapting the implementation. This is a code-context snapshot, not a complete rebuild kit: build scripts, loose assets and the compiler are omitted. The individual standalone app ZIPs remain runtime packages. To rebuild exactly, obtain the original repository and assets separately. Paths below are repository-relative; in the combined ZIP, prepend `Source/` to source-file paths. Do not assume the old computer's absolute paths exist.

## Stack and project structure

- Target Windows 10 1703+ / Windows 11 x64, including modest tablets.
- Use C++20, Win32, Direct2D, DirectWrite, DXGI, WIC for images, and WinHTTP for optional networking. Keep the deployed app portable, with its C++ runtime linked statically and dependencies limited to Windows system libraries.
- Put each new panel in its own directory with a distinct EXE/window title. Preserve existing panels and edited settings. Separate state/interaction rules, rendering, and transport; use RAII for handles and COM resources.
- Resolve configuration beside the EXE using its module path, independent of the working directory. Validate JSON, report useful startup errors, and preserve user-edited config during builds.

## Visual and interaction conventions

- Use the existing warm brass/engraved instrument-panel appearance, Russo One labels, substantial controls, restrained teal illumination, and recessed/pressed feedback. Keep decorative texture and labels crisp at the actual DPI.
- Scale from a logical design canvas and preserve proportions. Tactical uses 1280 x 720 with letterboxing; Engineer adapts its rows to the window. Make touch hit areas generous (aim for at least 44 DIPs), with keyboard focus and mouse/touch/pen support.
- Support fullscreen/windowed operation (F11), ordinary closing (Alt+F4), and per-monitor DPI changes. Keep technical setup instructions in documentation/settings rather than covering the panel with developer commentary.
- Capture drags; cancel cleanly on lost capture or release outside a button. Animate from the current visible value when interrupted, using elapsed time rather than frame counts. Respect reduced-motion preferences.
- Tactical button depth takes 70 ms; selection/shield transitions and guard settling take 140 ms. Its guards follow the finger directly, and opening one never fires: firing is a separate action after the guard settles. Adapt interaction rules to the new panel's purpose.

## Rendering and responsiveness

- Cache fixed backgrounds, labels, textures and decoded assets. Restore and redraw separate changed regions, covering old/new positions and antialiased edges. Redraw intersecting foreground content correctly.
- Reuse bounded brush/text/mask caches. Engineer uses reusable A8 masks for color transitions; Tactical caches text layouts. Rebuild device-dependent caches after resize, DPI changes or device loss.
- Pace animation with the current monitor's DXGI vblank, allow one pending UI frame notification, and use retained/immediate presentation to avoid a second vblank wait. Sleep when settled/minimized; preserve the refresh-rate fallback and monitor-change handling.
- Keep input and drawing free of blocking network calls. Coalesce replaceable continuous state; discrete actions need ordered delivery and explicit retry/idempotency rules. Neither supplied app has a verified live EmptyEpsilon game adapter. Keep local simulation available when the actual API is undefined.
- Measure heavy interaction on the target tablet before claiming a performance improvement; fewer redraws alone do not establish lower compositor/GPU cost.

## Build, verify, package

Original compiler: `Engineer/native-cpp/tools/llvm-mingw-20260616-ucrt-x86_64/bin`. Install/provide a compatible Windows LLVM-MinGW toolchain on the new development computer if missing. Node is used by development verification scripts, not by the running EXEs.

Existing release flags: `-std=c++20 -O2 -DNDEBUG -Wall -Wextra -Wpedantic -Werror -static -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00`, plus `-municode -mwindows`. Compile `app.rc` with windres and link its resource object. Embed the PerMonitorV2/asInvoker manifest, licensed fonts and any PNGs. Existing link libraries include d2d1, dwrite, dxgi, windowscodecs, winhttp, ole32, shell32 and uuid; Engineer also links psapi.

With the original checkout, run from its root:

```powershell
.\Engineer\native-cpp-optimized\build.ps1
node .\Engineer\native-cpp-optimized\verify.cjs
.\Tactical\build.ps1
node .\Tactical\verify.cjs
```

For a new app, adapt these scripts and tests to its own paths and behavior. Test state rules, rapid interrupted input, cancellation, partial/full pixel agreement at 100/150/200% DPI, cache invalidation, settling, and slow/failing transport. Test physical touch and target-device performance separately. Both existing EXEs support `--windowed`, `--verify <report.json>` and `--screenshot <image.png>`; diagnostics exit and disable network delivery.

Keep runtime files separate from optional source context, and omit compiler/build artifacts from the transfer ZIP. Include the EXE, required settings, license notices and this guide. Strip debug symbols from **distribution copies only** with `llvm-strip --strip-all`, use maximum standard ZIP/Deflate compression, then extract elsewhere and verify the exact shipped EXE. The combined portable package's stripped copies passed Engineer's 71 checks and Tactical's 108 checks/27 pixel comparisons on the original PC; that does not establish touch or live-game behavior on the other PC.

## Source map if the repository is available

| Reference | Repository location |
| --- | --- |
| Optimized Engineer state/window/transport | `Engineer/native-cpp-optimized/src/{main.cpp,model.h,transport.h}` |
| Engineer retained drawing/frame pacing | `Engineer/native-cpp-optimized/src/{render-optimized.inc,frame-clock.h}` |
| Tactical model/rendering/transport | `Tactical/src/{model.h,main.cpp,transport.h,frame-clock.h}` |
| Build/resources | Each panel's `build.ps1`, `app.rc`, `app.manifest`; Tactical also has `package.ps1` |
| Original Engineer assets | `Engineer/assets/slider-candidates/02-brass-grip.png`, `Engineer/RussoOne-Regular.ttf` |
| Original Tactical font | `Tactical/assets/RussoOne-Regular.ttf` |
| Integration and verification details | Each panel's README/VERIFICATION; `Tactical/ADAPTER.md` |

Suggested brief for the next task: "Build a new portable native Windows panel using CODEX-HANDOFF.md. Station/name: __. Controls and behavior: __. Layout/reference: __. Game API: __ (or local simulation initially). Deliver source, build script, tested EXE and minimal ZIP in a new panel directory."
