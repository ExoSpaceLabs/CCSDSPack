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
version, architecture, and SHA-256; executes the three native C11 regression targets, then invokes
`aarch64_validate.sh` for installed package integrity and runtime-resolution
checks, installed C++ regression suite, CLI integration, installed-package consumer, and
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



## v2.2.0 physical qualification record (2026-12-12)

Both physical campaigns passed on the same clean, detached replacement
candidate `58826e2b8e750e238eb77dfd33536551a2d8d762`, VERSION 2.2.0.
The [release tracker #251](https://github.com/ExoSpaceLabs/CCSDSPack/issues/251)
preserves detailed execution evidence and the superseded candidate record.
These are functional target results, not WCET or mission timing qualification.

### Native Raspberry Pi 5

Raspberry Pi 5 Model B Rev 1.0; Debian 13 Trixie, aarch64, kernel
6.18.34+rpt-rpi-2712, GCC/G++ 14.2.0, CMake 3.31.6, Python 3.13.5.
Native DEB build/install, package integrity, C11 CTest 3/3,
C++ regression 190/190, CLI, external installed consumer 1/1,
shared acceptance and all four runner PASS markers verified.

Original candidate `de569e066622ef65d3caf38199c5ebb38f124b9e` passed
functional tests but failed ordinary installed library resolution (#254):
absolute install RPATHs selected checkout libraries. PR #255 corrected
the hosted install layout and strengthened CI and native qualification.
The replacement physical run resolves both DSOs under /usr/lib for all
four installed tools without environment overrides. Tool runtime paths
are $ORIGIN/../lib and the C++ DSO uses $ORIGIN. The original C11 DSO
hash matches the replacement. No wire source or public header changes.

| Target-reported artifact | SHA-256 |
| --- | --- |
| Native arm64 DEB | `181153ee09226515e7b56feb0142abe86cb7e97905870842ed3d7aaddfce9507` |
| libccsdspack.so.2.2.0 | `59628a4f4c391e334129bc437b927e48fcce2a4d66fedb803d34c3716311d2ff` |
| libccsdspack_c.so.2.2.0 | `2faa743ac26a231357594cd968c74737eed8df5f67879b6a05c47faaae24080f` |

Reviewed user-supplied log `ccsdspack-v2.2.0-aarch64-58826e2-validation.log`
SHA-256 `586f4600cbd5db26a29864a303158edc8563ce788303de6f8b187c191a14927c`
and matching terminal transcript. DEB and library hashes are reported by
the target; raw package bytes were not independently provided for inspection.

### Physical NUCLEO-H755ZI-Q

Ubuntu 22.04 host, ARM GNU GCC/G++ 10.3.1, CMake 3.22.1, OpenOCD 0.11.0,
ST-LINK V3J16M8, VCP at 115200 8N1. DAS tag v0.1.0 verified at
`8553d903a615fe99e2a3a434f876b51f9542fd46`; STM32CubeH7 CMSIS at
`f5c0b7a2b1f6eb26fde150f72edb2d7deb647066`, device submodule
`e8d40ae6e2fa06afe5b46d24756f141b363342a7`.

MCU package and complete ELF linked successfully. OpenOCD reported
Programming Finished and Verified OK. Separate UART transcript records
all eight BEGIN/PASS sections, TEST:PASS:all, RESULT_CODE:0,
RESULT_NAME:Pass, HARDWARE_TEST:PASS and END, followed by host PASS.
No target FAIL/FAULT. Target reports C++17, 400 MHz core clock, effective
baud 115207, heap capacity 507664 bytes and peak 2980 bytes for this workload.
Independent ELF inspection confirms ARMv7E-M Thumb-2 hard-float ABI;
text/data/bss 77556/112/128 bytes, total 77796. No undefined ELF symbols.
The reported clock is not an independent frequency measurement; heap usage
is not a worst-case bound. Standalone C-only physical execution was not
part of this C++ acceptance harness.

| Independently inspected artifact | SHA-256 |
| --- | --- |
| MCU package | `c50810a01d15c26583254aa9c045c2d99756d44bd8d8831243d9399be86d1825` |
| libccsdspack.a | `b587e01b7230e1b5d0aa761a6a510815092d5e44dd28299d7554d5818f9046e9` |
| libccsdspack_c.a | `c6b0491885e5cc371d53125b0e3ea2e7b2edb4395cd961ad50875ed89b2f48de` |
| ELF | `c7bf668e39767dabad0bd229517e56ef878941c9b123151b0df8e3b677f6591b` |
| Link map | `58abd1320d4f691e6a4dc7d8016ee04860733896df6a57aa00e80ce2920bca56` |
| UART log | `533bf73c4aa6caee9990eb27de06de327ab499341dd2dcca226626e810a11703` |
| OpenOCD log | `de15e5812fff79449c17af22b9dbe3868b2a47e6c1fec3733d451bc7dcd22c07` |
| User evidence archive | `434a9c9f0279003dfd5c1d8efd27719a4355ddceee17537e0ce268cc44c202b0` |

The user archive (367597 bytes) contains package, ELF, map, toolchain,
build and separate device logs. Hashes of the nested artifacts were
independently recomputed and match embedded/reported identities.
Raw user archives are retained outside the source tree; hashes and
dispositions are recorded here and in #251.

Nonblocking tooling findings retained: 26 C compiler warnings from passing
C++-specific -fno-rtti to C; two OpenOCD debug-register read failures
during examine/reset, speed fallback and flash erase-alignment warning.
Successful programming verification and fresh target identities followed
by complete UART PASS establish functional acceptance. The combined
console interleaves one UART line with debugger shutdown; separate UART
is intact. Do not describe the debugger log as error-free.

### Hosted cross-build comparison

[Integrated Linux run 48998688840](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48998688840),
Ubuntu 22.04 job 150709924970, produced all three packages and the H755
firmware (build-only). Artifacts: packages 16626778290, firmware 16627022575.
Reported MCU package SHA-256
`0a677b6aeaee4d5f85525e522d514fc8ea48a1cc42bddd2642f9c620c5a8ab8c`,
ELF SHA-256
`8aa5ecea2bc373dd1c8fc5b28253a64b3c0e0aa2bb0f6cebc0fb453e08908f6c`.
The linked static archive hash matches the physically executed package
and earlier frozen CI archive; text/data/bss also match. Package and ELF
hashes differ from the physical build. CI hashes are log-reported;
the CI package bytes were not independently downloaded for this comparison.
Do not infer bit-identical published artifacts.

No further physical run is required for evidence-only changes; any
qualification-impacting source, package configuration or harness change
requires reassessment before promotion.
