# 0005 — OrreryVisualizer: first light with raylib

**Status:** Implemented
**Date:** 2026-12-29

## What this is

A window you can look around in, showing the sky `OrreryLibrary` computes, with the
numbers printed beside it. It is the instrument we check the maths with, not the
product — CLAUDE.md §2's "north star" paragraph, built.

The earlier plan said WebGL. It is raylib instead, and that turns out to matter for
more than convenience.

## Why raylib, and what it changed

A complete raylib program that opens a window is about twenty lines, it is a C
library with a CMake build, and it has a companion immediate-mode GUI in a single
header. Against WebGL it wins on exactly the axis that counts here: **it stays
inside the C++ sphere**, so the visualizer links `Orrery::OrreryLibrary` directly.

The consequence is architectural, not cosmetic:

- **There is no server in the loop.** No HTTP, no JSON, no protocol to invent, no
  serialisation to keep in step with the library. Ephemeris to pixel in one call.
- **The library's public API is now the real product surface** — and it is the same
  surface an Unreal plugin would link. The visualizer is therefore a rehearsal for
  the engine binding, which the WebGL route would not have been.
- **`OrrerySimulationServer` is kept but frozen.** The idea of a separate process
  stays open; no further coding goes into it until we know we need one. It already
  earns its keep unchanged, as the text oracle that answers "library or renderer?"
  in a single run — see Verification below, where it did exactly that.

Licence: MIT, like the server. Only `Apps/OrreryLibrary` carries copyleft.

## Prerequisite

raylib builds a bundled GLFW, which needs the X11 extension development headers.
On Debian/Ubuntu:

```bash
sudo apt install libxrandr-dev libxinerama-dev libxi-dev libxcursor-dev
```

Without them configuration fails inside GLFW rather than in our CMake, so the error
does not name the fix. A Wayland-only machine wants `-DGLFW_BUILD_WAYLAND=ON` and
the Wayland headers instead; `cmake/OrreryRaylib.cmake` deliberately forces neither.

## Dependencies

`cmake/OrreryRaylib.cmake` fetches both, pinned by release-archive SHA-256 for the
same reason as Catch2: a git tag can be moved, a content hash cannot.

- **raylib 6.0** — `2b3ee1e2120c7a0796b33062c7e9a694dd8a8caa56a96319ac8c8ecf54a90d0b`
- **raygui 5.0** — `0f194c4a5e837c0930aca0b6315db45d00f76fa0052d841eea94598d390c39d6`

Both are zlib/libpng licensed. Unlike Catch2 these are **shipped** dependencies —
they end up inside a binary somebody could be handed — which is why the licence was
checked rather than assumed.

**The version-mismatch that is not one.** raygui 5.0's header announces that it
targets "raylib 6.1-dev", which is a later version than the one we pin. raygui
releases habitually lag raylib, so the pairing could not be assumed either way. It
was proven before a line of UI was written against it: raygui 5.0 compiles against
raylib 6.0's headers, links with no undefined symbols, and runs with a live GL
context. Had it failed, the retreat path was raygui from master, then raylib 5.5,
then hand-rolled widgets — raylib draws text and reads mouse clicks perfectly well
on its own. None of it was needed.

raygui is a single stb-style header with no build system. The documented way to
fetch something like that without CMake trying to build it is to name a
`SOURCE_SUBDIR` containing no `CMakeLists.txt`, which is what we do.

## Building

```bash
cmake -S . -B cmake-build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build cmake-build-debug
./cmake-build-debug/Apps/OrreryVisualizer/orrery-visualizer
```

`-DORRERY_BUILD_VISUALIZER=OFF` skips it entirely, and then **nothing is fetched**:
raylib is declared inside `Apps/OrreryVisualizer/CMakeLists.txt`, not the root, so
someone building only the library for an engine never downloads 50 MB of renderer.
Verified: configuration drops from 50 s to 0.9 s and `_deps` is never created.

The root `project()` now lists `C` as well as `CXX`. raylib is a C library, and
raygui's one implementation unit is compiled as C so that its warnings are never
ours to silence — the warning set is applied through a
`$<COMPILE_LANGUAGE:CXX>` generator expression rather than relaxed for the target.

## What it draws

Mouse-drag turns the head, grab-the-sky fashion as in a star atlas; arrow keys do
the same, the wheel changes the field of view, `R` resets. The panel on the right
carries latitude, longitude, a UTC box, ±1 hour and ±1 civil day, the star
magnitude limit, and the ghost-moon count.

- **Horizon, altitude circles and azimuth meridians.** The horizon is the important
  one: pillar §1 is about standing on the ground, and a sign error anywhere in the
  frame chain puts objects on the wrong side of that line immediately.
