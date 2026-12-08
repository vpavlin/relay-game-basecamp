# Relay

A seeded beam-routing puzzle on [gamekit](../../README.md). You're a node operator on the mesh.
Each level is a grid of wire tiles made from the game seed: click a tile to turn it, building a
path from the source (S) to every receiver (R). Press Enter to send — the signal travels the
wiring you built. Light every receiver and the level's work is queued for digestion (proof of
work); a send that lights nothing burns level time.

- **The board** is 9×7 tiles: straights, elbows, tees and crosses, plus the source, the receivers
  and dead (blocked) cells. Every level is carved from the seed into a solvable mesh, then its
  tiles are scrambled — you turn them back.
- **Sending** runs a signal from the source through the wiring. If it reaches every receiver, the
  level is solved and its work is queued; otherwise the time you spent on the level burns.
- **Interference** from level 4: decoy tiles turn on their own on a fixed schedule, so the moment
  you send matters — the mesh you send on is the mesh the signal meets.
- **Level clock**: each level has a budget (longer for more receivers). Let it run out and the
  level regenerates from the seed; the whole game has a hard tick ceiling.

Digest 8 chunks (and play at least 150 s) to win. Every game is a new mesh, made from the seed.

| Path | What |
|---|---|
| `core/` | `relay_core` Basecamp module: the rules (`src/relay.*`) and its module surface (`src/relay_host.*`, on `gk::Host`) and the Basecamp module that forwards to it (`src/relay_core_impl.*`); `gk/` is the vendored SDK |
| `core/test/run.sh` | bot games on the test kit: replay/tamper checks, a claim through the gifter's check, the module surface |
| `core/test/bot.*` | the bot (tests; it knows the carved solution, so it plays fast) |
| `ui/` | `relay` Basecamp view (QML, on the vendored `GameShell.qml`) |
| `verifier/` | the rules as a WASM verifier (`build.sh`) and recorded games (`vectors.json`) |

Click a tile to turn it, Enter/Space to send, P to pause, Esc to give up.

## Input encoding

One integer per tick (`gk::Host`'s coarse input):

```
bit 0     send?  (1 = fire the signal this tick)
bits 1+   cell index to rotate, +1  (0 = no rotation; cell i is encoded as (i+1) << 1)
```

So `0` is a no-op, `1` is a pure send, and `((i+1) << 1)` rotates cell `i` without sending.