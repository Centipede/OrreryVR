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
   the time crank advances exactly one sidereal day: the stars and Sun snap back
   to where they were, but the Moon has moved. Each click leaves a labelled ghost
   Moon on the ring, so the user sees the staircase the Moon climbs at 20:00 night
   after night.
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
OrrerySimulationServer   Serves scene state (positions, rings, time scrubbing) to
                         whatever front end is attached.
<proof-of-concept front end>  Something simple and fast to iterate: web-based or
                         raylib. NOT the real product — a way to see the maths move
                         and validate the interaction model cheaply.
OrreryVR-Unreal          (or -Unity) The real VR client. Deliberately deferred.
```

C++ was chosen for the core both because SPICE is a C library and because the
eventual engine binding is C++.

## 3. Repository layout

```
./Documentation/Planning/   Markdown files establishing the road ahead
./Apps/OrreryLibrary/       }
./Apps/OrrerySimulationServer/  } one directory per buildable component
./Apps/OrreryVR-Unreal/     }
```

Rene's standing convention: planning documents live in `Documentation/Planning`,
components live under `Apps/`. Put new components there, not at the repo root.

## 4. Building

CMake is **not on PATH**. The working toolchain is CLion's bundle:

```
/home/rene/.local/share/JetBrains/Toolbox/apps/clion/bin/cmake/linux/x64/bin/cmake
/home/rene/.local/share/JetBrains/Toolbox/apps/clion/bin/ninja/linux/x64/ninja
```

CLion is the primary IDE, so keep everything CMake-native and CLion-friendly
(no bespoke build scripts that CLion cannot introspect). Compiler: g++ 13.3.
Build directories are named `cmake-build-debug` / `cmake-build-release` by CLion
convention.

## 5. SPICE notes

A working reference spike lives outside this repo at `/home/rene/Work/Test/Spice`
(`test1.cpp` prints the Moon's state relative to Earth). Useful facts from it:

- Link against `cspice` from `cspice/lib/libcspice.a`; headers in `cspice/include`,
  entry point `SpiceUsr.h`.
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

- C++ standard for the project (the SPICE spike used C++23).
- Proof-of-concept front end: web or raylib.
- VR engine: Unreal, Unity or Godot, and whether OpenXR directly is viable.
- Server ↔ client protocol, and whether the "server" is a process at all or
  merely a library boundary at first.
- Scope of bodies: Sun + Moon + naked-eye planets, or more.
- How CSPICE is fetched (CMake `FetchContent`, a script, a submodule-free
  download step) and how kernels are located at runtime.
