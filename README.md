# Orrery VR

*A celestial-mechanics VR application: learn where the Moon will be, by driving
the machine that puts it there.*

## The idea

Stand outside at night and try to guess where the Moon will be tomorrow. It is
surprisingly hard, and the reason is specific: Earth's fast daily spin *feels*
like the big rotation, because it appears to sweep the whole sky, while the
Moon's month-long orbit feels like a detail. It is the other way round.

Orrery VR puts you on the Earth, under a sky that matches your real sky, inside
a brass orrery built of rings and gears. You reach out with both hands, grip a
gear, and drive it. The small inner gears move the Moon; the great outer ones
turn the seasons. Lock the sky to a 24-hour step and each click of the crank
leaves a labelled "ghost Moon" on its ring — the staircase the Moon climbs
across the sky at 20:00, night after night.

Then you take the headset off, walk outside, and recognise it.

## Status

Very early, but it builds and runs. `OrreryLibrary` and `OrrerySimulationServer`
compile, link against CSPICE and print a correct Moon ephemeris; everything above
that is still to come. This is a pet project, worked on intermittently.

See [Documentation/Planning/0002-Build-And-Dependencies.md](Documentation/Planning/0002-Build-And-Dependencies.md)
to get from a fresh clone to a running binary:

```bash
./Scripts/fetch-cspice.sh && ./Scripts/fetch-kernels.sh
cmake -S . -B cmake-build-debug -G Ninja && cmake --build cmake-build-debug
./cmake-build-debug/Apps/OrrerySimulationServer/orrery-server
```

## Planned structure

| Component | Role |
|---|---|
| `Apps/OrreryLibrary` | C++ core: SPICE wrapper, frames, time, orbit geometry. Engine-agnostic, no rendering. |
| `Apps/OrrerySimulationServer` | Serves scene state to a front end. |
| *(proof-of-concept client)* | Something cheap to iterate on — web or raylib. Not the product. |
| `Apps/OrreryVR-Unreal` | The real VR client. Deliberately deferred. |

## Ephemerides

Positions come from the **NASA NAIF SPICE Toolkit**, not a hand-rolled
integrator — the premise of the app is that the simulated sky matches the real
one.

The SPICE Toolkit and its kernels are **not** stored in this repository; they are
fetched from NAIF at build time. See [LICENSING.md](LICENSING.md) for why, and
for NAIF's rules on redistribution, acknowledgement and export.

## Licence

Split, deliberately: `Apps/OrreryLibrary` is **MPL-2.0**, everything else is
**MIT**. See [LICENSING.md](LICENSING.md) and
[Documentation/Planning/0001-Licensing.md](Documentation/Planning/0001-Licensing.md).
