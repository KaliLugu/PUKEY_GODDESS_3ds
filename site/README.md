# Conversion site

A page where each player gives the files of **their own** copy of the game and gets a zip with the `assets` folder to copy to their SD card. The port itself (`.3dsx`, `.cia`) is not there: it is in the GitHub releases. Everything happens in their browser: no file is uploaded, and there is no server to program.

## Putting it online

1. `make site` makes `build/site/` (about 46 MB). `make serve-site`, or `site/serve.sh`, opens it on http://localhost:8000.
2. Upload the **contents** of `build/site/` to a static site host, such as GitHub Pages or Netlify. Cloudflare Pages does not work as is: `ffmpeg-core.wasm` is 32 MB, above its limit of 25 MB per file.

Opening `index.html` with a double-click does not work: browsers require an `http(s)://` address.

Never put `build/game-assets/`, `build/sd/` or a zip made by the page online: they contain assets from the game.

## Updating

Run `make site` again after any change to the converter or its tools, then upload the folder again. If the asset format changes (`kManifestVersion` in `src/core/manifest.hpp`), update the site and publish the release at the same time.

Tools needed: `docker` (Emscripten compiler), `npm`, and `rustup +nightly target add wasm32-unknown-unknown`.

## Layout

| File | Role |
|---|---|
| `index.html`, `style.css`, `app.js` | the page; `app.js` distributes the steps among 1 to 4 workers |
| `worker.js` | one worker: Python (Pyodide), ffmpeg and the tools in WebAssembly |
| `bridge.py` | runs `converter/convert.py` as is and creates the zip |
| `native/decode/` | the decoder of `converter/decode`, for the browser |
| `native/tex3ds/` | reduced tex3ds, without ImageMagick (GPL v3, sources included in the site) |

A new step added to `Converter.steps()` shows up on the site by itself. A new `tex3ds` option must be added to `native/tex3ds/t3x.cpp`.
