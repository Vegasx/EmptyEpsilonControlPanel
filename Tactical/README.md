# Epsilon Tactical — native C++ touchscreen panel

Run **Start Tactical.cmd** in this directory, or run **dist/Epsilon-Tactical-win-x64/Epsilon Tactical.exe** directly. For another computer, extract **dist/Epsilon-Tactical-win-x64.zip** and launch the EXE inside its folder. Keep config.json alongside the executable.

Windows 10 1703+ / Windows 11 x64; portable C++20 with Win32, Direct2D, DirectWrite, DXGI and WinHTTP. The runtime needs no browser, Node, .NET, compiler, installer or administrator access. The EXE embeds its font and statically links its C++ runtime. Configurable settings remain in a small adjacent JSON file.

## The panel

The supplied photograph guides the arrangement and warm engraved-metal appearance: six weapon selectors at left, three forward bays, shields, target selection and a horizontal aft bay. Forward load/unload arrows point up/down; aft arrows point right/left. Photon Torpedo is the sixth label, as clarified by the user; its `photon_torpedo` ID is a configurable adapter identifier, with no assumed built-in EmptyEpsilon support. Rendering uses native vector shapes and embedded Russo One type, with no web view or generated raster artwork.

The app starts fullscreen with local simulation and no game connection. Select a weapon, press LOAD and wait for READY. Hold a red cover and drag upward to expose FIRE; release, then press FIRE separately. Grab the raised transparent casing and drag downward to close it. Covers follow the mouse/finger directly over 44 design units of travel. As they rise, their height smoothly shortens to 44 units, bringing the lower edge into contact with the top edge of FIRE. Two small hinge barrels join the casing and button housing. The raised casing has five extra units of vertical grab tolerance at each edge. On release they ease to the nearest endpoint over 140 ms; a cancelled gesture restores its original endpoint. Regrabbing during settling continues from the visible position. A tap on a closed cover does nothing. A cover gesture cannot fire, and FIRE remains blocked while the cover is moving. Covers stay open until dragged closed or closed with Escape/keyboard, including after firing or changing weapons. They have no automatic expiry.

Demo loading takes 1.2 seconds; unloading takes 0.7 seconds and refunds ammunition. A reserved round is consumed when fired. Repeated load/unload actions while busy do nothing. Demo state resets on launch; settings are never rewritten by the app. The screen contains control names, stock and bay state, with no connection banner, action commentary, demo target counter, fullscreen button, close-guards button or instructional footer. The local mode/game integration limitation is documented here rather than printed on the control panel.

F11 switches window mode; Alt+F4 closes the app. Tab / Shift+Tab move through the 20 remaining controls; Enter/Space activate; 1–6 select weapons; Escape closes fire guards. When FIRE has keyboard focus, Up lifts its guard and Down closes it. Opening a cover does not activate FIRE, and keyboard repeat cannot double-activate firing. Ordinary buttons activate on release inside the original hit area; cancellation and release outside cancel the press. Buttons depress within their housings with a 70 ms transition; round buttons retain circular feedback, with no rectangular dark overlay. One pointer is accepted at a time, with implicit touch/pen capture and explicit mouse capture. Simultaneous multi-finger presses are intentionally not implemented.

The layout uses a 1280×720 (16:9) design canvas, with a lower, compact heading and tighter forward/aft groups. It fills a 16:9 display without the old side columns. Large controls scale proportionally with letterboxing on other display shapes. The minimum normal window is 1056×650 DIPs including borders; at the usual Windows border size its controls and raised-cover grab areas are approximately 44 DIPs or larger. Landscape is the intended layout; portrait keeps the complete panel with vertical margins. Fullscreen on a smaller or unusually scaled display may produce smaller controls. Per-monitor DPI, resize and display-change handling rebuild the background cache.

## Settings and connection

Edit the executable folder's **config.json** to change the station/ship name, six displayed labels, adapter weapon IDs, demo ammunition (0–999), or `reducedMotion`. Builds preserve an existing distribution config. The ship name is an adapter selection hint, not a verified game ship ID.

