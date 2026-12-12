# The additive NAM pedals (NAM / NAM TWO)

Two genuinely new pedals, **NAM** and **NAM TWO** (two registry pairs: the
firmware builds every pedal as "X" and "X 2", so there are four instances,
"NAM", "NAM 2", "NAM TWO", "NAM TWO 2"), added to the Pedalboard 2.7
firmware without sacrificing any stock pedal. They appear in the *Distortion*
list, behave like any other pedal (add, move, bypass, save a rig) and run
Neural Amp Modeler audio. This is what `gui-core-cli` and the installer do by
default on the Pedalboard; the Anxiety OD hijack is the opt-in alternative
(`--anxiety-hijack`, "Also make Anxiety OD run NAM"), and the two can be
installed together. Confirmed on real hardware as far as the "Status" table
says; see there.

The hijack design (Anxiety OD) is described in [TECHNICAL.md](TECHNICAL.md);
the display side of this pedal (dB faders, Drive readout) is in
[NAM_PEDAL_DISPLAY.md](NAM_PEDAL_DISPLAY.md).

Code: `core/spy_patch.c` / `.h` (all firmware patches), `tools/gui_core_cli.c`
(`--additive`), `core/patch_pipeline.c` (`additive_nam`),
`core/launcher_script.c`, `patch/engine_stub.S`, `patch/nam_preload.cpp`,
`patch/nam_hook.cpp`, `tools/modfac_spy_cli.c` (experiments).

## How the pedal is put together

Everything below is a binary patch of `/usr/Evil/Evil` plus two preloaded
libraries. Nothing is hijacked: the new pedals are added next to the stock
ones.

1. **Registry.** The firmware builds every pedal prototype once at boot from
   tables indexed by a pedal *id*. The patcher extends those tables with the
   new names (pedals come in pairs "X" and "X 2") and moves the end of the id
   range up wherever the firmware hard-codes it; every patched site is checked
   against its expected stock value before it is written (`core/spy_patch.c`).
