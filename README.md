# Desktoporama

A library of vivariums. A vivarium is a screensaver with something living in it: snow, rain with a
fish tank, or worms, over a frozen picture of your desktop. Leave it alone and it slowly takes the
desktop over; touch it and, after a while, you can play in it.

This is the app for any Linux desktop, with a window of its own. On Omarchy there is also
[Desktoporama for Omarchy](https://github.com/tesmakerco/desktoporama-omarchy), which sits in the bar. That
one also has Ants, settings for each vivarium and a guide to make your own. None of that is in here yet.

![Snow piling up over a desktop](docs/snow.jpg)

| Rain and the fish tank | Worms digging up the desktop | Settings |
|---|---|---|
| ![Rain](docs/rain.jpg) | ![Worms](docs/worms.jpg) | ![Settings](docs/settings.png) |

Works on Linux. Tried so far on Hyprland only; GNOME, KDE and X11 are written for but have
not been tried, and Windows is not done yet. Reports and fixes are welcome.

## Build and run

```
cmake -S . -B build && cmake --build build -j
build/idlescenes                    # settings window
build/idlescenes --start worms      # start now (snow, rain, worms; none: the chosen one)
build/idlescenes --stop
build/idlescenes --background       # only wait for an idle computer
```

Needs Qt 6.6 or later (Quick, Controls, Widgets, Shader Tools), a C++20 compiler, CMake and
cargo; on Linux also wayland-client, wayland-protocols and, for X11 idle, xcb-screensaver.
Nothing is downloaded. On Arch and its relatives:

```
sudo pacman -S --needed base-devel cmake rust qt6-base qt6-declarative qt6-shadertools wayland wayland-protocols libxcb grim
```

On Wayland, `grim` is used to take the picture where the compositor
allows it (Hyprland, Sway); otherwise the desktop portal, which may ask once for permission.

Esc leaves. Started by hand a scene can be played at once. Started by an idle computer, any
key or mouse movement ends it for the first 2 minutes.

**If you had Idle Scenes:** this is the same app with a new name. Pull, build again, and your settings
and "start when idle" stay as they were. The program is still called `idlescenes`, and GitHub sends the
old address on to this one.

## How to play

Anyone can join once the scene is interactive. Keyboard players join on their
first key. Esc always leaves; Q does too, except with the worms, where it swaps the gun.

### Snow

| Player | Looks like | Move | Jump | Drop through a platform |
|---|---|---|---|---|
| Mouse | snowball with a **red** cap (red scarf as a snowman) | move the pointer; it heads there | click | — |
| Keyboard 1 | **blue** cap | **A** / **D** | **W** or **Space** | **S** |
| Keyboard 2 | **green** cap | **Left** / **Right** | **Up** or **Enter** | **Down** |

- **Goal:** plant your flag higher than anyone else's. The highest flag on the
  screen has a gold top.
- You are a snowball. Eat the big six-armed **crystals** that drift down and lie
  about for 24 s; ordinary flakes and other snowballs are not food. Eight or so
  make you a snowman.
- A snowman also eats snowballs and smaller snowmen, and must keep away from
  bigger ones. At full size it gets a gold star and 12 seconds to climb (the
  computer's get 6). Then it plants its flag where it stands, bursts into
  crystals, and you start again as a snowball from that flag. Planting next to
  somebody else's flag takes it down. Five flags each at most; the oldest goes.
- **Jump again in the air** for one extra hop. It also breaks a fall. Let go of
  the key early for a low jump. The mouse jumps as high as the pointer is, and a
  click well below you drops you through the platform.
- **Land on somebody's head**, snowmen too, to knock crystals out of them.
- Falls: about 460 to 500 px does no harm (deep snow is softer still). Further
  cracks off a quarter of you as crystals and stuns you briefly. Only nearly
  twice that far is a splat.
- Eaten or splatted, you come back after 3 seconds, at your newest flag.
- Leave your character alone for a few seconds (4 s for the mouse) and it looks
  after itself.
- Scenery: snow piles on the ground and slides when a slope gets too steep;
  pines sprout on the pile, catch snow on their boughs and shed it around them,
  and get buried as the pile rises, with new ones sprouting elsewhere later.

### Rain / fish tank

| Player | Looks like | Swim | Burst of speed |
|---|---|---|---|
| Mouse | **teal** fish with a yellow fin | move the pointer; it swims there | click |
| Keyboard 1 | **pink** fish | **W A S D** | **Space** |
| Keyboard 2 | **green** fish | **Arrow keys** | **Enter** |

- Rain first washes the text and icons off your screen; what washes off sinks
  as silt and builds up the sand floor. The water rises, and whatever it
  reaches becomes the tank. Platform sections turn into rock ledges with coral,
  which are solid; fish swim round them, crabs walk them, eggs are laid on them.
- **Goal:** fill the reef with your pearls. Eat smaller fish until you are full
  size (the marker over you turns gold). A shell in your colour opens and glows
  somewhere on the reef; swim to it to leave a pearl there for good. You start
  small again from that shell, with two young of your colour following (five at
  most). Eight pearls each stay; then the oldest goes.
- Your **young** are spare lives: a hunter that catches you gets one of them.
- Dots over fish near you: **your colour** is food, **red** can eat you,
  **amber** is poison.
- **Minnows** school; charging into a school mostly misses.
- **Puffers** are poisonous: eat one and you get sick, shrink, can be eaten by
  smaller fish for about 14 s, and afterwards avoid that colour.
- **Mimics** wear the puffer's warning colours but are harmless.
- **Pike** wait in cover (under ledges, in kelp) and lunge.
- Small fish hide in kelp and under ledges. Fed fish lay eggs on ledges;
  minnows and young hunters eat other kinds' eggs. Dead fish sink and crabs
  fetch them.
- Eaten, you come back after 3 seconds, at your newest pearl. Leave your fish alone for a few seconds
  and it looks after itself.

### Worms

One player. The keys move the worm with the **red** scarf, the mouse aims. It moves,
shoots and digs.

| Do | With |
|---|---|
| Walk; swing on the rope | **A** / **D** |
| Jump, dig up; reel the rope in | **W** |
| Dig toward the pointer (without a mouse, down); let the rope out | **S** |
| Jump; let go of the rope with a hop | **Space** or **Z** |
| Dig toward the pointer | **E**, or hold one way and press the other |
| Shoot | **left button** or **X** |
| Rope, for as long as it is held | **right button**, **Shift** or **C** |
| Change guns | **wheel**, **Q**, or **1** to **3** |
| Load | **R** (an empty gun loads by itself) |

Without a mouse the arrow keys walk and tilt the aim. Esc leaves (Q does not, here).

1. **Chaingun:** a stream of small bullets.
2. **M79:** one lobbed round that goes off on whatever it hits, and throws you too. Each
   has a colour of its own.
3. **Dirt gun:** puts earth back: bridges, cover, or somebody else's tunnel filled in.

The rope is never in hand, it is always on its own button.

**The strip** on the bottom edge (24 px) shows the three guns, the
one in hand by name with a line for what is loaded, and the main keys, or the arrow-key
ones for whoever plays without a mouse. It comes up with the first input and fades after
3 s without any. After 15 s of playing the keys go and only the guns stay; they are back
the next time it comes up. It thins out while your worm is behind it. The scene has no gamepad support.

While somebody plays, the other worms come for whoever is nearest. The bar over a head
is its health, the one under it shows a gun loading. A beaten worm comes apart in dark
red lumps, and digs out again after 2.5 s. Leave your worm alone for 8 s and it plays by
itself.

## Settings

In `~/.config/idlescenes/idlescenes.ini`, written by the window. `scene`, `speed` (0.25 to
16; how fast the desktop is taken over, never how fast anybody moves), `idleStart` (off
until switched on), `idleMinutes`, `onBattery`, `lockOnExit` (on). Two more have no switch:
`interactiveMinutes` (2) and `lockCommand` (a program to lock with instead of what is found).

## How it is put together

| Path | What |
|---|---|
| `src/app.*`, `qml/Settings.qml` | The part that stays: settings, tray, waiting for idle, watching over a running scene. |
| `src/runner.*`, `qml/Run.qml`, `qml/Stage.qml` | One run, in a process of its own: takes the pictures, one full-screen window per screen, the way out. |
| `src/platform.h` | **All that differs between systems**: picture of the screens, idle, lock, battery, start with the session. |
| `src/platform_linux.cpp`, `src/platform_other.cpp` | Linux; and the least that works anywhere Qt does (`-DPLATFORM=other`: no idle start, no lock). |
| `src/level.*` | Reads the picture for Snow and Rain: sections, platforms, painted-out and blurred copies. |
| `src/shots.*` | The pictures, in memory. |
| `src/worms_*`, `worms/` | The worms: a Qt item around a Rust core with no crates. |
| `qml/scenes/`, `qml/shaders/` | The scenes. Each knows the run as `app` and its screen as `info`. |

**Leaving.** With the lock on, the screens go black first, then the ways to lock are tried
in turn until one is seen to have worked: the session says it is locked, or the keyboard is
taken away, or the locker is still running. A desktop's own lock service (GNOME, Cinnamon,
MATE, Xfce, KDE) is also believed when it answers without an error, even if the lock itself
is not seen. So try it once on your desktop before you rely on it. If nothing works, the
scene says so and stays black until the next key. Only then is the desktop shown again.

**If the scene crashes or hangs** (40 s without a sign of life) the process that started it
ends it and locks. If the keyboard goes to something else, such as another workspace, the
scene ends and locks too: an ordinary window cannot cover every workspace.

**Private.** Pictures stay in memory and no network is used. A portal can only hand over a
file; that file is deleted as soon as it is read, if it was created after the request. A file that was
there before is left alone. The worms' copy of the desktop is dropped
once they have covered it.

**Good to know.** It draws over a still picture, not the live screen. On
Wayland and on GNOME, a film in a window keeps it from starting. On other X11 desktops
nothing checks for that yet, so it can start over a film.

## Tests

```
ctest --test-dir build                 # analysis against the old Python's answers; worm rules
tests/nest/all.sh /tmp/out             # every situation on an invisible desktop
tests/nest/all.sh /tmp/out lock idle   # some of them
```

`tests/nest/nest.sh` starts a desktop nobody sees, with two screens, its own session bus
and stand-ins for every lock command, so it can run while somebody uses the computer. Never
run the lock cases any other way. `IDLESCENES_TEST=1` never locks and logs what goes on;
with it `IDLESCENES_WARP=10` runs the clock faster and `IDLESCENES_DEMO=1` plays by itself.

Not tested: GNOME, KDE and X11 (written for them, never run there), a real portal, real
lock screens other than a test one, Windows and Mac.

## Next: Windows

`-DPLATFORM=other` is meant to build there as it is, with Qt 6 for MSVC and Rust's msvc
toolchain, and gives scenes started by hand. Then `src/platform_windows.cpp`, five calls:
picture `QScreen::grabWindow(0)` (as in `other`); idle `GetLastInputInfo`, polled, with
`SHQueryUserNotificationState` or the power requests to spot films; lock `LockWorkStation`;
battery `GetSystemPowerStatus`; start with the session: the `Run` key of the current user.
Also: `Runner::hear` reads stdin with a socket notifier, which Windows has not; use a
thread. Package with `windeployqt`.

## License

MIT, see [LICENSE](LICENSE).
