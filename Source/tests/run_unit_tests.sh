#!/bin/bash
# Builds and runs the host (Linux) unit tests for the mods' pure C parts.
set -u
cd "$(dirname "$0")"
mkdir -p out
rc=0
t() {   # name, sources...
    local name=$1; shift
    if gcc -std=c11 -Wall -Wextra -Werror -g -DFIXTURE="\"$PWD/fixtures/derrin_save_record.bin\"" -o "out/$name" "$@"; then
        "./out/$name" || rc=1
    else
        echo "FAIL: $name did not compile"; rc=1
    fi
}
t test_derrin test_derrin.c ../mods/FemaleDerrin/derrin.c
[ -f test_emf.c ] && t test_emf test_emf.c ../mods/Cruor/emf/emf.c
[ -f test_keys.c ] && t test_keys test_keys.c ../mods/Cruor/keys.c
[ -f test_settings_file.c ] && t test_settings_file test_settings_file.c ../mods/Cruor/settings_file.c -lm
[ -f test_spin.c ] && t test_spin test_spin.c ../mods/Cruor/spin.c -lm
[ -f test_gc_bindings.c ] && t test_gc_bindings test_gc_bindings.c ../mods/GoodController/bindings.c
[ -f test_gc_bindfile.c ] && t test_gc_bindfile test_gc_bindfile.c ../mods/GoodController/bindfile.c ../mods/GoodController/bindings.c
[ -f test_gc_sticks.c ] && t test_gc_sticks test_gc_sticks.c ../mods/GoodController/sticks.c -lm
[ -f test_gc_pad.c ] && t test_gc_pad test_gc_pad.c ../mods/GoodController/pad.c ../mods/GoodController/bindings.c
[ -f test_gc_snap.c ] && t test_gc_snap test_gc_snap.c ../mods/GoodController/snap.c -lm
[ $rc -eq 0 ] && echo "unit tests: all passed" || echo "unit tests: FAILED"
exit $rc
