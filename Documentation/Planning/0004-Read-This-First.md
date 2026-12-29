# 0004 — Read this first

**Status:** Living note — append, do not close
**Date:** 2026-12-29

Not a design document. This is the standing list of things that bit us, things that
*nearly* bit us, and things that are not yet trustworthy. The numbered documents
record decisions; this one records doubt.

Read it before extending the library, and before believing a number the library
prints. Add to it whenever a test catches something that reasoning alone did not.

(It is committed to a public repo, so "my eyes only" is a matter of tone, not
secrecy. Written plainly for the maintainer rather than for a reader being taught.)

> Numbering note: this file takes the 0004 slot. The HTTP/JSON server layer and the
> WebGL verification frontend become **0005**.

---

## 1. Things the tests caught that reasoning did not

Both of these had me writing the *test* wrongly while the library was right. That is
the useful shape of the lesson: the code was more careful than I was.

### 1.1 Culmination needs the declination *of date*, not the J2000 catalogue value

The textbook identity is that a star crosses the meridian at

```
elevation = 90° − latitude + declination
```

Arcturus measured **53.384°** against **53.506°** predicted from its J2000 catalogue
declination. A gap of **0.122°** — seven arcminutes, a quarter of a Moon.

It is precession. Over the 26.45 years since J2000, dδ/dt ≈ 20.04″·cos α works out to
about −16.6″/yr for Arcturus, which is 0.122° almost exactly. The library was right;
my prediction was naive.

**The fix, and why it is more than a fix:** the test now takes the declination of date
from the `IAU_EARTH` frame — whose equator *is* the true equator of date — via
`pxform_c` + `reclat_c`, closing the gap to within 0.02°. It additionally asserts that
the precession shift is **between 0.01° and 0.5°**, i.e. non-zero. That second
assertion is the valuable one: anybody who later conflates J2000 with the frame of
date gets a failing test rather than a quietly 0.1°-wrong sky.

**Standing caution:** catalogue positions are J2000. The sky is of-date. Anywhere those
two meet, there is a precession-shaped hole. 0.12° today, growing ~0.0046°/yr.

### 1.2 Right ascension is a bad quantity to put bounds on

I tried to bound the Moon's daily motion by its RA step. The band failed twice —
15.79 against a 15.5 limit, then 16.79 against 16.5 — and the actual peak was
**17.1°/day**, well outside the Moon's true 11.8–15.4°/day range.

Not a bug. Two real effects stacked:

- the Moon was at **perigee** (range 362 787 km), hence near its fastest;
- it was crossing **RA 90°**, where ecliptic motion projects onto the equator amplified
  by up to 1/cos ε ≈ 1.09.

**The real lesson is about my own behaviour, not about the Moon.** I widened the band
twice before stopping to ask why. Widening a bound to make a test pass is the test
equivalent of a catch-and-ignore. The honest move was to change the *quantity*: the
test now measures a **great-circle step from Earth's centre**, whose 11.8–15.4° bounds
follow from orbital eccentricity alone — apogee to perigee, nothing else entering.

**Standing caution:** if a bound needs loosening twice, the quantity is wrong. Pick one
whose limits come from physics rather than from observation of our own output.

### 1.3 (Same family) `azlcpo_c` flags silently invert both axes

Recorded here because it produced *published wrong numbers*, not just a failing test.

An exploratory probe called `azlcpo_c` with `azccw=SPICETRUE, elplsz=SPICEFALSE`. Those
flags invert **the azimuth sense and the elevation sign together**, so the output was
plausible — monotone, right magnitudes — and simply backwards. It reached a planning
document before being caught, where it claimed ghost moons *sink* below the horizon on
successive evenings. They **climb**: a young crescent pulls away from the Sun into the
evening sky.

Verified truth for 2026-06-12T20:00 onward from Copenhagen:

```
azimuth    348.918 → 296.699   (falling)
elevation  −12.416 → +11.591   (rising)
```

The library itself was never wrong — it is pinned against `azlcpo_c` with correct flags
to 1e-6°. Only the throwaway probe was.

**Standing caution:** a scratch probe that informs a document deserves the same scrutiny
as committed code. Plausible-looking output is the failure mode, not obviously broken
output. For `azlcpo_c` specifically: we want `azccw=SPICEFALSE`, `elplsz=SPICETRUE`
(azimuth clockwise from north, elevation positive up).

---

## 2. Not trustworthy yet

### 2.1 The star catalogue — 93 of 100 entries are unverified

`Apps/OrreryLibrary/src/Stars.cpp` holds 100 bright stars. **Those positions are
rounded published J2000 values written from my own knowledge of the standard
catalogues. They were not transcribed from a file.**

This matters more than it first looks, because the test suite does **not** cover it. The
frame-chain tests validate the *transform* — they would catch a broken rotation, a sign
error, a bad epoch. They cannot catch a wrong RA on an individual star, because a wrong
star transforms just as correctly as a right one.

Checked against independent geometry, and therefore sound:

> Polaris, Arcturus, Vega, Aldebaran, Sirius, Capella, Canopus

Unchecked by anything at all:

> the other **93**

**What to do about it:** spot-check against VizieR (Hipparcos/Tycho) — roughly an hour's
work for the full hundred. Until that is done, treat any single star's position as
indicative, and do not use an unverified star as an oracle for anything else. The moment
the WebGL frontend draws a starfield a human will recognise, a wrong star becomes visible
and embarrassing rather than merely latent.

### 2.2 Magnitudes are cosmetic

Visual magnitudes in the same table are used only for filtering and ordering. Nothing
depends on their accuracy, and nothing tests them. If they ever drive rendering
brightness, they need the same verification as the positions.

---

## 3. Build trap worth re-reading before linking anything new

Fully written up in `0002-Build-And-Dependencies.md`; summarised here because it will
recur the moment a new executable links the library.

`--exclude-libs,ALL` hides CSPICE inside `liborrery.so`. Any binary that *also* links
CSPICE directly therefore gets a **second, independent CSPICE instance** — its own
kernel pool, its own error mode. It surfaced as `SPICE(FRAMEDATANOTFOUND)` plus a hard
abort, because the second copy had never been put into RETURN mode.

Tests dodge it by linking the `OrreryLibraryForTests` static sibling. **Production code
that links CSPICE beside a shared `liborrery.so` will meet exactly the same thing.**
Expect it; do not spend an afternoon rediscovering it.

---

## 4. Standing rules this note implies

- A test that agrees only with our own output proves nothing but that we have not
  changed. Prefer identities that owe nothing to SPICE.
- When a test fails, suspect the test first. Three times out of three so far, it was
  the test.
- Assert that an effect is *present*, not merely that the answer is close. The
  non-zero-precession assertion is worth more than the tightened margin beside it.
- Catalogue data is not tested by transform tests. Say so out loud wherever data is
  introduced, and record what remains unverified.
