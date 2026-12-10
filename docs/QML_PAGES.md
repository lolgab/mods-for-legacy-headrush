# Custom detail pages (QML)

The detail page of an additive pedal (NAM, NAM TWO, Reverb) shows extra, correct information: the model **number and
name** for NAM, and an **algorithm selector** for the Reverb. The patcher refuses on any mismatch. Everything here was
verified on the Pedalboard. On the MX5 and Gigboard (experimental, untested on hardware, checked offline with the
harness below) the detail page and the Rig page block are installed the same way (`pedal_ui.qml` scales the page from
720 px to the MX5's 570 px / the Gigboard's 912 px editor area, and the fallback picture is matched in each model's own
spelling); the encoder tiles are not, those models have no `EncoderParamInfo.qml` / `EncoderField.qml` source.

Two things differ there (GitHub issue #26):

* **The editor slot is not empty.** The additive pedals share Glorious Drive's editor slot (`MorningGlory`). The
  Pedalboard has no editor in that slot, but the MX5 and Gigboard do (Glorious Drive's own), so the redirect also
  checks the pedal type (`NAM*` / `Reverb*`); otherwise Glorious Drive would get our page and lose its parameters.
* **Parameters are edited on the page.** With no knob tiles, every stock editor there holds the stock
  `ParameterEdit` list, which registers with `BlockDetails.qml` (`parametersAreLoaded`) so that the push knob walks
  the parameters, then the colour picker and Cancel. `pedal_ui.qml` loads that list (`qrc:/Groups/ParameterEdit.qml`)
  under our page when `!Evil.isMG01()`, cut to the parameters the page doesn't replace (NAM: 4, Reverb: 3), and
  registers it with a walk that ends at the last of them (the list alone would still stop on the hidden slots). The
  tiles get the real names (MODEL / INPUT / OUTPUT / CALIB, DECAY / MIX / DAMPING), and the page drops its read-only
  value boxes.

## Why the old "patch the embedded QML" attempt failed

`Evil` keeps every QML file twice: the source in its Qt resources and a `qmlcachegen` unit that wins at load time.
Editing only the source changes nothing. The units are found through a hash keyed by static UTF-16 `QString`s
(`"/Pages/BlockDetails.qml"`, 535 of them). **Changing the last character of a key** (`.qml` to `.qmx`) makes that lookup miss and Qt compiles the
embedded source instead. Not enough: `QML_DISABLE_DISK_CACHE`, or corrupting the units' version field (compiled-in
units are not header-checked).

## What the patcher does (`core/qml_override.c`)

1. Inflates the stock `BlockDetails.qml` entry (zlib, `qCompress` framing: `[be32 length][be32 ulen][stream]`),
   replaces the line `Loader { source: <ui file> + ".qml" }` so that the UI file name containing `MorningGlory` (the
   editor slot the additive pedals share, which has no editor of its own) loads
   `file:///usr/Evil/Resources/pedal_ui.qml`, and recompresses it into the **same slot** (the resources are not
   rebuilt; comment and blank lines are dropped if it does not fit, the tail is zero padded).
2. Breaks the unit key of `/Pages/BlockDetails.qml`.
3. Injects the pages into `/usr/Evil/Resources/`: `patch/ui/pedal_ui.qml` (dispatcher by pedal name), `nam_ui.qml` and, with
   `--reverb-pedal`, `reverb_ui.qml`, plus `nam_fix.qml`, `pedal_art.qml` and `rig_block.qml` (below). The pages can be edited without any size limit; they only use
   `Evil.getProperty(...).translator` (`unnormalized`, `index`, `string`).

`tools/qml_patch.py` does the same for the dev loop, on a live device, from RAM (reboot reverts): see
[DEV_LOOP.md](DEV_LOOP.md). Pitfalls: a QML component is cached by URL (add `?<timestamp>` to reload a file without
restarting Evil), this Qt has no `XMLHttpRequest` (data goes in through a `Loader` of a QML file), and `console.warn`
(not `log`) reaches the journal.

## NAM: model number and name

The stock Drive readout formats its text when the value changes, using the name the hook had written by then, and keeps
it until the next change: a stale number/name pair ("1 AC30" where AC30 is model 2) that stays wrong. `nam_ui.qml`
derives number and name from the same live value (`/tmp/nam_models.qml`, a tiny QML list the hook rewrites whenever
`drive_names()` changes, with the same label rules as the readout) and, while open, re-assigns the value when the
stock text disagrees (every 40 ms), which refreshes the readouts next to it. Only while the page is open: on other
screens the stock text can still lag.

## What else is edited (all in `core/qml_override.c`, same method)

| File (unit key) | Edit |
|---|---|
| `Pages/BlockDetails.qml` | the editor Loader (above), and the fallback picture (`Other.png`) becomes a Loader of `pedal_art.qml` |
| `Groups/EncoderParamInfo.qml` | the tiles' captions use the real names (a plain, uncompressed entry: `nam_qml_override_encoder_tile` edits the stock source in place at install time, adding helpers and the renaming, then squeezes out blanks so the result fits the stock 2426 bytes; the repo carries only the edits, not the stock file) and, for NAM pedals, a Loader of `nam_fix.qml` |
| `Pages/EncoderField.qml` | the tile count drops by the switches the pages replace (NAM: Hi-Cut, Reverb: Gain and Hi-Cut) |
| `Groups/SignalChainModuleStomps/ActiveStomp.qml` | a Loader of `rig_block.qml` goes in right after the stock LED picture (the stomp picture keeps the colour picked for the pedal) |

* `pedal_art.qml`: the pedal drawn on the detail page (288 x 457): body, LED, footswitch, three knobs that turn with the live
  values, "NAM" and the loaded model, or "REVERB" and the algorithm. Everything else keeps the stock fallback picture.
* `rig_block.qml`: the Rig page block (183 x 285) is the stock stomp picture with, on top, three small knobs and the model
  (NAM) or algorithm (Reverb) under the name. It does not replace the stock picture: the block is drawn at half opacity
  when the pedal is bypassed and a covering body lets the stock one show through; and a body that is wider than the stock
  one lets the neighbouring empty slot's box draw over it.
* `nam_fix.qml`: loaded by every tile of a NAM pedal on every page (the Rig page included): the same refresh of the stock
  model readout as `nam_ui.qml`.

## Real parameter names

The stock tiles on the right of the page keep the engine's names (DRIVE / LEVEL / TONE: the additive pedals are Glorious
Drive clones, and the editor looks parameters up by those names). Our pages show the real ones: NAM: MODEL (Drive),
INPUT (Level), OUTPUT (Tone), CALIBRATION (the Gain switch); Reverb: DECAY (Drive), MIX (Level), DAMPING (Tone).
The tile captions are edited too (`EncoderParamInfo.qml`, table above): the tiles show MODEL / INPUT / OUTPUT / CALIB for NAM
(the Gain tile's Low / High read OFF / ON) and DECAY / MIX / DAMPING for Reverb.

## NAM: quality (Auto / Lite / Full)

`nam_ui.qml` has AUTO / LITE / FULL buttons under the parameters. They don't use a pedal switch: the hook keeps a
mode per pedal name (docs/TECHNICAL.md, "CPU budget"). With no `XMLHttpRequest` the page can't call the hook, so a
button sets an invisible `Image` to `file:///tmp/nam_mode/<pedal>-<auto|lite|full>.png?<time>` (the pedal name with
spaces as `_`, e.g. `NAM_TWO_2-full.png`; an image is always read from disk, a QML file may be served from the QML
disk cache) and the hook, watching that folder with inotify, sees which one was opened. The hook writes every pedal's
mode to `/tmp/nam_mode_state.qml` (`modes: {"NAM": 0, "NAM 2": 2}`), which the page loads (with its own `?<time>`)
when it opens and 400 ms after a click.

## Reverb: algorithm selector

`reverb_ui.qml` shows the algorithm and has PLATE / HALL / ROOM / SPRING buttons (Gain and Hi-Cut tiles are hidden). They set two switches the stock pedal
already saves with the preset: **Hi-Cut** (engine byte `0x57f`, On by default) and **Gain** (`0x57c`, Low by default):
Hi-Cut On: Gain Low = Plate, High = Hall; Hi-Cut Off: Gain Low = Room, High = Spring (`default_reverb_algo()` in
`patch/nam_hook.cpp`).

## Testing the pages without a device

`tools/qml_harness/run.py` opens the patched `BlockDetails.qml` of a patched `Evil` on the desktop (Qt 5, Homebrew
`qt@5` on macOS) for a NAM, a Reverb and a Glorious Drive block, with Evil's C++ side mocked
(`tools/qml_harness/mocks/`, `MockEvil.qml`, `CppPage.qml`):

```sh
build/gui-core-cli <stock Update.img> out.img --model mx5 --nam-pedals --reverb-pedal --keep-work-dir
debugfs -R "dump /usr/Evil/Evil Evil.patched" <work dir>/verify_rootfs.bin   # e2fsprogs
tools/qml_harness/run.py Evil.patched --model mx5 --work /tmp/harness-mx5
```

It extracts the binary's Qt resources with their real paths (`tools/qrc_extract.py`), points the device paths of our
pages at `patch/ui/` (or `--ui <dir>`), and for each block walks the page with the push knob the way the C++ page
does: it checks which editor loaded, the tiles' names, that the knob reaches every parameter and then the colour
picker and Cancel (and lands back on the last parameter from the colour picker), and that pressing a parameter hands
it to the encoder. It also saves a screenshot per block. On the Pedalboard (knob tiles, no parameter list) it only
checks the editor and our pages' warnings. The work directory holds firmware files: never commit it.
