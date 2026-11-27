# Reusable EmptyEpsilon native UI handoff prompt

Replace the bracketed UI brief and paste the prompt below into a new chat. The reference paths are local to this project. This prompt requests a new UI; it does not authorize replacing the existing engineering controllers.

---

Build a new EmptyEpsilon control-panel UI using the optimized native C++ engineering controller as the implementation baseline.

NEW UI BRIEF
- Name/station: [NAME]
- Controls, displayed information and expected behavior: [DESCRIPTION]
- Visual references/artwork/layout: [REFERENCES OR DESCRIPTION]
- Game/server API details, if available: [ENDPOINTS, PAYLOADS, SHIP SELECTION, TELEMETRY; OTHERWISE SAY NOT YET DEFINED]

REFERENCE IMPLEMENTATION
Project root:
C:\Users\Cheyenne\Desktop\EmptyEpsilonControlPanel

Use Engineer\native-cpp-optimized, specifically:
- README.md and VERIFICATION.md: architecture, controls, build instructions and verification limits.
- src\main.cpp: Win32 window, input, configuration, lifecycle and application wiring.
- src\render-optimized.inc: retained drawing, disjoint update regions, static background cache and reusable A8 masks.
- src\frame-clock.h: monitor-specific DXGI vertical-blank scheduling and refresh-rate fallback.
- src\model.h and src\transport.h: separated controller state, motion and background JSON POST transport.
- src\verify-rendering.inc and verify.cjs: functional rendering checks and loopback network tests.
- build.ps1: optimized portable build and packaging.

Read the current owning source before implementing. Follow applicable repository instructions. Reuse or adapt the working infrastructure; replace engineering-specific state, control rules and payload fields as appropriate for this new UI. The older native-cpp and native-windows folders are comparison versions, not the rendering baseline.

TARGET AND PRIORITIES
The target is a modest Windows tablet. Use native C++20, Win32, Direct2D, DirectWrite and DXGI, and produce a portable Windows x64 application using Windows system libraries. Reuse the existing project-local compiler/build setup where practical. The deployed app should not require a browser, Node, .NET or a compiler.

Preserve smooth motion, prompt input response and visual quality while reducing unnecessary work. Prioritize the heaviest interactions: screen/profile changes, resets, simultaneous control movement, color transitions and live data updates. Static idle usage is already negligible in the reference; do not spend the optimization effort exclusively on idle.

For context, the user informally observed CPU usage dropping from approximately 20% to 15%, and GPU usage from 55% to 40%, while repeatedly switching modes in the optimized engineering UI on their tablet. These are user-reported observations, not universal budgets or measurements you performed. New screens have different rendering costs; equivalent performance must be checked on the target device.

RENDERING REQUIREMENTS
1. Preserve unchanged pixels. Cache the fixed background, labels, artwork and decorative elements at the actual pixel size/DPI. Ordinary control animation must not trigger a full-window redraw.
2. Track separate changed regions. Include old and new positions, decorative overshoot and antialiased edges. Restore the underlying cached content before drawing moving/transparent elements. Avoid combining distant updates into one unnecessary full-panel bounding rectangle. Repaint intersecting foreground elements correctly.
3. Cache reusable drawing resources. Reuse decoded images, brushes and text layouts; use compact A8 masks where repeated color changes make them useful. Keep caches bounded and rebuild them on resize, DPI changes, device loss or target changes. Avoid per-frame resource creation and full-screen crossfade textures without evidence that they help.
4. Reuse the coordinated frame-clock/presentation approach: monitor-specific vblank pacing, at most one outstanding frame notification, retained contents and no second presentation-time vblank wait. Stop scheduling when settled or minimized. Preserve monitor-change handling and the refresh-rate fallback. Do not reintroduce a permanent high-frequency animation timer.
5. Keep visual updates separate from state changes. Update text and layout when their inputs change. A reset should affect only the relevant controls; if an animation already targets the requested endpoint, let it continue. A no-op reset should not repaint the panel, while still performing any required command/state submission.
6. Define animation timings and easing explicitly. Sample motion by elapsed time and retarget from the current visible position. Preserve intended speed, interruption continuity and reduced-animation preferences. Do not obtain lower resource readings by silently slowing motion, reducing visual quality or skipping required updates.

Dirty drawing can still incur presentation/compositor costs. Caching also consumes memory and bandwidth. Measure the resulting implementation rather than assuming that fewer drawing calls guarantee lower GPU usage.

STATE AND SERVER COMMUNICATION
Keep state/business rules, rendering and transport separate. Input handlers must not wait on network I/O. Adapt the existing WinHTTP worker with a bounded latest-state queue, one request in flight, coalesced/rate-limited continuous values, final committed delivery, finite timeouts, cancellation, visible connection status and retry/backoff.

Only replaceable state updates may use latest-wins coalescing. Discrete commands such as firing, docking or purchasing need their own appropriate delivery, ordering and retry rules; do not silently drop them or retry non-idempotent actions blindly. View-only changes should not issue game commands.

The reference has a tested generic JSON POST sender, not a completed EmptyEpsilon game adapter. Do not invent endpoints or claim a live game connection without testing it. If API details are unavailable, finish the UI with a clear adapter interface and local test receiver. If authoritative telemetry is needed, design its background acquisition, update coalescing and conflict handling explicitly; it must not force a permanent redraw loop when values are unchanged.

IMPLEMENTATION AND DELIVERY
Create this UI in its own directory under Tactical with a distinct executable name and window title. Preserve existing controllers, packages, unrelated edits and user configuration. Keep configuration relative to the executable; do not overwrite edited settings during builds. Support touch/mouse capture, keyboard operation, DPI-aware layout, resizing, fullscreen/windowed operation and ordinary closing as appropriate to the screen.

Build and verify the actual app. Test its meaningful state/interaction rules, rapid interrupted transitions, repeated and no-op actions, partial-versus-full rendering at 100%, 150% and 200% DPI, cache reuse/invalidation, scheduler settling and slow/failing transport. Use the reference's test techniques without treating its engineering-specific assertion counts as a quota. Clearly distinguish in-process checks from physical-device testing.

Deliver an optimized executable folder, portable ZIP, launcher, source, configuration/transport documentation and concise verification notes. Include optional diagnostics for reproducing heavy interactions, with no permanent production FPS overlay. Distinguish CPU usage, GPU engine busy time, drawing callbacks and actual displayed frame timing. Do not claim tablet performance from a desktop-only benchmark. Leave final tablet performance acceptance to device testing; run lengthy comparative profiling only if requested.

Start by inspecting the reference and then implement the UI. Make routine reversible implementation decisions independently. Ask for clarification only when missing information materially blocks progress; an undefined real server API should not prevent building and verifying the UI and local adapter path.
