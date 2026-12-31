# Orrery VR

A FOSS celestial-mechanics interaction / VR application. Pet project — worked on
intermittently, no deadlines. Rene is a professional C++ programmer; Claude writes
most of the code.

## 1. The idea (read this before proposing designs)

The project grew out of a concrete frustration: standing outside at night, trying
to guess *where the Moon will be* tomorrow, and finding it impossible to picture.
The confusion has a specific cause — Earth's fast daily spin feels like "the big
rotation" because it appears to sweep the entire sky, while the Moon's month-long
orbit feels small. It is the other way round.

The goal is to **train that intuition**, then walk outside and recognise the real
sky. Everything in the app serves that goal.

Design pillars, in order of importance:

1. **Stand on Earth, look up.** The default viewpoint is the user's own location
   on a semi-translucent Earth, under a sky that matches their real sky (real GPS,
   date, time). "God mode" / table-top scale may exist as a secondary mode, but the
   grounded view is the heart of it. The whole point is transferability to the
   back garden.
2. **The cosmos as mechanism — "wheels within wheels."** Orbits are rendered as
   physical rings and gears, not abstract lines. An empty starfield with thin
   vector lines feels dead in VR; a brass machine fills the space and gives the
   maths something to grab onto.
3. **Manual operation (manus).** The user reaches out with both arms, grips
   opposite edges of a specific gear, and *drives* it. Big outer gears = months
   and seasons, heavy and slow; small inner gears = the Moon's daily motion, light
   and fast. Gear ratios double as the time-zoom UI.
4. **Separable rotations.** Grabbing the horizon-level Earth gear spins the Earth
   under the user's feet and sweeps the whole sky together, with the polar axis
   drawn as a visible line. Grabbing the tilted lunar ring (5.1° to the ecliptic)
   moves *only* the Moon against fixed stars. Disentangling these two is the core
   lesson.
5. **The Time Ribbon / ghost moons.** With a "24-hour lock" engaged, one click of
   the time crank advances one **civil day**: the Sun comes back to where it was,
   so 20:00 is still 20:00, the stars have slipped about a degree, and the Moon has
   moved about 13°. Each click leaves a labelled ghost Moon on the ring, so the user
   sees the staircase the Moon climbs at 20:00 night after night.
   (A *sidereal* day would freeze the stars instead and let the Sun drift — the two
   cannot both hold, and the question "where is the Moon at eight in the evening?"
   is a solar-time question. See `Documentation/Planning/0003`.)
6. **Sound is data.** Clockwork ticks, gear thunks on engagement, per-body orbital
   whirs pitched by orbital period. Audio carries a large share of VR presence and
   is one reason the antique aesthetic was chosen.

Aesthetic direction: **"Astrolabe Gothic"** — 16th-century astrolabes, armillary
spheres, tarnished brass, engraved rings, aged-parchment sky with classical
constellation figures. Not neon holograms (that was the alternative, and it lost).

## 2. Architecture

Ephemerides come from **NASA NAIF SPICE (CSPICE)**. We do *not* write our own
n-body integrator. SPICE gives correct positions for the real sky, which is the
whole premise; rolling our own would be a different, worse project.

Deliberate ordering of work:

```
OrreryLibrary            C++ core: SPICE wrapper, bodies, frames, time, orbit
                         geometry, "ghost" sampling. Engine-agnostic, no rendering.
OrreryVisualizer         raylib + raygui verification front end. Links the library
                         DIRECTLY — no server, no protocol. NOT the real
                         product: a way to see the maths move and check it cheaply.
OrrerySimulationServer   Kept but FROZEN. A command-line read-out of the same API,
                         useful as a text oracle when the screen looks wrong. No
                         further coding until a separate process is actually needed.
OrreryVR-Unreal          (or -Unity) The real VR client. Deliberately deferred.
```

C++ was chosen for the core both because SPICE is a C library and because the
eventual engine binding is C++.

**North star for the near term — the verification frontend.** Before any VR work, the
aim is a deliberately plain app, for development rather than teaching: type GPS
coordinates and a date/time, and the mouse turns your head at that vantage point.
**Information-rich, not pretty** — numbers on screen, so we can confirm the sky is
right before anything is built to look beautiful. It is the instrument we check the
maths with, not the product. It exists now as `OrreryVisualizer`; see
`Documentation/Planning/0005-Visualizer.md`, and 0003 for the API beneath it.

Because the visualizer links the library directly rather than talking to a server,
**the library's public API is already the surface an engine would bind to**. Treat a
change to it as a change to the product, not to a prototype.

## 3. Repository layout

```
./Documentation/Planning/   Markdown files establishing the road ahead
./Apps/OrreryLibrary/       }
./Apps/OrreryVisualizer/    } one directory per buildable component
./Apps/OrrerySimulationServer/  }
./Apps/OrreryVR-Unreal/     }
```

Rene's standing convention: planning documents live in `Documentation/Planning`,
components live under `Apps/`. Put new components there, not at the repo root.

## 4. Building

See `Documentation/Planning/0002-Build-And-Dependencies.md` for the full picture.

```bash
sudo apt install libxrandr-dev libxinerama-dev libxi-dev libxcursor-dev  # for raylib
./Scripts/fetch-cspice.sh && ./Scripts/fetch-kernels.sh                 # once per clone
cmake -S . -B cmake-build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build cmake-build-debug
```