- **Stars** as dots scaled by magnitude, the brightest labelled.
- **Sun and Moon** as discs subtending their *true* angular diameter, with an
  exaggeration slider because half a degree is nearly invisible. The Moon's
  brightness carries its illuminated fraction, and a short line from it points at
  the Sun — the lit limb faces the Sun wherever the Sun happens to be, including
  below the horizon, which is a thing people routinely get wrong.
- **Ghost moons**, the Time Ribbon of pillar §5: the Moon at the same clock time on
  successive **civil** days, each labelled with its date.
- **A crosshair read-out** naming the nearest object and printing its azimuth,
  elevation, RA, declination, range, angular diameter and illuminated fraction.

Cardinal marks read `N 0`, `E 90`, `S 180`, `W 270` rather than bare letters. In
raylib's default font a lone `S` is very nearly a `5`, and on an instrument whose
purpose is reading numbers off the sky an ambiguous label is a defect.

The projection is deliberately trivial: every object is a unit vector in the local
sky, drawn on a sphere around a camera at the origin. No scene graph, no scale model
of the solar system, no astronomical unit anywhere.

## The one testable part

`include/visualizer/Projection.hpp` is pure geometry — no raylib, no SPICE — so the
tests link neither and run on a machine with no window system at all. Eleven test
cases, covering:

- the cardinal directions landing on the axes they claim, and the basis really
  being right-handed (a left-handed one still draws a picture: a mirrored one, with
  the Moon rising in the west);
- the round trip between directions and horizon coordinates;
- angular separation against the spherical law of cosines, an independent formula
  rather than a rearrangement of the one under test;
- **that azimuth difference is not angular separation near the zenith.** Meridians
  converge: at 80° up, 30° of azimuth is barely 5° of sky. Anyone who later
  "simplifies" the crosshair pick to a subtraction passes every other test here;
- `offsetByAngle` moving by exactly the angle asked, including at the zenith and
  nadir where a naive tilt-towards-the-horizon would divide by zero;
- a drawn sphere subtending exactly the diameter the ephemeris reported — the exact
  inverse of the library's own `2·asin(radius/range)`.

Why that last one matters: the disc radius on screen is measured by projecting a
second point exactly one angular radius away and taking the pixel distance, not by
scaling the field of view. No small-angle approximation, correct towards the edges
of a wide view, and it goes through the same projection the object did.

## Verification

**The acceptance test**, as planned: the panel's numbers must match `orrery-server`
for the same place and time. From Copenhagen at 2026-06-12T20:00, the visualizer
reads the Moon at azimuth 348.9185, elevation −12.4164, range 362 787.0 km, diameter
0.5488°, illuminated 0.081 — against the server's 348.918, −12.416, 362 787.0,
0.5488, 0.081. Two paths, one answer.

**Polaris on screen.** Looking north, the read-out gives Polaris at elevation
55.0552° where the observer's latitude is 55.6761°. The difference is 0.621°, inside
Polaris's 0.736° offset from the true pole — the oldest identity in celestial
navigation, now visible rather than merely asserted in a unit test.

**Orientation, checked by eye and by number.** Facing south, Antares (azimuth 149.8)
draws to the left and Spica (azimuth ~213) to the right, which is correct and would
be reversed by a sign error that the horizon line alone would not reveal.

30 tests pass in both `BUILD_SHARED_LIBS=OFF` and `=ON`. The shared library still
exports 11 symbols with **zero** CSPICE leakage, so adding a renderer has not
loosened the boundary that 0002 established.

## The star catalogue: still not settled

0004 records that 93 of the 100 star positions were written from knowledge of the
standard catalogues rather than transcribed, and are unverified. The plan for this
step was to let the screen settle it — recognising constellations being faster than
checking a hundred lines against VizieR.

**It did not settle it, and the honest reason is worth recording.** Looking at the
sky confirms that labelled bright stars are in the right *region* and in the right
brightness order. It would catch a star with a badly wrong right ascension. It
cannot catch an error of half a degree, which is exactly the size of error that
matters, and the stars faint enough to be unlabelled cannot be identified by eye in
the first place.

A numeric comparison against SIMBAD or VizieR was attempted instead and **failed for
environmental reasons**: the CDS TAP endpoints return 404 or time out from this
machine, while GitHub and NAIF are reachable. So the check is still owed. The item
stays open in 0004, with its claim narrowed to what was actually demonstrated.

## Not in this step

Textures, skyboxes, Astrolabe Gothic styling beyond brass-on-black, gears and rings,
planets beyond the Sun and Moon, animated time playback, VR, any engine work.
