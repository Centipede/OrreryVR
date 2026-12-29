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

# the ribbons as text, no window, for checking against orrery-server
./cmake-build-debug/Apps/OrreryVisualizer/orrery-visualizer --print-ribbon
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
magnitude limit, and a span for each ribbon: the Moon in civil days either side of
now, the Sun in civil weeks.

- **Horizon, altitude circles and azimuth meridians.** The horizon is the important
  one: pillar §1 is about standing on the ground, and a sign error anywhere in the
  frame chain puts objects on the wrong side of that line immediately.
- **Stars** as dots scaled by magnitude, the brightest labelled.
- **Sun and Moon** as discs subtending their *true* angular diameter, with an
  exaggeration slider because half a degree is nearly invisible. The Moon's
  brightness carries its illuminated fraction, and a short line from it points at
  the Sun — the lit limb faces the Sun wherever the Sun happens to be, including
  below the horizon, which is a thing people routinely get wrong.
- **The Time Ribbon of pillar §5**, now for both bodies and in both directions:
  the Moon and the Sun at the same clock time on **civil** days either side of now.
  See the section below.
- **A crosshair read-out** naming the nearest object and printing its azimuth,
  elevation, RA, declination, range, angular diameter and illuminated fraction.

Cardinal marks read `N 0`, `E 90`, `S 180`, `W 270` rather than bare letters. In
raylib's default font a lone `S` is very nearly a `5`, and on an instrument whose
purpose is reading numbers off the sky an ambiguous label is a defect.

The projection is deliberately trivial: every object is a unit vector in the local
sky, drawn on a sphere around a camera at the origin. No scene graph, no scale model
of the solar system, no astronomical unit anywhere.

## Two-sided ribbons: the Sun beside the Moon

The first version of the ribbon was Moon-only and forward-only: five ghosts walking
into the future. Both of those limits are now gone, and the reason is pillar §5
itself rather than completeness.

**Why the Sun is the one worth adding.** One click of the crank is a civil day, so
at a fixed clock time the Sun comes back to almost exactly where it was while the
Moon has marched about 13°. Drawn together, that contrast stops being a sentence in
a document and becomes a picture: a tight knot of Sun echoes beside a staircase of
Moon echoes. From Copenhagen at 20:00 UTC, ±10 units each:

- the **Moon** sweeps azimuth 116° → 2° → 336° → 216°, through most of the compass,
  while its elevation climbs from −16° to +20° and back;
- the **Sun**, over twenty *weeks*, moves 309° → 317° in azimuth and −17° → −1° in
  elevation. Twenty weeks of Sun to cover less sky than the Moon crosses in two days.

That is the lesson the project exists to teach, in two columns of the same table.

**Days for the Moon, weeks for the Sun.** A day of Sun ghosts is one dot, so the Sun
is sampled every seven civil days — `dailySeries`'s new `dayStride`, see 0003. Over
a year the Sun's weekly echoes trace an **analemma**, which is a verification target
as much as a picture: getting it wrong is obvious at a glance.

**Two halves, one ribbon.** `dailySeries` only walks one way from its start, so a
ribbon reaching into the past as well as the future is two calls that must be laid
end to end, and both of them contain the present instant. That book-keeping lives in
`include/visualizer/Ribbon.hpp` — dependency-free, like `Projection.hpp`, and tested
for the same reason: every mistake available in it produces something that still
looks like a ribbon.

The trap it is written against is specific. The old renderer skipped **index 0**,
because that was the present instant where the real Moon is already drawn. After the
merge, index 0 is the *far past*: skipping by index would quietly drop a real ghost
and leave a duplicate sitting on the real body. The present is now skipped by
**offset**, and a test says so.

What else the ribbon carries:

- **Per-body colour, per-side shade.** Moon ghosts cool blue ahead and violet
  behind, Sun ghosts bright brass ahead and tarnished copper behind. The sign is in
  the label too — `+3 d`, `-7 w` — because colour alone is a thing to memorise
  rather than to read, and a bare `3 d` on a two-sided ribbon is as ambiguous as a
  bare `S` for south.
- **Opacity falling away from now in both directions.** The old fade was by index,
  which after the merge would have left the deepest past at full strength.
- **Label thinning.** Twenty Moon nights are all labelled; 104 weekly Sun samples
  are thinned to about twenty, both ends always kept, because a hundred dates on
  screen is noise and noise on an instrument is a defect.
