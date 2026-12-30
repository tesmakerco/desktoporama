#!/bin/bash
# Runs a command on an invisible desktop of its own: two screens, no real display, no
# real session. Nothing in here can reach the desktop somebody is using:
#   own runtime folder   no live Wayland socket, no systemd user session
#   own session bus      no live portal, tray or lock service
#   no system bus        no logind, so nothing can lock the real session
#   tests/nest/bin       stands in front of every lock command there is
# usage: nest.sh OUT_DIR COMMAND...    (needs gamescope and Hyprland)
set -u
here=$(cd "$(dirname "$0")" && pwd)
out=$(mkdir -p "$1" && cd "$1" && pwd); shift
if [ "${NEST_INNER:-}" != 1 ]; then
  run=$(mktemp -d /tmp/nest.XXXXXX); chmod 700 "$run"
  mkdir -p "$run/config" "$run/home"
  env -u WAYLAND_DISPLAY -u DISPLAY -u HYPRLAND_INSTANCE_SIGNATURE -u DBUS_SESSION_BUS_ADDRESS \
    -u QT_QPA_PLATFORMTHEME -u QT_STYLE_OVERRIDE \
    NEST_INNER=1 NEST_RUN="$run" XDG_RUNTIME_DIR="$run" XDG_CONFIG_HOME="$run/config" HOME="$run/home" \
    DBUS_SYSTEM_BUS_ADDRESS=unix:path=/nonexistent LIBSEAT_BACKEND=none AQ_DRM_DEVICES=/dev/null \
    HYPRLAND_NO_SD_VARS=1 HYPRLAND_NO_SD_NOTIFY=1 HYPRLAND_NO_CRASHREPORTER=1 \
    PATH="$here/bin:$PATH" NEST_OUT="$out" \
    timeout -k 5 "${NEST_LIMIT:-300}" dbus-run-session -- "$0" "$out" "$@" 3>&2 2> "$out/noise.log"
  code=$?
  # only processes that live in this runtime folder
  for p in /proc/[0-9]*; do
    [ -r "$p/environ" ] || continue
    if { tr '\0' '\n' < "$p/environ"; } 2>/dev/null | grep -qx "NEST_RUN=$run"; then kill "${p#/proc/}" 2>/dev/null; fi
  done
  sleep 0.5
  rm -rf "$run"
  exit $code
fi
unset NEST_INNER
gamescope --backend headless --expose-wayland -W 1920 -H 1080 -r 60 -- sleep 100000 > "$out/gamescope.log" 2>&1 &
for _ in $(seq 80); do sock=$(ls "$XDG_RUNTIME_DIR" | grep -E '^gamescope-[0-9]+$' | head -1); [ -n "$sock" ] && break; sleep 0.1; done
[ -n "$sock" ] || { echo "nest: gamescope did not start" >&2; exit 9; }
gcc -shared -fPIC -O1 -o "$XDG_RUNTIME_DIR/cap.so" "$here/cap.c" -ldl || exit 9
WAYLAND_DISPLAY=$sock LD_PRELOAD=$XDG_RUNTIME_DIR/cap.so Hyprland --config "$here/hyprland.lua" > "$out/hyprland.log" 2>&1 &
for _ in $(seq 100); do
  wl=$(ls "$XDG_RUNTIME_DIR" | grep -E '^wayland-[0-9]+$' | head -1)
  sig=$(ls "$XDG_RUNTIME_DIR/hypr" 2>/dev/null | head -1)
  [ -n "$wl" ] && [ -n "$sig" ] && break; sleep 0.1
done
[ -n "$wl" ] || { echo "nest: Hyprland did not start" >&2; exit 9; }
export WAYLAND_DISPLAY=$wl HYPRLAND_INSTANCE_SIGNATURE=$sig XDG_CURRENT_DESKTOP=Hyprland QT_QPA_PLATFORM=wayland
sleep 1
hyprctl output create headless LEFT >/dev/null; hyprctl output create headless RIGHT >/dev/null
sleep 1
sleep 0.5
"$@" 2>&3
