# 0003 — Observer, frame of reference, and the sky API

**Status:** Implemented
**Date:** 2026-12-28

## North star: the development frontend

Everything in this document aims at one near-term target.

> A deliberately plain WebGL app, for development rather than teaching. Pick a body
> from a list; for Earth, type GPS coordinates and a date/time. The scene jumps to
> that vantage point and the mouse turns your head. **Information-rich, not pretty**
> — numbers on screen, so we can confirm the sky is right before anything is built
> to look beautiful. It is the instrument we check the maths with, not the product.

It is scaffolding for us, not a release. The VR app of CLAUDE.md §1 is still the
destination; this is how we find out whether the sky underneath it is correct.

## The measurement that decided the API

From Copenhagen at 2026-06-12T20:00, the angle between a geocentric and a
topocentric line of sight:

- **Moon: 0.9845°** — nearly two full Moon diameters
- Sun 0.0024°, Mars 0.0011°, Jupiter 0.0004° — negligible

The observer therefore cannot be Earth's centre. For the Moon, a geocentric
calculation misses by twice the Moon's own width, which is exactly the error that
would break pillar §1: you would take the headset off, look up, and the Moon would
be visibly in the wrong place.

So a ground observer is a point with constant position in a body-fixed frame, fed
to `spkcpo_c`. Aberration correction is `LT+S` by default — where a body *appears*,
not where it geometrically is.

## Core types

```
SurfaceLocation   latitudeDegrees, longitudeDegrees, altitudeMetres
Observer          a centre Body, plus an optional SurfaceLocation
Epoch             TDB seconds past J2000, built from a UTC string
Body              a NAIF name
SkyRequest        which bodies, whether stars, magnitude limit, aberration
Apparition        one body as seen: equatorial + optional horizon, range,
                  angular diameter, phase angle, illuminated fraction
StarSighting      one star as seen: equatorial + optional horizon, magnitude
SkySnapshot       an Epoch, an Observer, and the bodies and stars it saw
```

`observeSky(observer, epoch, request)` returns a `SkySnapshot`.
`observeSeries(observer, epochs, request)` returns one per epoch — the Time Ribbon.

### Why `SurfaceLocation` and not `GeodeticLocation`

The geometry is body-agnostic: `georec_c` takes equatorial radius and flattening as
plain arguments, and `bodvrd_c(body, "RADII")` supplies them for anything with a PCK
entry. Nothing in it is specific to Earth, so the name should not be either.

**What does not generalise is the longitude convention, and it is a trap.** IAU
*planetographic* longitude is positive **west** for prograde bodies and positive
**east** for retrograde ones — with Earth, the Moon and the Sun as explicit
exceptions, measured east. Reusing Earth's convention naively puts you on the wrong
side of Mars.

We therefore store **planetodetic, east-positive, always**, which is what `georec_c`
consumes. Conversion to planetographic happens only when *displaying* a coordinate,
through `recpgr_c` / `pgrrec_c`, which read the body's spin sense from the kernel
pool. One internal convention; conversion pushed to the edges.

### Horizon coordinates are optional, not zeroed

Azimuth and elevation only mean something when the observer has a site. Rather than
returning zeros from a centre-of-body observer, `Apparition::horizon` is a
`std::optional`. Asking for az/el where none exists is then a visible mistake rather
than a plausible wrong number.

### Earth is not a special case

Standing on Earth, Earth is the ground rather than a sky object. A body is skipped
only when it is the observer's own centre, so standing on the Moon and looking back
at Earth needs no new code.

## Time Ribbons

Horizon coordinates are expressed in the site's local frame *at that instant*, so
the frame travels with the observer and successive samples overlay with no extra
transform. Sampling a list of epochs is the whole mechanism.

Measured, from Copenhagen at 20:00 on five successive days, with azimuth clockwise
from true north and elevation positive towards the zenith:

