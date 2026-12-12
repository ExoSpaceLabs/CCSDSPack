# Packages

[Documentation index](README.md) | [Cross-build guide](CROSSBUILD.md)

## Package generation

`package.sh` configures, builds, and invokes CPack:

```bash
./package.sh -p DEB
```

Supported options:

- `-p` / `--package-type`: `DEB`, `RPM`, `TGZ`, or `MCU`;
- `-t` / `--toolchain`: optional CMake toolchain file;
- `-m` / `--mcu-flags`: additional MCU compiler flags forwarded to the library and compile/link probe;
- `--help`: usage.

Artifacts are written under `packages/`. Release CI requires fresh x86_64 and arm64 DEBs and the MCU archive for the exact `VERSION`, checks DEB package name/version/architecture, verifies that the MCU archive is readable, records SHA-256 values, and rejects any failed build or missing release artifact. Package generation should run as a normal user; elevated privileges are only needed for system installation/removal.

## Installed CMake package

```cmake
find_package(CCSDSPack 2.2 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE ccsdspack::CCSDSPack)
target_compile_features(my_app PRIVATE cxx_std_17)
```

Consumers that require the exact release can use:

```cmake
find_package(CCSDSPack 2.2.0 EXACT CONFIG REQUIRED)
```

The default hosted package exports both `ccsdspack::c` (the C11 protocol core) and `ccsdspack::CCSDSPack` (the C++17 ownership/convenience layer). A build configured with `CCSDSPACK_BUILD_CPP=OFF` exports **only** `ccsdspack::c` and installs only the standalone C headers. The MCU build exports the static core and, when enabled, the C++17 archive; hosted configuration, file-I/O, and CLI helpers are not MCU library APIs. The internal `exec_utils.h` CLI helper is not part of installed library headers.

## Linux packages

Example DEB installation:

```bash
sudo dpkg -i packages/ccsdspack-v<version>-Linux-<architecture>.deb
```

Hosted Linux tools locate their packaged shared libraries using relative ELF loader paths derived from the configured install layout. The C++ shared library locates the C11 core alongside it. The Linux qualification gate verifies the resolved library paths in a staged install and a relocated native DEB without `LD_LIBRARY_PATH` or `LD_PRELOAD` overrides.

Packages that include `CCSDSPack_tester` install **eight explicitly whitelisted committed fixtures**: `test_config.cfg`, `templatePacket.bin`, and six independent CCSDS golden-vector `.hex` files. The tester also generates round-trip files at runtime; those are not distributed in the package. The old v1 `test_resources/config.cfg` (PVN=1, obsolete secondary-header claim) was retired in v2.2 development. These fixtures are not runtime dependencies of the library or CLI tools.

## Target validation

Use the [exact-source qualification procedure](V2_HARDWARE_VALIDATION.md) for native arm64 and physical Cortex-M7 acceptance.

## Bare-metal package

The MCU path uses `CCSDSPACK_BUILD_MCU=ON` and optional `CCSDSPACK_MCU_FLAGS`. It builds the C11 core and, when `CCSDSPACK_BUILD_CPP=ON`, the compatible C++17 static library while excluding hosted configuration/CLI components.

The STM32H7 reference harness is under `test/package_tester/stm32h7xx/`. Physical execution is recorded separately from cross-build/compile-link evidence.

See [CROSSBUILD.md](CROSSBUILD.md).
