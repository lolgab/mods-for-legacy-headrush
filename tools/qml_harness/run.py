#!/usr/bin/env python3
"""qml_harness -- run the patched BlockDetails page of a patched `Evil` on the desktop, with Evil's C++ side mocked.

  run.py <patched Evil> --model mx5|gigboard|pedalboard [--work DIR] [--qt DIR] [--only SCENARIO] [-v]

Extracts the binary's Qt resources (tools/qrc_extract.py) into a work directory, points the detail-page URLs
(file:///usr/Evil/Resources/...) at patch/ui/, and opens BlockDetails.qml (launcher.cpp, Qt 5, offscreen) once per
scenario: a NAM pedal, a Reverb pedal and Glorious Drive (whose editor slot the additive pedals share). Each run walks
the page with the push encoder the way the C++ page does and saves a screenshot to <work>/shots/. Exit status 1 if a
check fails. The work directory holds the user's own firmware files: keep it out of the repository.

Get the patched Evil from an image built with `gui-core-cli ... --keep-work-dir` (debugfs -R "dump /usr/Evil/Evil
<out>" on <work dir>/verify_rootfs.bin). Needs Qt 5 with QtQuick.Controls 1 and QtGraphicalEffects (Homebrew: qt@5)
and a C++ compiler: the launcher is built into the work directory on first use.
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.dirname(HERE))
import qrc_extract  # noqa: E402

PARAMS = ["Drive", "Level", "Tone", "Gain", "Hi-Cut"]


def values(pedal, colour):
    """Engine state for one pedal in block 1, selected."""
    v = {
        "/Engine/RedirCtrl/CurModule": {"index": 1},
        "/Engine/Patch/Chain/ModuleType1": {"string": pedal, "index": 42},
        "/Engine/RedirCtrl/CurModuleUIFile": {"string": "../Pages/ModuleEditors/MorningGlory"},
        "/Engine/RedirCtrl/NumEditParams": {"unnormalized": len(PARAMS)},
        "/Engine/RedirCtrl/CurrentModuleColour": {"index": colour},
        "/Engine/PresetCtrl/CurrentBlockPresetName": {"string": "Default"},
    }
    for i, n in enumerate(PARAMS, 1):
        two = n in ("Gain", "Hi-Cut")
        v["/Engine/RedirCtrl/ParamName%d" % i] = {"string": n}
        v["/Engine/RedirCtrl/ParamRedirected%d" % i] = {
            "value": 0.5, "string": "High" if two else "50%", "stringNoUnits": "High" if two else "50",
            "stringUnits": "" if two else "%", "valueType": "TwoStateValue" if two else "Value", "index": 1, "state": True,
            "entries": ["Off", "On"] if n == "Hi-Cut" else ["Low", "High"], "numEntries": 2}
        v["/Engine/Patch/%s/%s" % (pedal, n)] = {"string": "High" if two else "50%", "index": 1, "unnormalized": 2}
    return v


SCENARIOS = {
    # name: (pedal type, expect our page, names on the parameter tiles (MX5 / Gigboard), in slot order,
    #        what pressing each of our page's buttons chooses, in encoder order)
    "nam": ("NAM", True, ["Model", "Input", "Output", "Calib"], ["auto", "lite", "full"]),
    "reverb": ("Reverb", True, ["Decay", "Mix", "Damping"], [0, 1, 2, 3]),
    "glorious": ("Glorious Drive", False, PARAMS, []),
}
# the first tile's value text (MX5 / Gigboard): NAM shows the model the page derives (Drive 2 -> "Plexi Lead" in the
# list run_main writes), the others keep the stock text
FIRST_VALUE = {"nam": "2 Plexi Lead", "reverb": "50 %", "glorious": "50 %"}


def run_one(args, work, name):
    pedal, ours, tiles, buttons = SCENARIOS[name]
    # our pages end the encoder's walk at their last tile; the stock list keeps its 10 slots (5 of them empty here)
    nparams = len(tiles) if ours else None
    shot = os.path.join(work, "shots", "%s-%s.png" % (args.model, name))
    cfg = "var qrc = %s;\nvar model = %s;\nvar shot = %s;\nfunction values() { return %s; }\n" % (
        json.dumps("file://" + os.path.join(work, "qrc") + "/"), json.dumps(args.model), json.dumps(shot),
        json.dumps(values(pedal, 5)))
    with open(os.path.join(work, "config.js"), "w") as f:
        f.write(cfg)
    # the parameter faders draw their text through a ShaderEffect, which needs OpenGL: the offscreen platform has
    # none, so on macOS a (briefly shown) cocoa window is used
    env = dict(os.environ, QT_QPA_PLATFORM="cocoa" if sys.platform == "darwin" else "offscreen",
               QML2_IMPORT_PATH=os.path.join(HERE, "mocks"), QML_DISABLE_DISK_CACHE="1")
    for _attempt in range(2):  # the window system occasionally drops a run on macOS: try once more
        try:
            p = subprocess.run([args.launcher, work], env=env, capture_output=True, text=True, timeout=60)
            log = p.stdout + p.stderr
        except subprocess.TimeoutExpired as e:
            log = (e.stdout or b"").decode() + (e.stderr or b"").decode() + "\nTIMEOUT"
        m = re.search(r"RESULT (\{.*\})", log)
        if m:
            break
    res = json.loads(m.group(1)) if m else {"error": "no result"}
    # warnings from our pages, or script errors anywhere on the page
    ui = os.path.join(work, "Resources")
    warn = []
    for l in log.splitlines():
        # a NAM quality button loads a file that never exists: the hook only watches the open (nam_ui.qml)
        if "/nam_mode/" in l and "Cannot open" in l:
            continue
        if (ui in l or "Error" in l) and "RESULT" not in l and l not in warn:
            warn.append(l)

    fails = []
    if "error" in res:
        fails.append(res["error"])
    else:
        if res["ours"] != ours:
            fails.append("page: expected %s, got %s" % ("ours" if ours else "the stock editor", "ours" if res["ours"] else "stock"))
        if args.model != "pedalboard":
            shown = [n for n in res.get("slots", []) if n is not None]
            if shown != tiles:
                fails.append("tiles show %s, expected %s" % (shown, tiles))
            first = (res.get("values") or [None])[0]
            if first != FIRST_VALUE[name]:
                fails.append("first tile's value reads %r, expected %r" % (first, FIRST_VALUE[name]))
            if not res["subPageLoaded"]:
                fails.append("no editor loaded")
            want = [] if nparams is None else ["param%d" % i for i in range(nparams)]
            params = [t for t in res["walk"] if t.startswith("param")]
            if nparams is not None and params != want:
                fails.append("knob reaches %s, expected %s" % (params, want))
            if nparams is None and not params:
                fails.append("knob reaches no parameter")
            if "colour" not in res["walk"] or "cancel" not in res["walk"]:
                fails.append("knob does not reach colour and Cancel: %s" % res["walk"])
            if res["navigationMax"] != res["navIndex_Cancel"]:
                fails.append("C++ navigation max %s != Cancel %s" % (res["navigationMax"], res["navIndex_Cancel"]))
            # each parameter is pressed twice: the first press gives it the encoder, the second takes it back (-1)
            if nparams is not None and res.get("backFromColour") != nparams - 1:
                fails.append("one step back from the colour picker lands on slot %s, expected %d"
                             % (res.get("backFromColour"), nparams - 1))
            # our page's buttons come between the preset selector and the parameters
            ui = [t for t in res["walk"] if t.startswith("ui")]
            if ui != ["ui%d" % i for i in range(len(buttons))]:
                fails.append("knob reaches buttons %s, expected %d" % (ui, len(buttons)))
            elif res["walk"][1:1 + len(ui)] != ui:
                fails.append("buttons not right after the preset selector: %s" % res["walk"])
            want_ui = [{"nav": i, "chose": b} for i, b in enumerate(buttons)]
            if res.get("ui", []) != want_ui:
                fails.append("button presses %s, expected %s" % (res.get("ui"), want_ui))
            edits = [e for e in res.get("presses", []) if e.startswith("editParameter") and e != "editParameter -1"]
            if nparams is not None and edits != ["editParameter %d" % i for i in range(1, nparams + 1)]:
                fails.append("presses edit %s" % edits)
    fails += ["warning: " + w for w in warn]
    print("%s %s/%s: %s" % ("PASS" if not fails else "FAIL", args.model, name,
                            json.dumps({k: res.get(k) for k in ("walk", "slots", "values")})))
    for f in fails:
        print("    " + f)
    if args.verbose:
        print(log)
    return not fails


def build_launcher(qt, work):
    out = os.path.join(work, "launcher")
    src = os.path.join(HERE, "launcher.cpp")
    if os.path.exists(out) and os.path.getmtime(out) >= os.path.getmtime(src):
        return out
    lib = os.path.join(qt, "lib")
    mods = ["QtCore", "QtGui", "QtQml", "QtQuick"]
    if os.path.isdir(os.path.join(lib, "QtCore.framework")):
        flags = ["-F" + lib, "-Wl,-rpath," + lib] + ["-I%s/%s.framework/Headers" % (lib, m) for m in mods]
        flags += [x for m in mods for x in ("-framework", m)]
    else:  # Linux-style layout
        inc = os.path.join(qt, "include")
        flags = ["-I" + inc] + ["-I%s/%s" % (inc, m) for m in mods] + ["-L" + lib, "-Wl,-rpath," + lib]
        flags += ["-l" + m.replace("Qt", "Qt5") for m in mods]
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-fPIC", src, "-o", out] + flags, check=True)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("evil")
    ap.add_argument("--model", required=True, choices=["mx5", "gigboard", "pedalboard"])
    ap.add_argument("--work")
    ap.add_argument("--qt", default="/opt/homebrew/opt/qt@5", help="Qt 5 prefix (frameworks in lib/)")
    ap.add_argument("--only", choices=sorted(SCENARIOS))
    ap.add_argument("--ui", default=os.path.join(REPO, "patch", "ui"), help="our pages (default: patch/ui)")
    ap.add_argument("-v", "--verbose", action="store_true")
    args = ap.parse_args()

    work = args.work or tempfile.mkdtemp(prefix="qml-harness-")
    qrc = os.path.join(work, "qrc")
    if not os.path.isdir(qrc):
        sys.argv = ["qrc_extract", args.evil, qrc]
        qrc_extract.main()
    # our pages, with the device paths pointed at the work directory
    res = os.path.join(work, "Resources")
    tmp = os.path.join(work, "tmp")
    os.makedirs(os.path.join(tmp, "nam_mode"), exist_ok=True)
    os.makedirs(os.path.join(work, "shots"), exist_ok=True)
    os.makedirs(res, exist_ok=True)
    for f in os.listdir(args.ui):
        if f.endswith(".qml"):
            t = open(os.path.join(args.ui, f)).read().replace("file:///tmp/", "file://" + tmp + "/")
            t = t.replace("qrc:/", "file://" + qrc + "/")
            open(os.path.join(res, f), "w").write(t)
    with open(os.path.join(tmp, "nam_models.qml"), "w") as f:
        f.write('import QtQuick 2.2\nQtObject { property var names: ["AC30 Brit", "Plexi Lead", "Clean Twin"] }\n')
    with open(os.path.join(tmp, "nam_mode_state.qml"), "w") as f:
        f.write('import QtQuick 2.2\nQtObject { property var modes: ({"NAM": 2}) }\n')
    for d, _dirs, files in os.walk(qrc):
        for f in files:
            if f.endswith(".qml"):
                p = os.path.join(d, f)
                t = open(p, encoding="utf-8", errors="surrogateescape").read()
                if "file:///usr/Evil/Resources/" in t:
                    open(p, "w", encoding="utf-8", errors="surrogateescape").write(
                        t.replace("file:///usr/Evil/Resources/", "file://" + res + "/"))
    for f in ("test_block_details.qml", "MockEvil.qml", "CppPage.qml"):
        shutil.copy(os.path.join(HERE, f), work)
    args.launcher = build_launcher(args.qt, work)

    ok = all([run_one(args, work, n) for n in ([args.only] if args.only else SCENARIOS)])
    print("screenshots: %s" % os.path.join(work, "shots"))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