```
date             az        el     illum
2026-06-12   348.918   -12.416    0.081
2026-06-13   336.039    -6.253    0.028
2026-06-14   323.141     0.070    0.003
2026-06-15   310.064     6.149    0.009
2026-06-16   296.699    11.591    0.046
```

That window happens to straddle **new moon on 14 June**, which makes it a useful
self-check: the illuminated fraction bottoms out at 0.003 on exactly the day the
Moon's azimuth (323.1°) comes closest to the Sun's (317.3°). Those two figures are
reached by quite different routes — `phaseq_c` on one side, the ephemeris and frame
chain on the other — so their agreeing means something. There is a test for it.

Three consequences:

- **The two sampling modes mean different things.** Stepping by hours is dominated
  by Earth's spin (~15°/hour, everything sweeping together). Stepping a fixed clock
  time across days gives the staircase above: about 13° of azimuth per day.
- **The staircase has no fixed direction.** Azimuth falls across this particular
  window; in another season, or another part of the sky, it rises. The *magnitude*
  is the robust statement, because the sign depends on the ecliptic's tilt at that
  hour and on where the Moon sits. Only the eastward motion against the stars is
  invariant — and even that is best measured as a great-circle step, not in right
  ascension (see Verification).
- **The ribbon crosses the horizon.** Elevation runs −12.4° to +11.6° here, climbing
  as the young crescent pulls away from the Sun into the evening sky. The ribbon
  must keep rendering underground, seen through the translucent Earth of pillar §1.
  A UI that draws only elevation ≥ 0 loses part of it.
- **No frame parameter is needed.** Each result carries both horizon and J2000
  equatorial coordinates, so one `observeSeries` call feeds both views: horizon
  shows what you would see, and the same samples in RA/Dec have Earth's rotation
  removed, isolating the Moon's eastward drift against the stars. That is pillar
  §4's entire lesson out of a single query.

### Civil days, not 86 400 seconds

`dailySeries()` builds each epoch by incrementing the *calendar date* and converting
through UTC, not by adding 86 400 seconds to a previous ET. Those differ across a
leap second. The ribbon's question is "same clock time tomorrow", which is a civil
question, so it is answered in civil time.

### `dayStride`, and why weeks are days

```cpp
dailySeries(std::string_view firstUtc, int dayCount, int dayStride = 1);
```

`dayStride` is how many calendar days separate consecutive samples. It exists for
the **Sun's** ribbon: a day of Sun ghosts at a fixed clock time is a single dot, so
the Sun is sampled weekly, and a year of weekly samples draws the analemma.

Three things about it are deliberate:

- A week is **seven civil days**, not 604 800 seconds. The stride is applied to the
  calendar for exactly the reason the step is, and crossing a leap day (2028-02-22
  plus a week is 2028-02-29) is the same arithmetic as crossing a month boundary.
- `dayCount` still counts **samples**, not days, so `dailySeries(utc, 10, 7)` is ten
  epochs spanning nine weeks. Counting days instead would make the caller divide,
  and a caller who forgets loses the far end of the ribbon silently.
- A stride of zero or less is an **error**, not an infinite run of identical epochs.
  That is the plausible-looking wrong answer available here.

Sign still belongs to `dayCount`: negative counts step backwards, with the stride
keeping its size. A two-sided ribbon is therefore two calls, one each way, and the
caller reconciles the present instant that both of them contain. The visualizer
does that in `visualizer/Ribbon.hpp`, under test.

## Stars

Stars are in from the start, and the reason is testing rather than scenery.

**A star is the best test oracle available.** It has no ephemeris, no light time, no
parallax and no phase, so any error in its computed az/el is purely an error of
frame or of time. Get the stars right and the frame chain is proven; the Moon then
exercises only the ephemeris layered on top. Two classes of bug that would otherwise
hide behind each other come apart.

