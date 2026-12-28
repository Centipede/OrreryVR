#!/usr/bin/env bash
#
# Download the NASA NAIF CSPICE Toolkit into ThirdParty/cspice.
#
# CSPICE is deliberately NOT vendored into this repository: NAIF prohibits
# redistributing the unmodified Toolkit ("such as from a mirror site"), so every
# developer fetches their own copy from NAIF. See /LICENSING.md.
#
# The downloaded package ships a prebuilt static library, so makeall.csh is never
# run and no csh is required. Note that NAIF ships the archive as lib/cspice.a,
# NOT lib/libcspice.a -- we point CMake at the real filename rather than renaming
# anything inside NAIF's tree.
#
# Usage:  Scripts/fetch-cspice.sh [--force]

set -euo pipefail

readonly URL="https://naif.jpl.nasa.gov/pub/naif/toolkit//C/PC_Linux_GCC_64bit/packages/cspice.tar.Z"

REPO_ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly REPO_ROOT
readonly DEST="${REPO_ROOT}/ThirdParty/cspice"
readonly CHECKSUMS="${REPO_ROOT}/Scripts/checksums.sha256"

# Quiet progress meter when output is not a terminal, so logs stay readable.
if [[ -t 2 ]]; then readonly CURL_PROGRESS=(--progress-bar); else readonly CURL_PROGRESS=(--no-progress-meter); fi

force=0
[[ "${1:-}" == "--force" ]] && force=1

if [[ -f "${DEST}/lib/cspice.a" && ${force} -eq 0 ]]; then
    echo "CSPICE already present at ${DEST} — nothing to do (use --force to refetch)."
    exit 0
fi

# Untrusted archive: download and unpack inside its own empty directory, never
# alongside the scripts.
readonly STAGING="${REPO_ROOT}/ThirdParty/.staging-cspice"
rm -rf -- "${STAGING}"
mkdir -p -- "${STAGING}"
trap 'rm -rf -- "${STAGING}"' EXIT

echo "Downloading CSPICE (~41 MiB) from NAIF..."
curl -fSL "${CURL_PROGRESS[@]}" --retry 3 --connect-timeout 30 -o "${STAGING}/cspice.tar.Z" -- "${URL}"

echo "Verifying checksum..."
expected="$(awk '$2 == "cspice.tar.Z" { print $1 }' "${CHECKSUMS}" 2>/dev/null || true)"
actual="$(sha256sum "${STAGING}/cspice.tar.Z" | cut -d' ' -f1)"
if [[ -z "${expected}" ]]; then
    echo "  WARNING: no pinned checksum found in ${CHECKSUMS}."
    echo "  Observed SHA-256: ${actual}"
    echo "  Add the line '${actual}  cspice.tar.Z' to pin it."
elif [[ "${expected}" != "${actual}" ]]; then
    echo "  CHECKSUM MISMATCH -- refusing to extract." >&2
    echo "    expected ${expected}" >&2
    echo "    actual   ${actual}" >&2
    echo "  NAIF may have published a new Toolkit; verify deliberately before repinning." >&2
    exit 1
else
    echo "  OK (${actual})"
fi

# .tar.Z is LZW ("compress"); gzip decompresses it, and GNU tar's own -Z would
# need the compress binary, which Ubuntu does not install by default.
echo "Extracting..."
gzip -dc -- "${STAGING}/cspice.tar.Z" | tar -xf - -C "${STAGING}"

if [[ ! -f "${STAGING}/cspice/lib/cspice.a" ]]; then
    echo "Extraction did not yield cspice/lib/cspice.a -- layout changed upstream?" >&2
    exit 1
fi

rm -rf -- "${DEST}"
mkdir -p -- "$(dirname -- "${DEST}")"
mv -- "${STAGING}/cspice" "${DEST}"

echo "CSPICE installed at ${DEST}"
echo "  library: $(du -h -- "${DEST}/lib/cspice.a" | cut -f1)  headers: ${DEST}/include"
