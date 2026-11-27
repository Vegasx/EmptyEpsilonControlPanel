# Tactical command adapter

The app is complete as a local interactive panel. A real EmptyEpsilon mapping remains to be supplied and tested. This document defines this panel's own adapter contract; it does not assert an EmptyEpsilon endpoint or API.

## Local receiver

From the repository root, start the development-only receiver:

```powershell
node .\Tactical\demo-receiver.cjs
```

Then launch the app with `--endpoint http://127.0.0.1:3737/tactical`. The receiver binds loopback, prints received JSON, returns HTTP 204, and never contacts a game. Stop it with Ctrl+C. Node is not needed for normal local-demo use or when another adapter handles HTTP.

## Requests

One UTF-8 JSON object per HTTP POST:

```json
{
  "version": 1,
  "station": "tactical",
  "session": "process-start-session",
  "shipName": "TACTICAL STATION",
  "sequence": 1,
  "action": "load",
  "bay": 0,
  "weapon": "homing",
  "enabled": false
}
```

Session plus sequence identifies a command within one app run. Sequence is monotonically increasing and may have gaps after explicit submission rejection. An adapter may use these identifiers to detect duplicate client commands. They do not make the underlying game operation idempotent on their own. Weapon IDs and shipName come from config.json. Bay numbers are panel positions: 0/1/2 forward and 3 aft. The adapter must map these to the actual ship's tube indexes, orientation, capabilities and permissions.

| Action | Relevant fields | Meaning |
| --- | --- | --- |
| `load` | bay, weapon | Request selected weapon in the given tube |
| `unload` | bay | Request unloading that tube |
| `fire` | bay | Request firing; weapon is informational in demo and null in adapter mode |
| `set_shields` | enabled | Request an absolute shield state |
| `select_next_target` | none | Request cycling to another target according to adapter policy |

Other fields remain present, with null bay/weapon or false enabled when irrelevant. Weapon selection, display mode, guard dragging/opening/closing, focus changes and screenshots issue no game commands. There is no startup state submission. A `fire` command requires a separate press on the exposed FIRE button after its cover has settled fully open. Releasing a drag never emits fire. Covers stay at their selected endpoints until moved again; there is no four-second timeout. Focus loss cancels an active gesture and restores its original endpoint. There is no continuous game-state slider or command coalescing in this panel: every submitted action is discrete.

## Delivery and failure

The UI never waits on HTTP. One WinHTTP worker processes one request at a time, in FIFO order, with up to 32 queued commands plus one in flight. The queue does not replace older commands. A full or paused queue explicitly rejects new submissions, reverts their local requested state and shows an error dialog. HTTP/HTTPS endpoints are accepted without embedded credentials or fragments; redirects are disabled, and no automatic Windows credential logon is requested. The app uses no configured proxy.

Resolve, connect, send and receive operations have finite 1-second timeouts. Timeout phases may add together; closing can wait for the in-flight request to return. HTTP 2xx acknowledges receipt only; response bodies are ignored. A timeout, connection failure or non-2xx response pauses the session immediately. That request is never automatically retried, and remaining queued commands remain held. A delivery-error dialog reports the failure; there is no connection/status footer. A lost reply can occur after the game acted, so inspect actual game state before restarting. There is no replay/resume button. Closing while commands remain prompts before canceling queued commands; an in-flight action cannot be recalled. A restart starts a fresh queue/session.

The endpoint is a command-line option, not persisted automatically. Supply it only for a receiver that implements this contract. External mode uses dashes for unavailable inventory/tube data and disables the demo state progression. Local shield values are requested state only. Fire guards remain a UI interaction feature; they do not verify actual tube readiness. The adapter must validate requests against authoritative game state.

## Required live-game work

Before live use, implement the actual game bridge, select the ship by a verified identity, map the four tubes, resolve supported weapon IDs (especially Photon Torpedo), and define target selection. Then validate all commands against actual ship state. No claim of live operation, Photon Torpedo availability, tube compatibility, range/targeting behavior or gameplay testing is made.

Authoritative telemetry acquisition is intentionally unimplemented until a real API is identified. Its intended integration is a background adapter channel, not UI-thread I/O. Use bounded newest-snapshot coalescing for replaceable telemetry, publish a revision and reception timestamp to the UI, reject old/out-of-order snapshots, and invalidate only changed visual zones. Keep telemetry separate from the ordered command queue. Game state must override optimistic requests; command acknowledgements must not be treated as authoritative inventory or shield updates. Stale/missing telemetry should disable readiness-dependent live actions and display stale status. Unchanged snapshots must not keep rendering active. Polling/subscription cadence and reconnect/backoff must be chosen from the actual game API; discrete commands must not acquire automatic retry semantics from telemetry reconnect logic.
