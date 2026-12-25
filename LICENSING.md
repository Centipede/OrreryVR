# Licensing

Orrery VR uses a **split licence**. This is deliberate, and the reasoning is
recorded in `Documentation/Planning/0001-Licensing.md`.

| Part | Licence | File |
|---|---|---|
| `Apps/OrreryLibrary/` | **MPL-2.0** | `Apps/OrreryLibrary/LICENSE` |
| Everything else | **MIT** | `LICENSE` |

Copyright (c) 2026 Rene Jensen.

## Why

The core library — the SPICE wrapper, frames, time handling and orbit geometry —
is the only part with real reuse value, so it carries file-level copyleft:
improvements to *those files* come back, while anyone may link the library into a
larger proprietary work. MPL-2.0 permits exactly that via its "Larger Work"
provision.

Everything else is MIT, because strong copyleft would be actively harmful there.
The Unreal Engine EULA restricts redistribution of engine source, imposes royalty
terms and bars reverse engineering; those are "further restrictions" that the GPL
forbids, so GPL code cannot lawfully be distributed combined with Unreal (the same
applies to Unity). VR app-store terms raise the same conflict independently of the
engine. MPL-2.0 and MIT are clear of both problems.

## MPL file headers

MPL-2.0 operates per *file*, so every source file under `Apps/OrreryLibrary/`
must carry this notice:

```cpp
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.
```

A file in that directory without the header is ambiguous. Add it as the file is
created, not later.

## NASA NAIF SPICE Toolkit

SPICE is **not** an open-source licence. It is a set of rules at
<https://naif.jpl.nasa.gov/naif/rules.html>. The clauses that bind us:

- **Redistribution of the unmodified Toolkit "such as from a mirror site" is
  prohibited** without written clearance from the NAIF manager. Including Toolkit
  modules (source *and* object code) inside a customer-built, SPICE-based tool
  package *is* allowed.
- **Commercial use is allowed. No fees or licensing are required.**
- The recipient **agrees to indemnify Caltech and NASA** for third-party claims
  arising from their use of the software, and the software is provided "AS-IS"
  with no warranty.
- Anyone producing a derived product incorporating SPICE must **obtain their own
  export designation**. SPICE itself is designated Technology and Software
  Publicly Available (TSPA).
- NAIF does not accept external open-source-style contributions to the Toolkit,
  and does not support modified code.

Consequences for this repository:

1. **Never vendor CSPICE into git.** Fetch it from NAIF at build time. This
   honours the anti-mirroring rule, keeps ~11 MB of static library out of history,
   and means we never redistribute the Toolkit at all.
2. **Never commit kernels.** `de440s.bsp` alone is 32 MB. Download them, with a
   configurable kernel path. (NAIF *does* permit redistributing unmodified
   kernels, but there is no reason to carry them in git.)
3. Acknowledgement of SPICE and of the teams who produced the kernel data is
   encouraged by NAIF and costs us nothing — see <https://naif.jpl.nasa.gov/naif/credit.html>.
4. The indemnity clause is a "further restriction" of the sort the GPL forbids.
   It does not trouble MPL-2.0 or MIT. Had we gone GPL, we would have needed an
   explicit CSPICE linking exception.

*This is an engineering reading of the terms, not legal advice.*