2. **Picker.** The block-type popup lists pedals *by name*, from per-category
   name lists built at startup, not from the id tables. A hook appends the new
   names to the Distortion list, so "NAM" and "NAM TWO" appear at its end (each
   one's "2" twin is made by adding it again). A pair can be appended to the
   Reverb list instead, through the same hook
   ([REVERB_PEDAL.md](REVERB_PEDAL.md)).
3. **Second instance logic.** The mapping from picker entry to pedal id is
   adjusted so the new pairs get stock pair behavior. A single entry owning
   four ids was tried (v22) and abandoned: the picker row greys out after two
   uses and the logic that does it was never found. The shipped design is
   therefore two pairs, as in the v23-v28 builds ("NAM A" / "NAM B" then, "NAM"
   / "NAM TWO" now), which gives four instances per rig. A build with a single
   pair ("NAM" / "NAM 2") was tried and on hardware only the "NAM" entry showed
   up; the cause was not found, and the two-pair layout is the one confirmed
   to work.
4. **Property nodes.** A pedal needs nodes in the state tree
   (`/Engine/Patch/...`, `/Engine/MixerCtrl/<name>/<param>`). Stock code
   creates them in code, so ids with no code got a blank, transparent,
   uneditable pedal. Hooks register the new names with Glorious Drive's
   parameter list (Drive, Level, Tone, Gain, Hi-Cut, On, Colour) and add the
   new pedals to the list of pedal storages the firmware activates at boot;
   without that, saving a rig crashed.
5. **Audio.** The new pedal type gets a copy of Glorious Drive's engine whose
   `process()` is redirected to our code. `libnam_preload.so` (injected with
   `LD_PRELOAD`, only into `/usr/Evil/Evil`) loads `libnam_hook.so` and
   connects `nam_process_eng` to it, using the env var
   `NAM_HOOK_SLOT_ENG_ADDR`. The block size on hardware is 48 frames.
   Per-engine state is kept by engine pointer.
6. **Knobs.** The pedal maps Drive = model, Level = input volume, Tone =
   output volume (the editor lists Level before Tone, so the input comes
   first). The default 0.5 must land on a real model, so the model knob sweeps
   the files by index.
7. **Display.** Level / Tone read in dB and Drive shows the model number and
   file name, by rewriting translator descs at runtime from a watcher thread
   in the hook library: [NAM_PEDAL_DISPLAY.md](NAM_PEDAL_DISPLAY.md).

## Status

| Piece | State |
|---|---|
| Registry, picker entry, two instances per pedal, rig save, FX-Loop | confirmed on hardware (v21, v23) |
| two pairs (four instances), as the earlier NAM A / NAM B build | confirmed (v23) |
| single pair "NAM" / "NAM 2" (`ids = 2` engine class) | **failed**: only "NAM" showed up; not shipped |
| the shipped layout, two pairs "NAM" / "NAM TWO" (same code path as NAM A / NAM B) | confirmed on hardware (v0.2.1) |
| combined with the Anxiety OD hijack | built; **not yet flashed on hardware** |
| NAM audio, level / input trim | confirmed (v25, v26) |
| dB faders on Level / Tone | confirmed (v27/v28 and later hot-deployed libs) |
| Calibration on the Gain Low/High switch (High = on): input + output normalization | confirmed on hardware |
| Drive readout (number + file name) | hot-deployed only; consistency of the last build unconfirmed |
| Captions MODEL / INPUT / OUTPUT / CALIB | set at install time by the QML edit ([QML_PAGES.md](QML_PAGES.md)) |
| Pedal art | drawn by our own QML (`pedal_art.qml`) in place of the generic picture |
| In the GUI | shipped since v0.2.1, on by default on the Pedalboard |

## Other models (MX5, Gigboard): experimental

The same patches are offered on the MX5 and the Gigboard, marked experimental in the installer and opt-in
(`--nam-pedals` on the CLI). **Never run on either device.** All addresses and expected stock words are per model, in
`core/spy_targets.c` (a `SpyTarget` each; `core/spy_patch.c` holds only the logic). The Pedalboard's are the hand-made
ones; the build of its image is byte-identical to before the split.

The MX5's and Gigboard's were derived from the Pedalboard's: same source, different builds. Each site was mapped by
matching masked instruction windows (branch / movw immediates and address literals as wildcards) near an anchor map
of the two binaries, then checked structurally: the same instruction and immediate at every id site (registers may
differ), the same call target at every hooked call, the same type array, name / short-name arrays and editor paths,
the same equality pattern in every id-indexed table and the same number of readers, the same Glorious Drive engine
code and setters (so the hook library's view of the engine holds), the activate-all walk calling the same function
177 times. A reverse scan found no id-range constant on those models that the Pedalboard doesn't have. Sites whose
code is compiled differently there were resolved by hand and checked instruction by instruction: the name-array loop
bound, the P1 name search and the two T5 readers (both models), and on the Gigboard also the two StateMap-sized
allocations and the registry constructor's memset size. Differences:

- Descriptor table P3 and its only reader do not exist there: nothing to relocate for it.
- Hook D (the picker retrying the next two ids) is not installed: the stock picker refuses a third "NAM" while NAM
  and NAM 2 are in use, and 4-instance pedals are refused.
- QML: the detail page and Rig block go in (the page is scaled to the editor area); the encoder tiles do not exist,
  so the detail page carries the stock parameter list for the push knob, and the editor redirect also checks the pedal
  type because Glorious Drive has a real editor in the shared slot there ([QML_PAGES.md](QML_PAGES.md)). The pages
  are checked offline with `tools/qml_harness` against each model's own QML.

## Open items

* Drive readout can show the previous model's name until the value moves again;
  needs a UI repaint trigger or a decision to show the number only.
* A generalization to N pairs (the registry constants derive from the pair
  count, but the node-registration hooks still assume the ids 167.. of the
  pairs they are given and seven parameters (Glorious Drive's), which is fine
  for up to `NAM_MAX_PAIRS`).
* Debug logging (`[nam_disp]`, `[nam_eng]`) should be trimmed before release.
