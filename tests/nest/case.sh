#!/bin/bash
# One situation, on the invisible desktop. usage: nest.sh OUT case.sh NAME   (all of them: all.sh)
# needs wtype, grim and quickshell besides what nest.sh needs
here=$(cd "$(dirname "$0")" && pwd); app=${APP:-$here/../../build/idlescenes}
qml=$(command -v qml || echo /usr/lib/qt6/bin/qml)
export QT_FORCE_STDERR_LOGGING=1
conf=$XDG_CONFIG_HOME/idlescenes/idlescenes.ini; mkdir -p "$(dirname "$conf")"; echo "[General]" > "$conf"
set_() { echo "$1=$2" >> "$conf"; }
windows() { hyprctl -j clients | jq '[.[]|select(.title=="Desktoporama")]|length'; }
locked() { hyprctl -j monitors | jq -e 'any(.[]; (.solitaryBlockedBy // [])|index("LOCK"))' >/dev/null; }
child() { pgrep -u "$UID" -f -- "^$(realpath "$app") --run" | while read -r p; do tr '\0' '\n' < /proc/$p/environ | grep -qx "NEST_RUN=$NEST_RUN" && echo "$p"; done; }
until_() { local n=$(($1 * 10)); shift; for ((i = 0; i < n; i++)); do "$@" && return 0; sleep 0.1; done; return 1; }
gone() { [ -z "$(child)" ]; }
up() { [ "$(windows)" = 2 ]; }
asked() { [ -s "$NEST_OUT/lock.log" ]; }
say() { echo "$name: $1"; }
ok() { local what=$1; shift; if "$@"; then say "ok    $what"; else say "FAIL  $what"; bad=1; fi; }
not() { ! "$@"; }
begin() { "$app" --start "${1:-snow}" 2>> "$NEST_OUT/app.log" & main=$!; until_ 8 up; sleep 1.5; }
# (kept as .txt so that the app's build does not take them for its own)
for f in film lockscreen; do cp "$here/$f.qml.txt" "$XDG_RUNTIME_DIR/$f.qml"; done
name=$1 bad=0; rm -f "$NEST_OUT/lock.log" "$NEST_OUT/app.log"
hyprctl dismissnotify >/dev/null
$qml "$here/desk.qml" >/dev/null 2>&1 & sleep 1.5
case $name in
  lock)       # a real session lock takes the screen, then the scene is gone
    set_ lockCommand "qs -p $XDG_RUNTIME_DIR/lockscreen.qml"
    begin; ok "two windows" up; wtype -k Escape
    ok "locked" until_ 6 locked; ok "the scene ended" until_ 5 gone
    ok "still locked when it had" locked; until_ 10 not locked; ok "nothing left after unlocking" test "$(windows)" = 0 ;;
  nolock)     # no lock takes: it says so and stays black until the next key
    begin; wtype -k Escape; sleep 1; ok "black while it tries" test "$(grim -o LEFT -t ppm - | tail -c +18 | tr -d '\0' | wc -c)" = 0
    sleep 20; ok "still there" not gone; grim -o LEFT "$NEST_OUT/nolock.png"; ok "asked for a lock" asked
    wtype -k Escape; ok "a key lets go" until_ 3 gone ;;
  off)        # lock on exit switched off
    set_ lockOnExit false; begin; wtype -k Escape; ok "gone at once" until_ 2 gone; ok "nothing asked to lock" not asked ;;
  killed)     # the scene dies
    begin; kill -KILL $(child); ok "a lock was asked for" until_ 3 asked ;;
  hung)       # the scene stops answering
    begin; kill -STOP $(child); ok "a lock was asked for" until_ 55 asked; ok "the stuck scene is gone" gone ;;
  away)       # somebody goes to another workspace
    begin; hyprctl dispatch 'hl.dsp.focus({ workspace = "9" })' >/dev/null; ok "it locks" until_ 4 asked ;;
  stop)       # `--stop`, and only one at a time
    begin; "$app" --start rain; sleep 1; ok "still one scene" test "$(child | wc -l)" = 1
    set_ x 1; "$app" --stop; ok "a lock was asked for" until_ 3 asked ;;
  idle)       # starts by itself once idle, any key ends it
    set_ idleStart true; set_ idleMinutes 1; IDLESCENES_MINUTE=10000 "$app" --background 2>> "$NEST_OUT/app.log" & sleep 7; wtype -k a; sleep 7
    ok "a key put it off" gone; ok "started when idle" until_ 8 up; sleep 2
    wtype -k a; ok "any key ends it, and locks" until_ 4 asked ;;
  film)       # something holds the screen on
    set_ idleStart true; set_ idleMinutes 1; qs -p "$XDG_RUNTIME_DIR/film.qml" >/dev/null 2>&1 & sleep 2
    IDLESCENES_MINUTE=5000 "$app" --background 2>> "$NEST_OUT/app.log" & sleep 14
    ok "did not start over a film" gone; kill %2; ok "started once it was over" until_ 9 up ;;
  quiet)      # nothing on disk, nobody talked to
    set_ lockOnExit false; stamp=$XDG_RUNTIME_DIR/stamp; touch "$stamp"; sleep 1.1
    begin rain; pid=$(child); wide=$(ss -tuapn 2>/dev/null | grep -c "pid=$pid,\|pid=$main,")
    ok "the scene was there to look at" test -n "$pid"; ok "no internet sockets" test "$wide" = 0
    files=$(find "$XDG_RUNTIME_DIR" -newer "$stamp" -type f ! -path '*/hypr/*' ! -path '*/dconf/*' ! -name 'gamescope*' ! -path '*/home/.cache/*' 2>/dev/null; ls -l /proc/$pid/fd | grep -oE '/(tmp|home|run)/[^ ]*\.(ppm|png|jpg)')
    ok "no picture or other file left about: $(echo $files)" test -z "$files"
    wtype -k Escape; until_ 4 gone; ok "caches hold no pictures" test -z "$(find "$HOME" -type f \( -name '*.ppm' -o -name '*.png' -o -size +2M \))" ;;
  settings)   # the window, and Start now stepping out of the picture
    set_ lockOnExit false; "$app" 2>> "$NEST_OUT/app.log" & sleep 2.5; grim -o LEFT "$NEST_OUT/settings.png"
    ok "one window" test "$(windows)" = 1; hyprctl -j clients | jq -c '.[]|[.title,.size,.at]'
    "$app"; sleep 0.5; ok "a second start only shows the first" test "$(windows)" = 1
    wtype -M shift -k Tab -m shift; sleep 0.2; wtype -k space; ok "Start now starts" until_ 6 up; sleep 1.5; grim -o LEFT "$NEST_OUT/started.png"
    wtype -k Escape; ok "it ends" until_ 4 gone; sleep 1; ok "the window is back" test "$(windows)" = 1 ;;
  switch)     # turning idle start on and off, with the keyboard
    auto=$XDG_CONFIG_HOME/autostart/idlescenes.desktop; "$app" 2>> "$NEST_OUT/app.log" & main=$!; sleep 2.5
    back() { for _ in $(seq "$1"); do wtype -M shift -k Tab -m shift; sleep 0.15; done; wtype -k space; sleep 0.6; }
    back 3; ok "it is on" grep -q idleStart=true "$conf"; ok "starts with the session" grep -q -- --background "$auto"; cat "$auto" | grep Exec
    grim -o LEFT "$NEST_OUT/on.png"
    hyprctl dispatch 'hl.dsp.window.close()' >/dev/null; sleep 1; ok "the window closed" test "$(windows)" = 0; ok "it goes on waiting" kill -0 $main
    "$app"; sleep 1; ok "the window is back" test "$(windows)" = 1
    wtype -k space; sleep 0.6; ok "it is off" grep -q idleStart=false "$conf"; ok "no longer starts with the session" test ! -e "$auto"
    hyprctl dispatch 'hl.dsp.window.close()' >/dev/null; sleep 1; ok "closing ends it" not kill -0 $main ;;
  portal)     # without grim: through the desktop portal, whose file is taken away again
    set_ lockOnExit false; rm -f "$NEST_OUT/portal-asked"
    python3 "$here/portal.py" & sleep 1; grim -o LEFT -t ppm "$XDG_RUNTIME_DIR/before.ppm"
    PATH=$here/bin "$app" --start snow 2>> "$NEST_OUT/app.log" & ok "two windows" until_ 15 up; sleep 1.5
    grim -o LEFT "$NEST_OUT/L.png"; grim -o RIGHT "$NEST_OUT/R.png"; wtype -k Escape; until_ 4 gone
    ok "it was asked" test -s "$NEST_OUT/portal-asked"
    ok "the left screen is in its place" python3 -c "
