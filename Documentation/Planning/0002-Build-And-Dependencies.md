# 0002 — Build and dependencies

**Status:** Implemented
**Date:** 2026-12-28

How to get from a fresh clone to a running binary, and why the build is arranged
the way it is.

## Quick start

```bash
git clone git@github.com:Centipede/OrreryVR.git
cd OrreryVR
./Scripts/fetch-cspice.sh        # ~41 MiB from NAIF, into ThirdParty/cspice
./Scripts/fetch-kernels.sh       # ~32 MiB of kernels, into Kernels/
cmake -S . -B cmake-build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build cmake-build-debug
./cmake-build-debug/Apps/OrrerySimulationServer/orrery-server
```

Expected output, which doubles as a correctness check — these figures match the
original standalone spike exactly:

```
Moon relative to Earth at 2026-06-12T20:00:00 UTC, frame J2000:
  position (km)    236723, 236754, 136279
  velocity (km/s)  -0.848997, 0.616319, 0.286995
  light time (s)   1.20574
```

Pass any `str2et_c`-parsable time as `argv[1]` to ask for another epoch.

If you would rather CMake fetched CSPICE itself, configure with
`-DORRERY_FETCH_DEPS=ON`. It is **off** by default, because a silent 41 MiB
download during CLion's automatic re-configure is rude. Without it, a missing
Toolkit fails configuration with a message naming the script to run.

## Prerequisites

- CMake ≥ 3.28, Ninja, and a C++23 compiler. g++ 13.3 is the baseline.
- `curl`, `tar`, `gzip`, `sha256sum` — all present on a stock Ubuntu.
- **No `csh`**, and no Fortran. The NAIF package ships a prebuilt static library,
  so `makeall.csh` is never run.

## Why the dependencies are fetched, not vendored

SPICE is not an open-source licence. NAIF prohibits redistributing the unmodified
Toolkit "such as from a mirror site", so committing CSPICE here would be a licence
problem as well as 11 MiB of binary in git history. Each developer fetches their
own copy. Full detail in `/LICENSING.md`.

Kernels stay out of git for size alone; NAIF does permit redistributing unmodified
kernels.

Both scripts are idempotent — re-running them is a no-op — and take `--force` to
refetch.

### Checksums

NAIF publishes no checksums, so `Scripts/checksums.sha256` pins SHA-256 values
recorded from a verified download, and the scripts refuse to extract on a
mismatch. These are untrusted archives arriving over the network; a mismatch means
upstream changed, and repinning should be a deliberate act, not a reflex.

### A trap in the NAIF package

**NAIF ships the archive as `lib/cspice.a`, not `lib/libcspice.a`.** The common
advice is to rename it so that `-lcspice` works, and the original spike's copy had
been renamed — which is why its `CMakeLists.txt` could say `target_link_libraries(... cspice)`.

We do not rename anything inside NAIF's tree. `cmake/OrreryCSPICE.cmake` points an
imported target at the real filename via `IMPORTED_LOCATION`, which takes a full
path and does not care about the `lib` prefix. The fetched tree stays byte-for-byte
as NAIF shipped it.

Also note `.tar.Z` is LZW ("compress"), not gzip. `gzip -dc` decompresses it; GNU
`tar -Z` would need the `compress` binary, which Ubuntu does not install.

## Build layout

- `cmake/OrreryCSPICE.cmake` — locates the fetched Toolkit, exposes
  `Orrery::CSPICE`, and warns (not errors) when kernels are absent, since kernels
  are needed to *run*, not to build.
- `Apps/OrreryLibrary` — MPL-2.0. Links CSPICE **privately**: no public header
  includes `SpiceUsr.h`, so an engine client never needs the Toolkit's headers.
- `Apps/OrrerySimulationServer` — MIT. Not a server yet; one `cout`.

### Static by default, shared already plumbed

`add_library` names no type, so it follows `BUILD_SHARED_LIBS`, defaulted to `OFF`.
Everything is built `POSITION_INDEPENDENT_CODE ON` regardless, so the *static*
library can still be linked into a third party's shared object — which is what a
game-engine plugin is. Both configurations are verified to build and run.

