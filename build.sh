#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
if [ "$#" -gt 1 ] || { [ "$#" -gt 0 ] && [ "$1" != "--check" ]; }; then
    echo 'Usage: bash build.sh [--check]' >&2
    exit 2
fi
python3 -B prepare.py
make -C mac32 -j4 mac32
swiftc -O -framework AppKit Launcher.swift -o 'The Movies.app/Contents/MacOS/The Movies'
for bundle in mac32/Mac32.app 'The Movies.app'; do
    # Finder can set the has-been-initialized flag on newly created bundles.
    # Clear only that flag when it is the sole bit, only on our build outputs.
    if info="$(xattr -px com.apple.FinderInfo "$bundle" 2>/dev/null)"; then
        if [[ "$(printf '%s' "$info" | tr -d '[:space:]')" == 0000000000000000200000000000000000000000000000000000000000000000 ]]; then
            xattr -wx com.apple.FinderInfo 0000000000000000000000000000000000000000000000000000000000000000 "$bundle"
        fi
    fi
    codesign --force --sign - "$bundle"
    codesign --verify --strict "$bundle"
done
(cd mac32 && ./mac32 --selftest guest/selftest.dylib)
if [[ "${1:-}" == "--check" ]]; then
    python3 -B startup.py --check
    'The Movies.app/Contents/MacOS/The Movies' --verify
fi
echo "Passed. No game launch."
