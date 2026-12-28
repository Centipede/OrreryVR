#!/usr/bin/env bash
#
# Download the generic SPICE kernels Orrery VR needs into ./Kernels.
#
# Kernels are large binaries and stay out of git. NAIF *does* permit
# redistributing unmodified kernels, but there is no reason to carry 32 MiB in
# version control. See /LICENSING.md.
#
# At runtime the kernel directory is found via $ORRERY_KERNEL_DIR, falling back
# to <repo>/Kernels.
#
# Usage:  Scripts/fetch-kernels.sh [--force]

set -euo pipefail

readonly BASE="https://naif.jpl.nasa.gov/pub/naif/generic_kernels"

# file : relative URL : what it is
readonly KERNELS=(
    "naif0012.tls:lsk/naif0012.tls:leap seconds, required for UTC -> ET conversion"
    "de440s.bsp:spk/planets/de440s.bsp:planetary ephemeris, 1849-2150"
    "pck00011.tpc:pck/pck00011.tpc:body radii and IAU body-fixed frame orientations"
)

# Deliberately NOT fetched: earth_latest_high_prec.bpc. It gives the ITRF93 frame
# instead of IAU_EARTH, but NAIF regenerates it continuously -- it cannot be
# checksum-pinned, and the difference is well under an arcminute against a Moon 31
# arcminutes wide. See Documentation/Planning/0003.

REPO_ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly REPO_ROOT
readonly DEST="${REPO_ROOT}/Kernels"
readonly CHECKSUMS="${REPO_ROOT}/Scripts/checksums.sha256"

# Quiet progress meter when output is not a terminal, so logs stay readable.
if [[ -t 2 ]]; then readonly CURL_PROGRESS=(--progress-bar); else readonly CURL_PROGRESS=(--no-progress-meter); fi

force=0
[[ "${1:-}" == "--force" ]] && force=1

mkdir -p -- "${DEST}"

for entry in "${KERNELS[@]}"; do
    name="${entry%%:*}"
    rest="${entry#*:}"
    path="${rest%%:*}"
    desc="${rest#*:}"

    if [[ -f "${DEST}/${name}" && ${force} -eq 0 ]]; then
        echo "${name} already present — skipping (use --force to refetch)."
        continue
    fi

    echo "Downloading ${name} (${desc})..."
    curl -fSL "${CURL_PROGRESS[@]}" --retry 3 --connect-timeout 30 -o "${DEST}/${name}.part" -- "${BASE}/${path}"

    expected="$(awk -v n="${name}" '$2 == n { print $1 }' "${CHECKSUMS}" 2>/dev/null || true)"
    actual="$(sha256sum "${DEST}/${name}.part" | cut -d' ' -f1)"
    if [[ -z "${expected}" ]]; then
        echo "  WARNING: no pinned checksum in ${CHECKSUMS}."
        echo "  Observed SHA-256: ${actual}"
        echo "  Add the line '${actual}  ${name}' to pin it."
    elif [[ "${expected}" != "${actual}" ]]; then
        echo "  CHECKSUM MISMATCH for ${name} -- discarding download." >&2
        echo "    expected ${expected}" >&2
        echo "    actual   ${actual}" >&2
        rm -f -- "${DEST}/${name}.part"
        exit 1
    else
        echo "  OK (${actual})"
    fi

    mv -- "${DEST}/${name}.part" "${DEST}/${name}"
done

echo "Kernels ready in ${DEST}"
