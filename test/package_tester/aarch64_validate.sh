#!/usr/bin/env bash
set -euo pipefail

usage() {
  cat <<'EOF'
Usage:
  bash test/package_tester/aarch64_validate.sh <ccsdspack-arm64.deb>

Run this script from a CCSDSPack source checkout on an aarch64/arm64 Linux
system. It installs the package, runs the installed regression and CLI suites,
builds the external installed-package consumer, and executes once the same
board-independent hardware acceptance core used by STM32 validation.
EOF
}

if [[ $# -ne 1 ]]; then usage; exit 2; fi
case "$(uname -m)" in aarch64|arm64) ;; *) echo "ERROR: native arm64 required" >&2; exit 3 ;; esac
for tool in sudo dpkg dpkg-deb cmake python3 ctest g++ realpath mktemp cp sed sha256sum readelf ldd; do
  command -v "${tool}" >/dev/null || { echo "ERROR: required command not found: ${tool}" >&2; exit 4; }
done

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "${script_dir}/../.." && pwd)"
package_path="$(realpath -m "$1")"
[[ -f "${package_path}" ]] || { echo "ERROR: package not found: ${package_path}" >&2; exit 5; }

source_version="$(bash "${script_dir}/read_source_version.sh")"

package_arch="$(dpkg-deb -f "${package_path}" Architecture)"
[[ "${package_arch}" == "arm64" ]] || { echo "ERROR: package architecture is ${package_arch}, expected arm64" >&2; exit 7; }
package_version="$(dpkg-deb -f "${package_path}" Version)"
[[ "${package_version}" == "${source_version}" ]] || {
  echo "ERROR: package version is ${package_version}, expected source version ${source_version}" >&2
  exit 8
}
package_name="$(dpkg-deb -f "${package_path}" Package)"
package_sha256="$(sha256sum "${package_path}" | sed 's/[[:space:]].*$//')"

echo "CCSDSPack source version: ${source_version}"
echo "CCSDSPack package: ${package_name}"
echo "CCSDSPack package version: ${package_version}"
echo "CCSDSPack package architecture: ${package_arch}"
echo "CCSDSPack package SHA-256: ${package_sha256}"

sudo dpkg -i "${package_path}"

mapfile -t installed_files < <(dpkg -L "${package_name}")
find_installed() {
  local pattern="$1" path
  for path in "${installed_files[@]}"; do
    if [[ "${path}" =~ ${pattern} ]]; then printf '%s\n' "${path}"; return 0; fi
  done
  return 1
}

tester="$(find_installed '/CCSDSPack_tester$')" || exit 9
encoder="$(find_installed '/ccsds_encoder$')" || exit 10
decoder="$(find_installed '/ccsds_decoder$')" || exit 11
validator="$(find_installed '/ccsds_validator$')" || exit 12
cmake_config="$(find_installed '/cmake/CCSDSPack/CCSDSPackConfig.cmake$')" || exit 13
test_resources="$(find_installed '/test_resources$')" || exit 14
library_file="$(find_installed '/libccsdspack\.so(\.[0-9]+(\.[0-9]+){0,2})?$' || true)"
bin_dir="$(dirname "${tester}")"
cmake_dir="$(dirname "${cmake_config}")"
[[ -n "${library_file}" ]] || { echo "ERROR: installed shared library missing" >&2; exit 15; }
unset LD_LIBRARY_PATH LD_PRELOAD
integrity="$(dpkg -V "${package_name}")"
[[ -z "${integrity}" ]] || { printf '%s\n' "${integrity}" >&2; exit 16; }
bash "${script_dir}/check_linux_runtime.sh" "${bin_dir}" "$(dirname "${library_file}")"

validation_work_dir="$(mktemp -d "${TMPDIR:-/tmp}/ccsdspack-aarch64-validation.XXXXXX")"
trap 'rm -rf "${validation_work_dir}"' EXIT
cp -R "${test_resources}" "${validation_work_dir}/test_resources"

(
  cd "${validation_work_dir}"
  "${tester}"
)
python3 "${repo_root}/test/cli_integration.py" --bin-dir "${bin_dir}" --resources "${repo_root}/test/test_resources"

consumer_build="${repo_root}/build/aarch64-package-validation"
rm -rf "${consumer_build}"
cmake -S "${repo_root}/test/package_tester/shared_lib" -B "${consumer_build}" -DCMAKE_BUILD_TYPE=Release -DCCSDSPack_DIR="${cmake_dir}"
cmake --build "${consumer_build}" -- -j"$(nproc)"
ctest --test-dir "${consumer_build}" --output-on-failure -R '^installed_shared_library_consumer$'

# Execute the common acceptance body exactly once and retain its explicit marker.
"${consumer_build}/ccsdspack_hardware_acceptance"

echo "CCSDSPACK_AARCH64_TEST:PASS"
