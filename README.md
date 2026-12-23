# NAM mod for HeadRush Pedalboard, MX5 & Gigboard — Neural Amp Modeler (NAM)

Run [Neural Amp Modeler](https://github.com/sdatkinson/NeuralAmpModelerCore)
(NAM, MIT-licensed) amp and pedal captures on the HeadRush Pedalboard, MX5 and
Gigboard: an installer that adds NAM to your device's firmware, as new pedals
on the Pedalboard or in place of the Anxiety OD pedal on every model.

> **Unofficial.** This is an independent community project. It is not
> affiliated with, endorsed by, or supported by inMusic or HeadRush; "HeadRush",
> "Pedalboard", "MX5" and "Gigboard" are used only to say which devices it
> works with, and remain the trademarks of their owners. This repository and its
> releases contain no HeadRush firmware: the installer downloads the official
> updater from HeadRush on your machine and patches your own copy there, so that
> NAM models can run on hardware you own. Flashing modified firmware can brick
> your device and may void its warranty, and HeadRush's own license terms may
> not allow modifying its firmware: whether to use it is your decision, at your
> own risk (see [Disclaimer](#disclaimer)).

**Status**: on the Pedalboard, two real NAM pedals, **NAM** and **NAM TWO**, are
added to the Distortion list next to the stock pedals; each can be added twice,
so a rig can hold four NAM pedals. On every model,
the older design is still available as an opt-in: it makes **Anxiety OD** run
NAM, so existing pedalboards that use it keep working. See below.

<p align="center">
  <img src="docs/images/installer.png" width="640"
       alt="The installer window: pick Pedalboard, MX5 or Gigboard, tick the mods to install, accept the risk, then click Install">
</p>

## Install

1. Download `nam-mod-gui` for your OS from the
   [GitHub Releases page](https://github.com/lolgab/mods-for-legacy-headrush/releases).
   **Windows**: it's a `.zip` — unzip it and keep the `.exe` together with
   the `.dll` files next to it; they're required, not optional.
   **macOS**: one universal binary (Apple Silicon and Intel), nothing
   else to install. It isn't notarized: if macOS refuses to open it (or the
   patched updater it builds), right-click it and choose **Open**, or allow it
   in System Settings → Privacy & Security.
   **Linux**: the GUI builds a plain `Update_nam.img`. HeadRush ships no Linux
   updater to flash it with, so to flash from Linux use the Windows build in a
   VM with USB passthrough, or another computer.
2. Run it, pick your model (Pedalboard, MX5, or Gigboard), tick the mods you
   want, and click **Install** — it downloads the official HeadRush firmware
   updater and builds a patched copy of it in the current directory. On the
   Pedalboard the NAM pedals are selected by default; also tick **Make Anxiety
   OD run NAM** if you have pedalboards that use Anxiety OD as the NAM engine
   and want to keep them (see "The pedals" below). MX5 and Gigboard default to
   the Anxiety OD design; their NAM pedals are **experimental** (see "NAM
   pedals on the MX5 and Gigboard" below). See "Optional mods" below for the
   rest; every mod, NAM included, can be left out. **Install** stays disabled
   until you tick **I own this device and accept the risk**.
3. Put your device in firmware-update mode. See
   [this video](https://www.youtube.com/watch?v=6H90kbOCJG8) for a
   walkthrough.
4. Run the patched updater it just built:
   - **macOS**: the patched `NAM mod for HeadRush … Firmware Updater.app`
     it wrote — double-click it like the official updater.
   - **Windows**: the patched `NAM mod for HeadRush … Firmware Updater.exe`
     it wrote — run it like the official
     updater (unsigned, so SmartScreen may warn about an unrecognized
     publisher — expected for any unofficial build).

The installer keeps the official updater it downloaded (about 60 MB) in your
user cache folder (macOS `~/Library/Caches/headrush-nam-mod`, Windows
`%LOCALAPPDATA%\headrush-nam-mod\cache`, Linux `~/.cache/headrush-nam-mod`) and
reuses it on the next run instead of downloading again. Its SHA-256 is recorded
on the first download and checked every time; a file that no longer matches
(truncated, corrupted, edited) is discarded and downloaded afresh. Delete the
folder, or set `NAM_NO_CACHE=1`, to force a fresh download.

The installer only patches the exact 2.7 firmware it was tested with: the
firmware image inside the updater must match a known SHA-256 for your model.
If HeadRush publishes a different version, or the download is damaged, it
stops without patching anything.

Keep the unmodified updater the tool leaves alongside the patched one (the
`… (stock)` copy) — you
need it to recover if a flash goes wrong (see
[docs/RECOVERY.md](docs/RECOVERY.md)).

## Loading models

Drop `.nam` files into their own **`/NAM`** folder on the device's USB drive
(sibling to `Impulse Responses`, `Blocks`, `Rigs`, etc. — create it yourself via
the File Manager/USB transfer view if it doesn't exist yet). Files are sorted
alphabetically; a file's position in that order is its model number. Name them
with a 3-digit index prefix so the order is explicit:

- `000 - First Model.nam`
- `001 - Second Model.nam`
- `002 - Third Model.nam`

**NAM pedals**: the **MODEL** knob shows the model number `1..N` (N = number of
files) and the file name under it, so `000 - First Model.nam` is model 1. Every
file is reachable, and the knob always lands on a real file.

**Anxiety OD option**: files are assigned one per whole percent of the Drive
knob's sweep, starting at 0% — so the number in the file name is the number on
the knob. With 3 files as above, 0%-2% select them in order; the rest of the
sweep (3%-100%) is silence — no file is assigned there, so the pedal outputs
nothing. This is deliberate: it keeps each file pinned to a fixed knob position
regardless of how many other files are on the drive.

Reboot device after adding/changing files via USB — new models don't show up
till restart.

Keeping that numbering correct by hand gets tedious with a large library, and
a stale/gapped prefix is actively misleading (the number is only a mnemonic,
the real position is always the file's alphabetical rank). The
GUI's **Prepare NAM Library** screen automates this: it finds the device's
`/NAM` folder itself (probing mounted-drive locations for the current OS —
no path to type in, and creating `/NAM` itself if the drive doesn't have one
yet), renumbers everything contiguously (closing any gaps, keeping
already-correct files untouched), and can optionally generate one Anxiety OD
`.block` preset per model — set into that model's `Drive` knob position —
into `Blocks/ANXIETY OD` (created too, if missing) for direct browsing from
the HeadRush's own block/preset picker instead of remembering percentages.
That is only useful with the **Anxiety OD option**; the NAM pedals don't need
it. If you installed the **up to 4** Anxiety OD option, a second checkbox
generates the same set again as `Blocks/ANXIETY OD V2` blocks, for Anxiety OD
V2's hijacked slot. Nothing is renamed or written until you review the
preview and click Apply. A CLI (`nam-library-cli`) is also available for
scripting the same operation (`--find-drives` to list detected drives,
`--v2-blocks` to include the V2 set, or point it at an explicit folder).

## The pedals

### NAM and NAM TWO (Pedalboard)

On the device, add **NAM** and **NAM TWO** from the **Distortion** list. Each
can be added twice (the second copy is titled "NAM 2" / "NAM TWO 2", like any
other pedal and its "2" twin), so a rig holds up to four NAM pedals. They are
identical; the second entry exists only because one list entry can be added
twice at most. Nothing stock is replaced, so every other pedal and every saved
pedalboard behaves as before.

| Knob | Function | Display |
|---|---|---|
| **MODEL** | selects the `.nam` model | model number `1..N` and the file name |
| **INPUT** | input volume | dB, same scale as the FX Loop RETURN |
| **OUTPUT** | output volume | dB, same scale as the FX Loop SEND |
| **CALIB** (OFF / ON) | calibration | see "Gain staging" |

Known quirks: the pedal shows percentages for a few seconds after the device
boots, while it scans the model files; the file name under the number can lag
behind a fast knob turn and catches up when you stop turning or reopen the
page. See [docs/NAM_PEDAL_DISPLAY.md](docs/NAM_PEDAL_DISPLAY.md).

### Anxiety OD option (all models, opt-in)

Tick **Make Anxiety OD run NAM** in the installer (on by default on the MX5
and Gigboard) if you have pedalboards that use Anxiety OD as the NAM engine and
want to keep them. On the device, add the **Anxiety OD** pedal.

| Knob | Function |
|---|---|
| **DRIVE** | selects/scans `.nam` model files |
| **TONE** | input trim |
| **LEVEL** | output trim |
| **Hi-Lo** | calibration (Hi = on), see "Gain staging" |

This is a *hijack*: Anxiety OD loses its real overdrive function board-wide,
on every instance. The two options can be installed together on the Pedalboard.

**2 instances vs up to 4**: the stock firmware allows up to 2 Anxiety OD
blocks on a board, so by default that's 2 NAM instances max, and Anxiety OD
**V2** is left untouched, still available with its original sound. Tick
**Also make Anxiety OD V2 run NAM** to also hijack Anxiety OD V2 (also addable up to twice)
the same way, for up to 4 hijacked NAM instances total — at the cost of losing
Anxiety OD V2's real sound board-wide too.

## NAM quality: Auto / Lite / Full

A2 models come in two sizes: a small one (Lite, cheap enough for several NAM
pedals on one rig) and the full one (the same sound as on a computer, about two
thirds of the board's CPU). Pick how each NAM pedal uses them with the
**AUTO** / **LITE** / **FULL** buttons on its detail page (Pedalboard): one
pedal can run Full while the others run Lite. The choice belongs to the pedal
("NAM", "NAM 2", "NAM TWO", "NAM TWO 2"), not to a rig, and is kept across
reboots.

- **AUTO** (default): Full when it fits, Lite otherwise. A single NAM on a
  mono signal gets Full; with two or more NAMs running, AUTO pedals get Lite. If a Full pedal
  then gets a stereo signal or runs out of CPU, it drops to Lite; press AUTO
  again to retry Full.
- **LITE**: always the small size. No measuring and no reload when NAM pedals
  come and go, for fast rig changes.
- **FULL**: always the full size. Use **one NAM at a time**, with a mono signal
  into it, and turn HeadRush's **Tails** setting **off** (with Tails on, a rig
  change keeps the old rig running next to the new one: two NAMs at once,
  which crackles).

Switching reloads the model with a short fade. Other (non-A2) models sound the
same in every mode. Confirmed on a Pedalboard.

### NAM pedals on the MX5 and Gigboard (experimental)

The installer offers the NAM and Reverb pedals on the MX5 and Gigboard too,
marked **EXPERIMENTAL**: off by default, with a warning when you tick them.
They are the Pedalboard's patches carried over to those firmwares: every
address was found again in the MX5's and the Gigboard's own `Evil` and checked
against it, and the build refuses if anything doesn't match, but **nobody has
run them on a real MX5 or Gigboard yet**. The device may not boot: know the
recovery steps in [docs/RECOVERY.md](docs/RECOVERY.md) first (the Gigboard has
no footswitch recovery mode). Differences from the Pedalboard:

- The parameters are edited in the list on the pedal's detail page, with the
  push knob or by touch, as on any stock pedal there: MODEL / INPUT / OUTPUT /
  CALIB for NAM, DECAY / MIX / DAMPING for Reverb. Elsewhere (assignments,
  for example) they keep the engine's names DRIVE / LEVEL / TONE / GAIN.
- The detail page (model name, Auto / Lite / Full) is scaled to the smaller
  (MX5) or larger (Gigboard) screen.
- A third "NAM" can't be added while NAM and NAM 2 are in use (add NAM TWO).

If you try it, please report what happens (boot, pedals in the Distortion list,
sound, detail page) in an issue.

## Reverb pedals (optional)

Tick **Also add the Reverb pedals** in the installer (or pass
`--reverb-pedal` to the CLI; needs the NAM pedals; on the MX5 and Gigboard see
the experimental note above) to add a **Reverb** pedal at the end of the Reverb
list; like the stock pedals it can be added twice (the second one is
"Reverb 2"). It runs Plate, Hall, Room and
Spring algorithms, picked on the pedal's detail page. Confirmed on a
Pedalboard. They can't be combined with the Anxiety OD option on the
Pedalboard (the two don't fit together in the firmware's spare space). See
[docs/REVERB_PEDAL.md](docs/REVERB_PEDAL.md).

## Footswitch page-turner (optional, Pedalboard only)

Tick **Footswitch page-turner** in the installer (or pass `--page-pedal` to
the CLI) and the Pedalboard also acts as a USB keyboard for the computer it's
plugged into: the 5th footswitch from the left, **upper** row = **Page Up**,
**lower** row = **Page Down**, for turning pages in a PDF. Leave those two
switches unassigned in the HeadRush UI. Both switches light up light blue and
their small screens read **PAGE UP** / **PAGE DOWN**. To put the keys on other
switches there's a calibration mode (and `--page-down-note` / `--page-up-note`
to move the labels) — see [docs/PAGE_PEDAL.md](docs/PAGE_PEDAL.md).

## Optional mods

The installer can add other mods alongside NAM, or instead of it. Tick the
ones you want; mods that don't apply to your model are greyed out. Each mod's
own README has the details.

| Mod | What it does | Models |
|---|---|---|
| NAM pedals | the **NAM** / **NAM TWO** pedals described above | Pedalboard (MX5, Gigboard: experimental) |
| Reverb pedals | the **Reverb** / **Reverb 2** pedals described above; needs the NAM pedals, and not with Anxiety OD on the Pedalboard | Pedalboard (MX5, Gigboard: experimental) |
| Anxiety OD runs NAM (up to 2 instances) | the Anxiety OD option described above | all |
| Also Anxiety OD V2 (up to 4 instances) | see "2 instances vs up to 4" above | all |
| Footswitch page-turner | see "Footswitch page-turner" above | Pedalboard |
| [USB serial console](mods/usb_console/README.md) | root shell over USB, plus a spare serial channel — **anyone with USB access gets root** | MX5 |
| [Remote screen](mods/remote_screen/README.md) | see and operate the device's screen from a computer (browser viewer, no install) | MX5 |
| [Tuner tempo edit](mods/tuner_tempo/README.md) | tap the tuner screen's tempo box to step BPM down/up | MX5 (Gigboard: experimental) |

The MX5 mods were built and tested on an MX5; the installer won't apply the
console and remote screen to other models, and offers the tuner tempo edit on
the Gigboard as experimental. See [mods/README.md](mods/README.md) for what porting
them would take.

## Supported models

| Device | Status |
|---|---|
| HeadRush **Pedalboard** | confirmed on real hardware |
| HeadRush **MX5** | Anxiety OD design confirmed on real hardware; NAM / Reverb pedals experimental, untested |
| HeadRush **Gigboard** | Anxiety OD design confirmed on real hardware; NAM / Reverb pedals experimental, untested |

**Only flash the update file built for _your exact model and firmware_** —
flashing another model's file will almost certainly brick the device.

## Gain staging

**NAM pedals**: INPUT and OUTPUT are dB faders from -60 dB to
+12 dB (0 dB = unity), the same scale and display as the FX Loop SEND/RETURN.
The bottom of the travel is silence.

**Calibration** (the Anxiety OD option's Hi-Lo switch does the same): set the
NAM pedal's **CALIB** switch to **ON** and the pedal calibrates itself from the
`.nam` file's metadata. The input is scaled so the model's own input level
(dBu at 0 dBFS in its training capture) lines up with a 12.2 dBu interface, the
rule the NAM plugin uses, and the output is normalized to the model's stated
loudness (target -18 dB), so switching models keeps roughly the same volume.
Both are capped at +-24 dB, files without that metadata are left untouched, and
INPUT / OUTPUT still trim on top. **OFF** (the default) leaves the signal as is.

**Anxiety OD option**: TONE and LEVEL are both **unity at 50%**, then diverge:

- **0%-50%**: linear amplitude fade from true silence (0%) up to unity/0dB
  (50%) — a plain volume taper, not a dB curve.
- **50%-100%**: dB boost, linear in dB, 0dB (50%) up to **+12dB (100%)**.

| Knob % | Gain |
|---|---|
| 0% | silence |
| 10% | -14.0 dB |
| 20% | -8.0 dB |
| 30% | -4.4 dB |
| 40% | -1.9 dB |
| 50% | 0 dB (unity) |
| 60% | +2.4 dB |
| 70% | +4.8 dB |
| 80% | +7.2 dB |
| 90% | +9.6 dB |
| 100% | +12.0 dB |

## Documentation

- [docs/RECOVERY.md](docs/RECOVERY.md) — what to do if a flash goes wrong.
- [docs/TECHNICAL.md](docs/TECHNICAL.md) — how the Anxiety OD hijack works
  under the hood.
- [docs/ADDITIVE_PEDAL.md](docs/ADDITIVE_PEDAL.md) — how the NAM pedals are
  added to the firmware.
- [docs/NAM_PEDAL_DISPLAY.md](docs/NAM_PEDAL_DISPLAY.md) — the dB faders and
  the model readout, and what doesn't work.
- [docs/QML_PAGES.md](docs/QML_PAGES.md) — the parameter names and detail
  pages of the NAM pedals.
- [docs/REVERB_PEDAL.md](docs/REVERB_PEDAL.md) — the Reverb pedals.
- [docs/PAGE_PEDAL.md](docs/PAGE_PEDAL.md) — the footswitch page-turner.
- [docs/BUILDING.md](docs/BUILDING.md) — building `nam-mod-gui` from
  source.
- [mods/README.md](mods/README.md) — the optional MX5 mods, adding a new
  one, and porting them to other models.

## Disclaimer

This software is provided "as is", without warranty of any kind, express or
implied, including but not limited to the warranties of merchantability,
fitness for a particular purpose, and noninfringement. In no event shall the
authors or contributors be liable for any claim, damages, or other liability
arising from, out of, or in connection with the software or the use or other
dealings in the software.

Flashing custom firmware carries an inherent risk of bricking your device.
By using this software, you accept full responsibility for any damage to
your hardware, including but not limited to a failed flash, data loss, or
voided manufacturer warranty. Proceed at your own risk.

This project is not affiliated with, endorsed by, or supported by inMusic or
HeadRush. Don't ask HeadRush support for help with a modded device: flash the
stock updater back first (see [docs/RECOVERY.md](docs/RECOVERY.md)).

## License

The patch scripts and glue code in this repo are licensed under the
[GNU GPLv3](LICENSE). `nam_core/` is MIT-licensed by its own upstream
project (Steven Atkinson). Everything else statically linked, vendored, or
(on Windows only) redistributed as a DLL -- Eigen, miniz, Nuklear, sha1,
SDL2, curl, xz, OpenSSL, 7-Zip, etc. -- is under its own permissive
license; full texts and per-release-artifact scope are in
[THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md), which ships inside
every release download too.

This project reverse-engineers HeadRush Pedalboard, MX5, and Gigboard firmware
for interoperability, so that NAM models can run on those devices. The GPLv3
covers only this project's own code, not HeadRush's firmware, which stays
under HeadRush's terms and is never distributed here.

Contributions are welcome; [CONTRIBUTING.md](CONTRIBUTING.md) lists what can
and can't go into the repository.