Visibility is hidden from the first symbol, with `generate_export_header()`
providing `ORRERY_API`. Retrofitting visibility once an API exists is the painful
part; doing it now costs nothing.

**`--exclude-libs,ALL` is not optional.** `CXX_VISIBILITY_PRESET hidden` governs
only our own compilations. NAIF built `cspice.a` with default visibility, so
without that linker flag a shared build re-exports the entire Toolkit: measured at
**1057 dynamic symbols, 18 of them SPICE's own `_c` functions**, against an
intended API of four. That is a real interposition hazard for a plugin loaded
beside anything else linking SPICE. With the flag, the shared library exports only
its `ORRERY_API` functions. The flag is GNU ld / lld only, so it is probed with
`check_linker_flag` rather than assumed.

**It has one consequence worth knowing about.** Because the flag hides CSPICE inside
`liborrery.so`, anything else that links CSPICE gets its own second copy — with a
separate kernel pool and separate error settings. The tests do exactly that, since
they cross-check our frame maths against `azlcpo_c`. Against a shared library they
failed with `SPICE(FRAMEDATANOTFOUND)`: kernels furnished by the library were
invisible to the tests' copy, which had also never had RETURN mode set, so CSPICE
printed and aborted.

The fix is `OrreryLibraryForTests`, a static sibling built from the same sources and
used only by the test executable, so tests and library code share one CSPICE
instance whatever `BUILD_SHARED_LIBS` says. Both configurations are verified to pass
the full suite. If you ever link CSPICE alongside a shared OrreryLibrary in
production code, expect the same two-instance behaviour and load kernels into both.

## Toolchain findings (probed, not assumed)

- **C++26 is not viable.** Stock `g++` 13.3 does not recognise `-std=c++26`.
  `g++-14` (14.2.0) accepts it but reports the `202400` placeholder with the
  headline features absent — no pack indexing, no `ranges::concat`. Nothing to
  gain, a compiler split to pay for.
- **C++23 it is**, with `CXX_EXTENSIONS OFF`.
- `std::expected` is present on both 13.3 and 14.2, so it is the Result type at the
  SPICE boundary.
- `std::print` needs g++-14; `deducing this` and `std::mdspan` are absent on both.
  Do not reach for these.
- `std::format` is `202110` on both, i.e. without the C++23 range extensions.

## The SPICE error boundary

CSPICE does not throw. Its default error action prints a diagnostic and calls
`exit()` — so a missing kernel would terminate the process, and the spike's
original `try`/`catch(...)` could never have fired.

`MoonSpike.cpp` sets `erract_c("SET", …, "RETURN")` and `errprt_c("SET", …, "NONE")`
once, then checks `failed_c()` after every call, drains the diagnostic with
`getmsg_c` and clears it with `reset_c`. Failures come back as
`std::expected<T, SpiceError>`.

Verified end to end:

```
$ ORRERY_KERNEL_DIR=/tmp/empty orrery-server
Failed to load kernels: loadKernels: SPICE(NOSUCHFILE) -- Kernel not found at
/tmp/empty/naif0012.tls. Run ./Scripts/fetch-kernels.sh, or point
$ORRERY_KERNEL_DIR at an existing kernel directory.        (exit 1)

$ orrery-server not-a-date
Failed to compute Moon state: str2et_c("not-a-date"): SPICE(UNPARSEDTIME) -- The
input string contains an unrecognizable substring beginning at the character
marked by <n>: "<n>ot-a-date"                              (exit 1)
```

Both return cleanly rather than killing the process. **This boundary is the one
part of the current scaffolding worth keeping.**

## Finding kernels at runtime

`$ORRERY_KERNEL_DIR` if set, otherwise the path compiled in as
`ORRERY_KERNEL_DIR_DEFAULT` (normally `<repo>/Kernels`). The definition is
`PRIVATE`: a consumer of the library has no business depending on our build
layout.

## What is deliberately temporary

`Apps/OrreryLibrary/{include/orrery,src}/MoonSpike.*` and the server's `main.cpp`
are marked `TEMPORARY — scaffolding only` in their headers. They exist so that
something real builds, links and prints a correct answer. There will be no free
function per body and no raw arrays in the eventual API. Expect them deleted once
the time/frame/body model lands.
