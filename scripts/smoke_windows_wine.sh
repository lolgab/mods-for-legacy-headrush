#!/usr/bin/env bash
# Launch the Windows release zip under Wine and check the GUI window comes
# up. Catches DLLs missing from the zip, including ones loaded at runtime
# that ldd can't see (v0.3.1 shipped without SDL3.dll and died with
# "Failed loading SDL3 library" before any window appeared).
#
# Needs: wine (64-bit), Xvfb, xdotool, x11-apps (xwd), imagemagick.
# Usage: scripts/smoke_windows_wine.sh nam-mod-gui-windows.zip [screenshot.png]
set -euo pipefail

ZIP=$(realpath "$1")
SHOT=$(realpath -m "${2:-wine-smoke.png}")
EXPECTED_TITLE="NAM Mod Installer for HeadRush"
LAUNCH_TIMEOUT=120

WORK=$(mktemp -d)
export WINEPREFIX="$WORK/prefix" WINEDEBUG=-all DISPLAY=:99
Xvfb :99 -screen 0 1280x800x24 >/dev/null 2>&1 &
XVFB_PID=$!
# Must never fail: under set -e a failing command here replaces the
# script's exit status. wineserver -k is async; -w waits until every Wine
# process is gone, or rm races them still writing into the prefix.
cleanup() {
  wineserver -k 2>/dev/null || true
  timeout 30 wineserver -w 2>/dev/null || true
  kill "$XVFB_PID" 2>/dev/null || true
  rm -rf "$WORK" 2>/dev/null || true
}
trap cleanup EXIT
sleep 2

timeout 300 wineboot -i >/dev/null 2>&1

mkdir "$WORK/app"
unzip -q "$ZIP" -d "$WORK/app"
cd "$WORK/app"
wine nam-mod-gui-windows.exe >"$WORK/wine.log" 2>&1 &
APP_PID=$!

screenshot() { xwd -root -silent | convert xwd:- "$SHOT" || true; }
titles() { xdotool search --name . getwindowname %@ 2>/dev/null | grep -v '^$' | sort -u || true; }

result=""
for _ in $(seq 1 $((LAUNCH_TIMEOUT / 2))); do
  sleep 2
  t=$(titles)
  if grep -qiE 'error' <<<"$t"; then result=fail; break; fi
  if grep -qF "$EXPECTED_TITLE" <<<"$t"; then result=ok; break; fi
  if ! kill -0 "$APP_PID" 2>/dev/null; then result=exited; break; fi
done
sleep 2
screenshot

echo "Windows seen:"; titles | sed 's/^/  /'
case "$result" in
  ok)     echo "OK: '$EXPECTED_TITLE' window is up (screenshot: $SHOT)" ;;
  fail)   echo "FAIL: error dialog shown (screenshot: $SHOT)" >&2 ;;
  exited) echo "FAIL: app exited before showing its window" >&2 ;;
  *)      echo "FAIL: no '$EXPECTED_TITLE' window within ${LAUNCH_TIMEOUT}s" >&2 ;;
esac
if [ "$result" != ok ]; then
  echo "--- wine log ---" >&2; tail -50 "$WORK/wine.log" >&2
  exit 1
fi
