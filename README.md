# JIMBO Solver

A web solver for the Don't Starve Together x Balatro **JIMBO** mini-game.
It recommends the best discard each round and keeps all solver work in the
browser.

The C++ solver is compiled to WebAssembly and called from Web Workers. The UI is
a small Svelte/Vite static app, so the production build can be deployed to
GitHub Pages without a server.

## Use it

1. Pick the Joker you were offered.
2. Enter your 5-card hand.
3. Solve, choose the discard you actually used, then enter the redraws.
4. Repeat for round 2 and score the final hand.

Round 1 runs a full look-ahead search across a small worker pool. Round 2 and
final scoring are effectively instant.

## Development

```sh
npm install
npm run dev
```

Useful checks:

```sh
npm run check
npm run build
```

The Vite build writes a static site to `dist/`.

## Publish to GitHub Pages

This repository is ready to deploy from the `main` branch with GitHub Actions.

1. Push the repository to GitHub.
2. In the repository settings, set **Pages > Build and deployment > Source** to
   **GitHub Actions**.
3. Push to `main`, or run the **Deploy GitHub Pages** workflow manually.

The workflow installs dependencies with `npm ci`, runs `npm run check`, builds
the Vite app, and publishes `dist/` to GitHub Pages. The `public/` directory is
part of the source because it contains the worker, WASM module, and image assets
that the static site serves.

## Project layout

| Path | Purpose |
| --- | --- |
| `src/App.svelte` | UI state machine and screen rendering. |
| `src/lib/solver.js` | Worker-backed solver pool used by the Svelte app. |
| `src/lib/cards.js` | Card constants and formatting helpers. |
| `src/styles.css` | Application visual system. |
| `public/worker.js` | Web Worker loaded by the built app. |
| `public/balatro.js`, `public/balatro.wasm` | Emscripten output served as static assets. |
| `public/assets/jokers/` | Joker art served by the app. |
| `balatro_wasm.cpp` | Emscripten/Embind wrapper around the solver. |
| `balatro_cli.cpp` | Original native CLI solver. |

## Build the WASM

Requires the [Emscripten SDK](https://emscripten.org/) (`em++`) on your `PATH`.

```sh
bash build.sh
```

The WASM build is single-threaded, so no COOP/COEP headers are required.