A star is a J2000 unit vector carried through the same chain as a body —
`pxform_c("J2000", <body-fixed>)`, then into the local east/north/up frame. SPICE
handles precession and nutation, so there is no manual epoch conversion. Proper
motion is negligible across the decades this app cares about.

The catalogue is a small static array of name, J2000 right ascension, declination
and visual magnitude, compiled in. A few kilobytes, so no fetch script and no
runtime dependency. Positions are rounded published values for well-known stars.

## Kernels

`pck00011.tpc` joins the fetch script: 131 KB, unchanged upstream since 2022, so it
pins cleanly. It provides body radii (hence angular diameter) and the IAU body-fixed
frame orientations.

**`earth_latest_high_prec.bpc` is deliberately not used.** It would give the ITRF93
frame rather than IAU_EARTH, but NAIF regenerates it continuously — it was rewritten
the same day this was written — so it cannot be checksum-pinned without the pin
going stale immediately. The accuracy difference is well under an arcminute, against
a Moon 31 arcminutes wide. Revisit only if something ever needs sub-arcsecond work.

## Verification

Tests are Catch2 (BSL-1.0, test-only, fetched by `FetchContent` at a pinned tag and
gated behind `ORRERY_BUILD_TESTS`).

The tests that matter are the ones that owe nothing to SPICE, because agreeing with
ourselves proves only that we have not changed:

- **Polaris's elevation equals the observer's latitude**, to within its 0.736° offset
  from the true pole, at four epochs spread across a year. The oldest identity in
  celestial navigation, and it depends on nothing but the frame chain.
- **A star culminates due south at elevation `90° − latitude + declination`** — but
  the declination *of date*, not the J2000 catalogue value. Arcturus measured 53.384°
  against 53.506° predicted from J2000, a gap of 0.122°; precession over the 26 years
  since J2000 accounts for 0.122°. Taking the declination of date from the IAU_EARTH
  frame, whose equator is the true equator of date, closes it to within 0.02°. The
  test now asserts both the identity *and* that the precession shift is non-zero, so
  a future change that started treating J2000 as the frame of date would fail.
- **Circumpolar and never-rising stars behave as latitude demands** — Capella never
  sets here, Canopus never rises, with the boundary at declination ±34.32°.
- **The Sun is highest at local solar noon**, about 50 minutes before 12:00 UTC at
  this longitude, due south, at `90° − latitude` on the equinox. A sign error in
  longitude or azimuth would move the peak by hours.
- **Our own east/north/up transform agrees with SPICE's `azlcpo_c`** to 1e-6 degrees,
  which keeps a hand-written rotation honest against the Toolkit's own routine.
- **Topocentric and geocentric Moon differ by 0.9845°** — the measurement this design
  rests on, pinned so that a regression to a geocentric observer fails loudly.
- **The Moon's daily motion stays within 11.8°–15.4°**, measured as a great-circle
  step from Earth's centre. Those bounds come from orbital eccentricity alone —
  apogee to perigee — and nothing else enters.

### A trap found while writing these tests

The Moon's *right ascension* step reached **17.1°/day** in the test window, well
outside its 11.8–15.4 range of true motion. Both causes are real, not bugs: the Moon
was at perigee (range 362 787 km) and so near its fastest, and ecliptic motion
projects onto the equator amplified by up to 1/cos ε near right ascension 90°, which
it crosses during those days. Right ascension is therefore a poor quantity to bound;
great-circle separation is the honest one.

## A correction to pillar §5

CLAUDE.md §1 said a crank click advances "exactly one sidereal day: the stars and Sun
snap back to where they were". Both cannot hold. A sidereal day returns the *stars*
and lets the Sun drift about a degree per day; a solar day holds the *Sun*, keeping
20:00 at 20:00, and lets the stars drift about a degree per day.

The original question — "where is the Moon at eight in the evening?" — is a solar-time
question, so the ghost step is a 24-hour civil day. Pillar §5 has been reworded.