No actual game protocol was supplied. The finished panel includes an asynchronous **generic JSON command adapter**, with HTTP disabled by default. See [ADAPTER.md](ADAPTER.md) for the exact schema, delivery rules, local receiver and remaining telemetry integration. In adapter mode, bay/stock data is shown as dashes; local loading and inventory simulation stops. Shield values are requested state only. HTTP acknowledgement does not establish that the game executed a command. Actual adapter failure or queue rejection opens an error dialog, while normal actions show no commentary.

Examples from the extracted distribution folder:

```powershell
& '.\Epsilon Tactical.exe' --windowed
& '.\Epsilon Tactical.exe' --reduced-motion
& '.\Epsilon Tactical.exe' --endpoint 'http://127.0.0.1:3737/tactical'
```

`--config <path>` loads another settings file. Windows' client-area animation preference also enables reduced motion. Selector/shield transitions and guard settling use a 140 ms smoothstep curve, with interruptions starting at the visible value. Button depth uses 70 ms. Reduced motion skips release/cosmetic interpolation; dragging still follows the finger, and demo operational delays remain 1.2/0.7 seconds.

## Build and verify

From the repository root:

```powershell
.\Tactical\build.ps1
node .\Tactical\verify.cjs
```

Build uses the existing compiler at `Engineer/native-cpp/tools/llvm-mingw-20260616-ucrt-x86_64/bin`. It does not install or bootstrap tools, modify Engineer, or download anything. If building elsewhere, provide that compiler path or update the `$compilerBin` setting. Build requires its Windows LLVM-MinGW compiler/resource compiler; Node is needed only for the development verification script and sample receiver. All generated outputs go under Tactical. Release uses optimization and warnings as errors, executes the core tests, compiles the transport test, and produces the folder and ZIP. Rebuild after changing release documentation to update the package copies.

Diagnostics:

```powershell
& '.\Tactical\dist\Epsilon-Tactical-win-x64\Epsilon Tactical.exe' --verify '.\Tactical\artifacts\ui-verification.json'
& '.\Tactical\dist\Epsilon-Tactical-win-x64\Epsilon Tactical.exe' --screenshot '.\Tactical\artifacts\preview.png'
```

Diagnostics force local mode even if `--endpoint` is also supplied, then exit. Verification also saves minimum, portrait, 1920×1080 widescreen, loaded-demo and pressed-button images beside the report. `verify.cjs` saves combined JSON evidence in artifacts. See [VERIFICATION.md](VERIFICATION.md) for tested scope and device acceptance limits.

## Rendering and source

`src/model.h` owns interaction rules, guard motion and command serialization; `src/transport.h` owns the background FIFO; `src/main.cpp` owns native input, cached rendering and window lifecycle; `src/verify.inc` contains diagnostic interaction/pixel comparisons. `src/json.h`, `src/http.h` and `src/frame-clock.h` adapt the named optimized engineering reference. New code and all deliverables live in Tactical, per the user's instruction overriding the handoff's old Engineer destination.

A retained immediate-present Direct2D surface restores individual changed zones from a backdrop rendered at the actual target pixel dimensions/DPI. Separate update rectangles preserve distant unchanged areas; foreground elements intersecting each rectangle are redrawn after restoration. Text layouts are reused in a cache bounded to 256 entries; brushes and arrow geometries are reused. Fixed artwork, labels and panel texture live in the backdrop. The small dynamic text set uses cached DirectWrite layouts; this version does not allocate per-frame opacity masks or full-panel crossfade images.

The copied coordinated frame clock waits on the current monitor's DXGI vblank, permits one outstanding notification, and falls back to the monitor refresh interval when necessary. It sleeps after cosmetic transitions, guard settling and loading progress settle, and while minimized. A stationary raised cover or held button does not require continuous frames. Each bay's update zone covers the entire lid travel, restoring its previous transparent edges and the button beneath it. This reduces drawing work; it is not a measured claim about compositor cost, GPU utilization or displayed frame latency. A four-byte 1920×1080 backdrop alone is about 8 MiB before graphics-driver overhead.

Font redistribution terms are in assets/FONT-LICENSE.txt and the packaged FONT-LICENSE.txt; compiler/runtime license notices ship in the distribution.
