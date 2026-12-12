<!--
Copyright 2025-2026 ExoSpaceLabs
SPDX-License-Identifier: Apache-2.0
-->

# CCSDSPack documentation

Start with the [project README](../README.md) for installation and a C++ quickstart. This index covers the v2.2.0 API. The [release catalogue](https://github.com/ExoSpaceLabs/CCSDSPack/releases) identifies published versions; the [roadmap](V2_2_ROADMAP.md) tracks qualification. Use documentation from the same revision as the installed library.

## Application development

| Guide | Purpose |
| --- | --- |
| [Architecture](ARCHITECTURE.md) | Components, ownership and build profiles |
| [C11 API](C_API.md) | Standalone protocol core and caller-owned buffers |
| [Examples](../example/README.md) | Runnable C11/C++17 consumers and configuration templates |
| [Packet processing flow](FLOW.md) | Packet and Manager lifecycle |
| [Raw-buffer APIs](RAW_BUFFERS.md) | Bounded transport interfaces and ownership |
| [PUS tailoring](MISSION_TAILORING.md) | Concrete headers, mission choices and CUC |
| [Structured validation](VALIDATION.md) | Named checks and sequence state |
| [Error handling](ERROR.md) | Result and C status codes |
| [Incremental stream receiver (v2.2)](STREAM_RECEIVER.md) | Chunked input and synchronization recovery |
| [Released API reference](https://exospacelabs.github.io/CCSDSPack/html/) | Generated reference for the release branch |

## Integration

- [Configuration](CONFIG.md) and [command-line tools](CLI.md)
- [Packages](PACKAGES.md), [cross-builds](CROSSBUILD.md) and [Docker](../docker/README.md)
- [Migrating v1.2 to v2.0](MIGRATION_V1_TO_V2.md)

## Standards and conformance

- [Compliance statement](../COMPLIANCE.md) and [CCSDS compliance matrix](../CCSDS_COMPLIANCE.md)
- [Space Packet profile](CCSDS_133_0_B_2_PROFILE.md)
- [PUS/CUC compliance](PUS_CUC_COMPLIANCE.md) and [independent PUS-C evidence](PUS_C_EVIDENCE.md)
- [Validation-code evidence](VALIDATION_EVIDENCE.md)

## Development and qualification

- [Contribution and release workflow](../CONTRIBUTING.md)
- [v2.2 roadmap](V2_2_ROADMAP.md)
- [Performance measurements](PERFORMANCE.md) and [robustness gates](ROBUSTNESS.md)
- [Exact-source target qualification](V2_HARDWARE_VALIDATION.md) and [STM32H755 harness procedure](../test/package_tester/stm32h7xx/H755_INTEGRATION.md)

## Releases and evidence

- [Changelog](../CHANGELOG.md) and [release notes](../RELEASE_NOTES.md)
- [Qualification and historical archive](archive/README.md)
- [License](../LICENSE) and [notice](../Notice.md)

Documentation maintenance follows the [contribution guide](../CONTRIBUTING.md).
