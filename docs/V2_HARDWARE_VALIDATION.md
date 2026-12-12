<!--
Copyright 2025-2026 ExoSpaceLabs
SPDX-License-Identifier: Apache-2.0
-->

# Exact-source target qualification

The [archived hardware record](https://github.com/ExoSpaceLabs/CCSDSPack/blob/e48bd05c372f25c14585021ba6812e344d5affb0/docs/V2_HARDWARE_VALIDATION.md) preserves v2.0 and v2.1 physical results, package/firmware identities and historical procedures. The frozen v2.1 implementation `8d6fe89` passed both targets on 25 October 2026. See [release publication](https://github.com/ExoSpaceLabs/CCSDSPack/blob/b37cfd876aee7ae03fa488be0c786cd8d836bd3f/RELEASE_NOTES.md#release-and-publication-evidence) for published artifact verification. Use an approved candidate for a new campaign.

### Raspberry Pi 5 / arm64 rerun

For a new qualification, prepare a clean checkout of the explicitly approved implementation SHA on native arm64. Set `CANDIDATE_SHA` to that full SHA in the shell before proceeding:

```bash
git fetch origin
git switch --detach "$CANDIDATE_SHA"
test "$(git rev-parse HEAD)" = "$CANDIDATE_SHA" || exit 1
test -z "$(git status --porcelain)" || exit 1
bash test/package_tester/run_aarch64_validation.sh
```

The top-level runner records the board, architecture, OS, kernel, compiler,
CMake, Python, branch, source SHA, and source version; removes previous native
build/package output; builds the DEB from scratch; validates package name,
version, architecture, and SHA-256; then invokes `aarch64_validate.sh` for the
three native C11 regression targets, installed package integrity and runtime-resolution checks,
installed C++ regression suite, CLI integration, installed-package consumer, and
shared hardware-acceptance body. The complete run is saved by default to
`~/ccsdspack-v<version>-aarch64-validation.log`.

The runner deliberately does not install missing host dependencies or update
the source checkout. Those are preparation steps, not part of release
qualification.

Acceptance requires:

```text
CCSDSPACK_INSTALLED_RUNTIME:PASS
CCSDSPACK_HARDWARE_TEST:PASS
CCSDSPACK_AARCH64_TEST:PASS
CCSDSPACK_AARCH64_RUNNER:PASS
```

`aarch64_validate.sh <package.deb>` remains available as the lower-level
package validator when an already-built ARM64 package must be qualified
directly.

### NUCLEO-H755ZI-Q / Cortex-M7 rerun

The complete standalone procedure, including the test-only DAS `v0.1.0` pin and expected UART markers, is in [STM32H755 integration](../test/package_tester/stm32h7xx/H755_INTEGRATION.md).

The physical harness is a standalone CMake/OpenOCD application. It links
the generated CCSDSPack MCU package with the pinned Device Abstraction Stack
(DAS), which supplies Cortex-M startup/vector/linker support, board clocking and
the ST-LINK VCP UART. It does **not** use STM32CubeIDE, STM32 HAL, the Nucleo
BSP, generated vendor makefiles, or a CM4 companion project.

For a future physical qualification, set `CANDIDATE_SHA` to the same approved full implementation SHA as the native campaign and select its clean detached checkout. Generate the MCU package from that checkout:

```bash
test "$(git rev-parse HEAD)" = "$CANDIDATE_SHA" || exit 1
test -z "$(git status --porcelain)" || exit 1
./package.sh \
  -t cmake/toolchains/arm-none-eabi.cmake \
  -p MCU \
  -m "-fno-exceptions -fno-rtti -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard"
```

Execute the build/flash/UART flow using the package matching the candidate's `VERSION`:

```bash
VERSION=$(tr -d '[:space:]' < VERSION)
PACKAGE="packages/ccsdspack-v${VERSION}-Generic-arm.tar.gz"
sha256sum "$PACKAGE"
bash test/package_tester/stm32h7xx/run_h755_validation.sh \
  --package "$PACKAGE" \
  --source-sha "$CANDIDATE_SHA"
```

The runner pins DAS and the minimal STM32 CMSIS source revision, builds the
standalone Cortex-M7 ELF, records its SHA-256 and `text/data/bss`, programs and
verifies it through OpenOCD, captures the ST-LINK VCP at 115200 8N1, and fails
unless the target emits:

```text
CCSDSPACK_HARDWARE_TEST:PASS
```

The UART transcript also contains candidate/package/DAS/compiler/runtime
identity, per-section BEGIN/PASS markers, symbolic failure names, and explicit
HardFault/MemManage/BusFault/UsageFault markers.

For future releases, record the exact candidate SHA, MCU package SHA-256,
linked ELF SHA-256, compiler version, final ELF text/data/bss, complete UART
transcript, and OpenOCD program/verify log before release promotion. See
`test/package_tester/stm32h7xx/H755_INTEGRATION.md` for the full procedure.