- **Sun ghosts as discs, Moon ghosts as rings.** The Sun's knot has to read as a
  knot: rings would make a string of beads and overstate the motion.
- **Two caches, not one.** The instant's snapshot and the ribbons are recomputed on
  their own inputs. A year of weekly Sun samples is a hundred-odd ephemeris lookups,
  and dragging the star-magnitude slider has no business paying for them.

## The testable parts

Rendering cannot be unit-tested. Two headers under `include/visualizer/` can be,
because they depend on nothing — no raylib, no SPICE — so the tests link neither and
run on a machine with no window system at all. Twenty test cases between them.

`Projection.hpp`, pure geometry, covering:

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

`Ribbon.hpp`, the Time Ribbon's book-keeping, covering:

- the merged ribbon running from `-before` to `+after` **exactly once**, with one
  slot at offset 0 rather than the duplicate both halves supply;
- the present landing in the *middle*, stated as its own test because the one-sided
  renderer's index-0 shortcut becomes a dropped ghost here;
- each half asking `dailySeries` for one sample more than its span, since the first
  sample is the present itself;
- the fade dimming in both directions, and not dividing by a zero span;
- labels thinning while both ends survive;
- offsets reading with their sign and unit.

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

**The ribbon, against the same oracle.** Ghosts are not pickable under the
crosshair, and reading a position off a drawing is not verification (0004 §4), so
the visualizer gained a text mode that computes the ribbons through exactly the same
code the renderer uses and opens no window:

```bash
./cmake-build-debug/Apps/OrreryVisualizer/orrery-visualizer --print-ribbon \
    [latitude longitude utc [moonDays sunWeeks]]
```

From Copenhagen at 2026-06-12T20:00, against `orrery-server` run at each date:

```
sample                  ribbon az / el        orrery-server
Sun  -10 w  2026-04-03   308.9754  -17.0687    308.975  -17.069
Sun   +1 w  2026-06-19   317.1005   -1.0706    317.101   -1.071
Sun  +10 w  2026-08-21   311.8369  -11.3575    311.837  -11.358
Moon  -3 d  2026-06-09    28.8316  -26.4339     28.832  -26.434
Moon  +7 d  2026-06-19   255.2719   21.2375    255.272   21.237
```

Both halves of the ribbon, both bodies, two paths, one answer. The Moon at +4 d
reads 296.6992, +11.5913 — the number 0004 §1.3 recorded when that climb was pinned
down, reproduced by a renderer that now reaches it from the other direction.

**The analemma, as a number before it is a picture.** A library test takes a year of
weekly Sun samples at a fixed clock time and bounds two quantities that owe nothing
to our own output:

- *Height.* Declination spans **46.8154°**, against 2 × 23.44° = 46.88° from the
  obliquity alone, the small shortfall being weekly sampling either side of the
  solstices. Asserted between 46.5° and 47.2°.
- *Width.* At a fixed UTC the Sun's hour angle varies **only** by the equation of
  time, about −14.2 to +16.4 minutes, which is 30.6/4 = 7.65° of rotation. Measured:
  **7.6388°**, taken through `pxform_c` into the body-fixed frame of date rather
  than through our own horizon chain. Asserted between 7.0° and 8.3°.

The lower bound on the width is the assertion worth having. A ribbon that collapsed
the Sun's hour angle to a constant — by adding 86 400 seconds instead of a civil day,
say — would draw a vertical line and pass every other check here.

With that confirmed, the shape is corroboration rather than evidence. Plotting the
104 azimuth/elevation pairs `--print-ribbon` emits for a year at 12:00 UTC gives the
figure-of-eight: a narrow upper loop, a broad lower one, crossing. Azimuth spans
12.28° and elevation 46.44° — wider in azimuth than the 7.64° of hour angle, because
near the meridian azimuth sweeps faster than hour angle at high elevations.

41 tests pass in both `BUILD_SHARED_LIBS=OFF` and `=ON`. The shared library still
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

Two things the ribbon work leaves on the table, neither of them blocking:

- **Ghosts are not pickable** under the crosshair. `--print-ribbon` answers the
  question a crosshair read-out would, and does it in a form that can be diffed.
- **The ribbons recompute synchronously.** A year of weekly Sun samples takes 44 ms,
  so nothing is felt yet; a ribbon ten times longer would want a worker.
