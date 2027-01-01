# Armory Lite video source

The finished MP4, cover and suggested LinkedIn copy are in the project root. No online publishing is required to watch it.

The 28-second edit uses actual Armory Lite 2.1 UI images, the fan calls from ui.blood, an original instrumental and animated demonstrations of the lighting and Fn overlays. All demos run without changing keyboard, charging or performance settings. The approximate opening size is rounded from the portable EXE at 234.5 KiB. The last screen shows its precise byte count. This is a file-size figure, not a memory or performance benchmark.

To re-render from this folder on Windows x64 with Node and npm installed, run `npm.cmd ci --ignore-scripts --no-audit --no-fund` and then `node reel.cjs samples`. Check sheet.png to review the layout. Run `node reel.cjs` to replace the MP4 in the parent directory. The included captures in .build came from the app’s read-only --check mode. The code reads the size of the executable at render time.
