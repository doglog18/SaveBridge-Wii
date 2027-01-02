#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
python3 tests/generate_fixtures.py "$work/fixtures"
db="$work/fixtures/fixture.dat"
archives=("$work/fixtures/0001000052535045.sbw" "$work/fixtures/00010000525a5045.sbw" "$work/fixtures/00010000525a5445.sbw" "$work/fixtures/00010000534a4f45.sbw")
passed=0
for test in reliability47_test safety46_test test bulk_test creation_test performance_test listing_recovery_test listing_guard_test audit_test storage_scan_test setattr_patch_test mii_merge_test mii_preview_test game_names_test gui_layout_test backup_manager_test cover_art_test; do
    extra=()
    if [[ "$test" == cover_art_test ]]; then
        # libpng development package (or explicitly supplied flags)
        read -r -a png_cflags <<< "${SBW_PNG_CFLAGS:-$(pkg-config --cflags libpng)}"
        read -r -a png_libs <<< "${SBW_PNG_LIBS:-$(pkg-config --libs libpng)}"
        extra=("${png_cflags[@]}" "${png_libs[@]}")
    fi
    "${CXX:-g++}" -std=c++17 -O2 "tests/$test.cpp" -o "$work/$test" "${extra[@]}"
    args=()
    case "$test" in
        test) args=("$db");;
        reliability47_test|bulk_test|backup_manager_test) args=("$db" "${archives[@]}");;
        creation_test) args=("${archives[@]}");;
        mii_merge_test) args=("$db" "$db");;
    esac
    if ! "$work/$test" "${args[@]}" >"$work/$test.log" 2>&1; then
        cat "$work/$test.log"
        echo "FAIL: $test" >&2
        exit 1
    fi
    echo "PASS: $test"
    passed=$((passed+1))
done
echo "$passed host test suites passed."
