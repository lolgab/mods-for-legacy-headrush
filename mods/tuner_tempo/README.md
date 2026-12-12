# Tuner tempo edit

Makes the tuner screen's tempo box adjustable by touch: tap its left half to
step the tempo down 1 BPM, its right half to step it up 1 BPM. On the stock
firmware the box is read-only (only tap tempo changes it). Independent of the
NAM mod. Install it by ticking **Tuner tempo edit** in the installer (or
`--mods tuner-tempo` on `gui-core-cli`).

| Model | Status |
|---|---|
| MX5 | an earlier version (the stock box wrapped in the same kind of touch area) was confirmed on MX5 2.7 hardware; this install-time version hasn't been flashed yet |
| Gigboard | **experimental**: its tuner page has the same tempo box, and the edit applies the same way, but it hasn't been run on a Gigboard |
| Pedalboard | not offered: its tuner page has no tempo box |

## How it works

Like the NAM pedal pages (see [docs/QML_PAGES.md](../../docs/QML_PAGES.md)),
the installer edits the stock tuner page **on the user's own firmware, at
install time**. Nothing from the stock firmware is stored in this repository.
The code is `nam_qml_override_tuner_tempo()` in `core/qml_override.c`:

1. It finds the tuner page's QML source by a few short strings that only that
   page has, and refuses unless it finds exactly one match.
2. It adds a touch area of our own as the first child of the tempo box:

   ```qml
   MouseArea { anchors.fill: parent; onClicked: parent.prop.translator.unnormalized += mouseX < width / 2 ? -1 : 1 }
   ```

   `parent.prop` is the tempo property the box already shows, so the box
   updates itself. The touch area writes `.unnormalized` (in BPM) rather than
   calling `incValue()`, whose step is a fraction of the whole range:
   `incValue(1, ...)` jumps straight to the end of the range.
3. To make room in the page's fixed-size slot, the edited source loses its
   indentation (nothing else), then is padded back to the slot's size.
4. It breaks the lookup key of the page's precompiled copy, so Qt compiles
   the edited source instead (the same mechanism as the NAM pages).

## Not done: the parameter wheel

Making the wheel adjust tempo would need a change on the C++ side: the tuner
page ties the wheel to the Reference parameter, and the page doesn't expose
the generic encoder-focus mechanism. Touch is what QML alone can reach.

## Recovery

Flashing custom firmware can brick the device. Know the recovery steps in
[docs/RECOVERY.md](../../docs/RECOVERY.md) before flashing. Keep an
unmodified copy of the stock updater. Use at your own risk.
