# OrreryLibrary

The engine-agnostic C++ core of Orrery VR: SPICE wrapper, bodies, reference
frames, time handling, orbit geometry and "ghost" sampling. No rendering, no
engine dependency.

## Licence — read before adding files

This directory is **MPL-2.0** (`LICENSE` here), *not* MIT like the rest of the
repository. MPL-2.0 is file-level copyleft, so every source file here must begin
with:

```cpp
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
```

Add it when the file is created. See `/LICENSING.md` for the reasoning.

## Notes for implementation

- CSPICE is **fetched, never vendored**. Expect it under `ThirdParty/cspice/`
  (git-ignored).
- CSPICE does **not** throw on error — by default it prints and calls `exit()`.
  Set `erract_c("RETURN", ...)` and translate SPICE errors into C++ exceptions or
  a Result type at this boundary, before the pattern spreads into callers.
