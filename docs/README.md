<!--
Copyright 2025-2026 ExoSpaceLabs
SPDX-License-Identifier: Apache-2.0
-->

# CCSDSPack documentation

Start with the [project README](../README.md) for installation and a C++ quickstart. This index covers the v2 API and v2.2 development extensions. The [v2.1.0 release](https://github.com/ExoSpaceLabs/CCSDSPack/tree/v2.1.0) provides the matching released documentation; the [roadmap](V2_2_ROADMAP.md) tracks development qualification.

## Application development

| Guide | Purpose |
| --- | --- |
| [Architecture](ARCHITECTURE.md) | Components, ownership and build profiles |
| [C11 API](C_API.md) | Standalone protocol core and caller-owned buffers |
| [Examples](EXAMPLES.md) · [Installed examples](../example/README.md) | C++ workflows and runnable consumers |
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
- [C11/C++ responsibility matrix](C_CPP_BOUNDARY.md)
- [Architecture audit and dispositions](V2_2_ARCHITECTURE_AUDIT.md)
- [Duplication audit and dispositions](V2_2_DUPLICATION_FINAL_AUDIT.md)
- [Performance measurements](PERFORMANCE.md) and [robustness gates](ROBUSTNESS.md)
- [v2 hardware evidence](V2_HARDWARE_VALIDATION.md) and [STM32H755 harness procedure](../test/package_tester/stm32h7xx/H755_INTEGRATION.md)

## Release and historical records

- [Changelog](../CHANGELOG.md), [release notes](../RELEASE_NOTES.md) and [v2.1 acceptance record](../V2_TRANSITION_ACCEPTANCE_LIST.md)
- [v1.2 behavior](V1_2_CURRENT_BEHAVIOUR.md), [v1.2 hardware evidence](V1_2_HARDWARE_VALIDATION.md) and [v1.2 STM32 procedure](V1_2_STM32_VALIDATION_STEPS.md)
- [License](../LICENSE) and [notice](../Notice.md)

Historical procedures apply to their recorded source and release. Use the current integration guides for new applications. The Mermaid diagrams in [architecture](ARCHITECTURE.md) are the maintained component model; the legacy architecture drawing under `imgs/` is historical.

## Documentation maintenance

The documentation workflow validates tracked local links and heading fragments, compiles and runs the marked complete C11/C++17 examples against the installed package, and generates the API reference using `VERSION`. Run the same link/example extraction locally with `python3 test/check_docs.py --extract-dir build-docs/examples`. Build the extracted CMake project against the installed package. To generate the reference locally, run from the repository root:

```bash
export CCSDSPACK_DOC_VERSION="$(bash test/package_tester/read_source_version.sh)"
doxygen Doxyfile
```

The generated reference is under `html/html/`. Complete programs use a `docs-check` marker; application-dependent fragments remain illustrative. External URLs are reviewed separately.
