# v2.2 development plan

[Documentation index](README.md) | [Architecture](ARCHITECTURE.md) | [Architecture audit](V2_2_ARCHITECTURE_AUDIT.md) | [Performance](PERFORMANCE.md)

The development comparison baseline was v2.1.0. v2.2 development and qualification took place on `develop` under the [release workflow](../CONTRIBUTING.md). The frozen candidate uses `VERSION=2.2.0`; its replacement implementation SHA is `58826e2b8e750e238eb77dfd33536551a2d8d762`. The [release tracker #251](https://github.com/ExoSpaceLabs/CCSDSPack/issues/251) records the approval, exact source and execution evidence for the next gates.

## Integrated development status

| Work package | Disposition |
| --- | --- |
| [#38](https://github.com/ExoSpaceLabs/CCSDSPack/issues/38) Incremental C receiver | Integrated via #181; [receiver contract](STREAM_RECEIVER.md) |
| [#182](https://github.com/ExoSpaceLabs/CCSDSPack/issues/182) Split-buffer wire policy | Integrated via #184; ownership optimization #241 accepted under #240 |
| [#166](https://github.com/ExoSpaceLabs/CCSDSPack/issues/166) CUC wrappers | Closed; bounded CUC and TM timestamp paths integrated via #202 |
| [#187](https://github.com/ExoSpaceLabs/CCSDSPack/issues/187) A-01–A-13 | Closed; [architecture dispositions](V2_2_ARCHITECTURE_AUDIT.md) |
| [#222](https://github.com/ExoSpaceLabs/CCSDSPack/issues/222) D-01–D-12 and hosted acceptance | Closed; [duplication dispositions](V2_2_DUPLICATION_FINAL_AUDIT.md) |
| [#242](https://github.com/ExoSpaceLabs/CCSDSPack/issues/242) Manager segmentation | Closed; #243 direct planned-span ownership path |
| [#176](https://github.com/ExoSpaceLabs/CCSDSPack/issues/176) Tester fixtures | Closed; #185 explicit package fixture list |
| [#246](https://github.com/ExoSpaceLabs/CCSDSPack/issues/246) Documentation audit | Closed; #250 and integrated CI passed |

## Hosted qualification checkpoint

The integrated implementation `3ef635213f2bd1f316297da137947b0a8d1c5d47` completed hosted CI and 190/190 C++ tests on Ubuntu 24.04. Evidence-only PRs #244 and #245 concluded the scoped hosted acceptance at `d4dfa3eafd7e3105370c6a92247f17da61b6a1e7`.

Final integration: [Linux](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48296582418), [Windows](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48296582451) and [robustness](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48296582503) passed; [#245 Doxygen](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48294962342) passed. The [repeated performance disposition](PERFORMANCE.md#v22-repeated-hosted-performance-disposition-2026-12-09) records 15 paired measurements per scenario and baseline, allocation results and accepted hosted timing tradeoffs. The [architecture and protocol authority](ARCHITECTURE.md#protocol-authority-and-extension-contracts) defines the maintained protocol and ownership boundaries.

## Pre-promotion qualification record

- [x] Integrate documentation reconciliation and example verification under #246/#250.
- [x] Verify final integrated CI and close #246.
- [x] Approve the v2.2.0 metadata and freeze the replacement candidate after #255.
- [x] Complete integrated hosted CI for the replacement candidate.
- [x] Review exact-source repeated matched performance and documentation evidence ([run 49004025665](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/49004025665)); accepted measured hosted tradeoffs, 4/4 extracted examples and versioned Doxygen.
- [x] Qualify native Raspberry Pi 5 and physical NUCLEO-H755ZI-Q Cortex-M7 on the same replacement frozen source; capture package, library, firmware and execution evidence. No mission-specific timing budget supplied.
- [x] Review the final evidence-only diff and obtain release promotion authorization.
- [ ] Promote through the approved `develop -> main` PR after final metadata CI.
- [ ] Verify final main CI, immutable tagging and tagged publication.

The [hardware record](V2_HARDWARE_VALIDATION.md) records both successful v2.2.0 physical runs and preserves the v2.1 baseline via archive links. Runtime path defect #254 was corrected by #255 and verified on Pi 5. Integrated [Linux](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48998688840), [Windows](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48998688815) and [robustness](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48998688929) passed. The evidence-only PR #256 was integrated at `f8a0c825919a016d20560daed5659f844599a6e3`; integrated [Linux](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/49007478417), [Windows](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/49007478360) and [robustness](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/49007478348) passed. Release promotion authorized on 12 December 2026, conditional on remaining CI. This checklist is a pre-promotion snapshot; the live [release tracker #251](https://github.com/ExoSpaceLabs/CCSDSPack/issues/251) records subsequent CI, promotion, immutable tag and publication verification.

## Future scope

- Build/tooling cleanup: scope C++-only MCU flags to C++ compilation and review the nonblocking OpenOCD examination diagnostics recorded during H755 qualification. Do not disturb the current freeze for these findings alone.

- Optional C11 packet-processing context: review against concrete EXN OBC consumer requirements.
- CFDP (#39–#41) and Python bindings (#37): independent future work packages.