System CMake 3.28.3 and ninja 1.11.1 are on PATH and are what we use. The tree
keeps off CMake-4-only features so it also configures under the newer CMake CLion
brings along. Minimum is 3.28.

- **C++23**, `CXX_EXTENSIONS OFF`. Baseline compiler is stock g++ 13.3, so
  `std::expected` is available but `std::print`, `deducing this` and `std::mdspan`
  are **not** — do not reach for them. C++26 is not viable (probed; see 0002).
- CLion is the primary IDE, so keep everything CMake-native and CLion-friendly
  (no bespoke build scripts CLion cannot introspect). Build directories are named
  `cmake-build-debug` / `cmake-build-release` by CLion convention.
- CSPICE and kernels are **fetched, never committed**. A missing Toolkit fails
  configuration with the script to run; `-DORRERY_FETCH_DEPS=ON` fetches
  automatically instead.
- Static by default; `-DBUILD_SHARED_LIBS=ON` works and is verified. Everything is
  PIC so the static library still links into a third party's `.so`.
- Note `--exclude-libs,ALL` in `Apps/OrreryLibrary/CMakeLists.txt`: without it a
  shared build re-exports all of CSPICE. Do not remove it.
- raylib and raygui are fetched too, pinned by SHA-256, but only from inside
  `Apps/OrreryVisualizer`. `-DORRERY_BUILD_VISUALIZER=OFF` skips the visualizer and
  downloads nothing — that is the configuration an engine plugin build wants.
  Without the X11 extension headers above, configuration fails inside GLFW with an
  error that does not name the fix. See 0005.

## 5. SPICE notes

A working reference spike lives outside this repo at `/home/rene/Work/Test/Spice`
(`test1.cpp` prints the Moon's state relative to Earth). Useful facts from it:

- **NAIF ships the archive as `lib/cspice.a`, not `lib/libcspice.a`.** The spike's
  copy had been renamed so that `-lcspice` would work; we do not rename anything
  inside NAIF's tree, and point `IMPORTED_LOCATION` at the real filename instead.
  Headers in `cspice/include`, entry point `SpiceUsr.h`.
- Minimum kernel set used so far:
  - `naif0012.tls` — leap seconds, required for UTC → ET conversion (5 KB)
  - `de440s.bsp` — solar system ephemeris (**32 MB**)
- Typical call sequence: `furnsh_c()` each kernel → `str2et_c()` for UTC → ET
  (seconds past J2000 TDB) → `spkezr_c(target, et, frame, aberration, observer,
  state[6], &lt)` → `kclear_c()`.
- SPICE reports errors through its own error handler and `exit()`s by default —
  it does not throw. The core library must set SPICE to RETURN mode and translate
  its errors into C++ exceptions or a Result type early on, before this bites us.
- **Kernels must not be committed to git** (binary, tens of MB). Plan for a
  download/fetch step and a configurable kernel path.
- **CSPICE is fetched at build time, never vendored into git.** SPICE is not an
  open-source licence, and NAIF prohibits mirroring the unmodified Toolkit. See
  `LICENSING.md`.

## 6. Working agreements

- This is a slow pet project. Prefer small, complete, reviewable steps over large
  speculative scaffolding. Ask before inventing a whole subsystem.
- Favour clarity over cleverness in the core library; it is the part Rene will read
  most often.
- When a decision touches the pillars in §1, say which pillar it serves.
- Correctness of the astronomy is non-negotiable: if a shortcut would make the
  simulated sky disagree with the real sky, flag it rather than take it.
- **Read `Documentation/Planning/0004-Read-This-First.md` before extending the
  library or trusting a number it prints.** It is the living list of traps already
  paid for and of data not yet verified (notably: 93 of the 100 star positions are
  unchecked). Append to it whenever a test catches something reasoning did not.

## 7. Licensing (decided — see `LICENSING.md`)

Split licence, on purpose:

- `Apps/OrreryLibrary/` → **MPL-2.0**. File-level copyleft on the one part with
  real reuse value. **Every source file there needs the MPL Exhibit A header.**
- Everything else → **MIT**.

The GPL was considered and rejected: the Unreal and Unity EULAs impose
restrictions the GPL forbids, so GPL code cannot be distributed combined with
either engine, and VR app-store terms conflict with GPL §6 independently. Full
reasoning in `Documentation/Planning/0001-Licensing.md`. If the engine decision
ever lands on Godot (MIT), revisiting copyleft is legitimate.

## 8. Open questions (not yet decided — ask, do not assume)

- VR engine: Unreal, Unity or Godot, and whether OpenXR directly is viable.
- Scope of bodies: Sun + Moon only so far; the naked-eye planets are additive.
- Verifying the star catalogue: 93 of the 100 positions are still unchecked, and
  looking at the screen cannot settle it. See 0004 and 0005.

Decided since this list was written:

- **Front end: raylib**, not WebGL (0005).
- **No server process, for now.** `OrreryVisualizer` links the library directly, so
  there is no protocol. `OrrerySimulationServer` is frozen at its command-line form
  — useful as an oracle, not to be built out until something actually needs a
  separate process. Do not start writing a protocol.
- **The library API is no longer scaffolding** (0003). It is what an engine binding
  would link, and the visualizer already treats it that way.
