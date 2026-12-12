#!/usr/bin/env bash
# Verify ELF install-tree identity with ordinary loader resolution, never a
# build-tree path or LD_LIBRARY_PATH workaround.
set -euo pipefail

[[ $# -eq 2 ]] || { echo "Usage: $0 BIN_DIR LIB_DIR" >&2; exit 2; }
bin_dir="$(realpath "$1")"
lib_dir="$(realpath "$2")"
unset LD_LIBRARY_PATH LD_PRELOAD

check_paths() {
    local elf="$1" dynamic path entry
    dynamic="$(readelf -d "$elf")"
    while IFS= read -r path; do
        [[ -n "$path" ]] || continue
        IFS=: read -r -a entries <<< "$path"
        for entry in "${entries[@]}"; do
            if [[ "$entry" != '$ORIGIN' && "$entry" != '$ORIGIN/'* ]]; then
                echo "ERROR: non-relative runtime path in $elf: $entry" >&2
                return 1
            fi
        done
    done < <(printf '%s\n' "$dynamic" | sed -nE '/\((RPATH|RUNPATH)\)/s/.*\[(.*)\].*/\1/p')
}

check_resolution() {
    local elf="$1" need_cpp="$2" resolved name actual expected cpp=0 core=0
    check_paths "$elf"
    resolved="$(ldd "$elf")"
    printf '%s\n%s\n' "$elf" "$resolved"
    if grep -Fq 'not found' <<< "$resolved"; then
        echo "ERROR: unresolved dependency in $elf" >&2
        return 1
    fi
    while read -r name actual; do
        [[ -n "$name" ]] || continue
        expected="$(realpath -e "$lib_dir/$name")"
        if [[ "$(realpath -e "$actual")" != "$expected" ]]; then
            echo "ERROR: $elf resolves $name outside intended installation" >&2
            return 1
        fi
        if [[ "$name" == libccsdspack_c.so.* ]]; then
            core=1
        else
            cpp=1
        fi
    done < <(awk '$1 ~ /^libccsdspack(_c)?[.]so[.]/ && $2 == "=>" {print $1, $3}' <<< "$resolved")
    [[ "$core" -eq 1 && "$cpp" -eq "$need_cpp" ]] || {
        echo "ERROR: missing expected CCSDSPack dependencies in $elf" >&2
        return 1
    }
}

check_paths "$lib_dir/libccsdspack_c.so"
check_resolution "$lib_dir/libccsdspack.so" 0
for tool in CCSDSPack_tester ccsds_encoder ccsds_decoder ccsds_validator; do
    check_resolution "$bin_dir/$tool" 1
done
sha256sum "$(realpath -e "$lib_dir/libccsdspack.so")" \
          "$(realpath -e "$lib_dir/libccsdspack_c.so")"
echo "CCSDSPACK_INSTALLED_RUNTIME:PASS"
