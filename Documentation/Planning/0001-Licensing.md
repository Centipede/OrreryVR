# 0001 — Licensing

**Status:** Decided
**Date:** 2026-12-25

## Decision

- `Apps/OrreryLibrary/` → **MPL-2.0**
- Everything else → **MIT**

Operational rules live in `/LICENSING.md`. This document records *why*.

## Context

The author's reflex is MIT, with genuine sympathy for the GPL project. The
question was whether GPL is viable at all given that the project must link
against the NASA NAIF SPICE Toolkit and, eventually, a VR engine.

## Findings

**SPICE is not a FOSS licence.** It is a rules page. It prohibits mirroring the
unmodified Toolkit, requires the recipient to indemnify Caltech and NASA, and
pushes export-designation responsibility onto anyone shipping a derived product.
It explicitly permits commercial use at no cost, and permits bundling Toolkit
modules into a built tool package. The indemnity clause is the sort of "further
restriction" the GPL forbids, so a GPL core would have needed an explicit CSPICE
linking exception under GPLv3 §7.

**Unreal is the real blocker, and it is not a grey area.** The UE EULA restricts
redistribution of engine source, imposes royalty terms and bars reverse
engineering. The GPL forbids adding such restrictions, so a combined work of GPL
code and Unreal Engine cannot lawfully be distributed. Unity's EULA fails
identically. This is why no GPL plugin ships for either engine, and the mirror
image of why Blender (GPL) cannot be linked into a game engine.

**VR app stores raise the same conflict independently.** Device- and
account-level restrictions in store terms conflict with GPL §6. This is the
precedent that removed VLC from the iOS App Store. So "GPL the app" would be a
problem whatever engine we chose.

**The architecture contains an escape hatch we chose not to rely on.** Because
`OrrerySimulationServer` is a separate process, GPL on the library and server
would not propagate across an arm's-length socket protocol to an Unreal client.
This is defensible, but it would make the process split a *licence-mandated*
architectural commitment — a bad reason to fix an engineering decision — and it
would not solve the store problem.

## Alternatives considered

- **MIT everywhere.** Zero friction. Rejected only because it protects nothing,
  and the core library is worth protecting.
- **LGPL on the core.** Workable, but the relinking requirement is painful for a
  statically linked VR build.
- **GPL throughout, with Godot (MIT) instead of Unreal.** This genuinely works —
  for copyleft, the *engine* is the lever, not the licence text. Held in reserve:
  if the VR engine decision later lands on Godot, revisiting this is legitimate.

## Rationale

MPL-2.0 is file-level copyleft with an explicit "Larger Work" provision. It is
the licence designed for precisely this dilemma: improvements to our files return
to us, while the library may still be linked into a proprietary engine build and
shipped to a store. The engine client and glue are worthless to a closed-source
taker, so MIT there costs nothing and removes all friction.

## Reversibility

The author is currently the sole copyright holder. MIT → stronger copyleft is
always possible later; copyleft → MIT requires every contributor's consent and
becomes impossible once the project has contributors. The chosen split keeps the
permissive side reversible and places copyleft only where it was wanted.