import sys; from PIL import Image, ImageChops
a, b = (Image.open(p).convert('RGB') for p in sys.argv[1:]); h = ImageChops.difference(a, b).convert('L').histogram(); sys.exit(sum(h[9:]) > 0.02 * sum(h))" "$XDG_RUNTIME_DIR/before.ppm" "$NEST_OUT/L.png"
    ok "no picture left" test -z "$(find "$HOME" "$XDG_RUNTIME_DIR" /tmp -maxdepth 4 -not -path "/tmp/nest.*/home/mine.png" -not -path "/tmp/nest.*/home/link.png" -name '*.png' -newer "$conf" 2>/dev/null | tee "$NEST_OUT/left.txt")" ;;
  portalold|portallink)   # the portal hands over somebody's own file, or a link to it: it stays
    set_ lockOnExit false; rm -f "$NEST_OUT/portal-asked"; mine="$HOME/mine.png"; given=$mine; echo old > "$mine"
    [ $name = portallink ] && given=$HOME/link.png && ln -s "$mine" "$given"
    sleep 1; PORTAL_OLD=$given python3 "$here/portal.py" & sleep 2
    PATH=$here/bin "$app" --start snow 2>> "$NEST_OUT/app.log" & ok "two windows" until_ 15 up; sleep 1.5
    wtype -k Escape; until_ 4 gone; ok "it was asked" test -s "$NEST_OUT/portal-asked"
    ok "it was written to just now" test "$(stat -c %s "$mine")" -gt 100
    ok "the file is still there" test -f "$given" -a -f "$mine" ;;
esac
exit $bad
