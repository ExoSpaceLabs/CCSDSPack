# Qualification and historical records

The following immutable repository snapshots preserve the original source identities, measurements, findings, procedures and acceptance decisions. They are evidence for their recorded versions. Current application guidance is in the [documentation index](../README.md); current qualification is tracked in the [roadmap](../V2_2_ROADMAP.md).

## v1.2

- [v1.2 behavior](https://github.com/ExoSpaceLabs/CCSDSPack/blob/e48bd05c372f25c14585021ba6812e344d5affb0/docs/V1_2_CURRENT_BEHAVIOUR.md)
- [v1.2 hardware evidence](https://github.com/ExoSpaceLabs/CCSDSPack/blob/e48bd05c372f25c14585021ba6812e344d5affb0/docs/V1_2_HARDWARE_VALIDATION.md)
- [v1.2 STM32 procedure](https://github.com/ExoSpaceLabs/CCSDSPack/blob/e48bd05c372f25c14585021ba6812e344d5affb0/docs/V1_2_STM32_VALIDATION_STEPS.md)

## v2.0 and v2.1

- [v2.0/v2.1 hardware campaigns](https://github.com/ExoSpaceLabs/CCSDSPack/blob/e48bd05c372f25c14585021ba6812e344d5affb0/docs/V2_HARDWARE_VALIDATION.md)
- [v2.1 release acceptance record](https://github.com/ExoSpaceLabs/CCSDSPack/blob/e48bd05c372f25c14585021ba6812e344d5affb0/V2_TRANSITION_ACCEPTANCE_LIST.md)
- [Previous compliance statement](https://github.com/ExoSpaceLabs/CCSDSPack/blob/e48bd05c372f25c14585021ba6812e344d5affb0/COMPLIANCE.md) · [CCSDS matrix](https://github.com/ExoSpaceLabs/CCSDSPack/blob/e48bd05c372f25c14585021ba6812e344d5affb0/CCSDS_COMPLIANCE.md) · [PUS/CUC baseline](https://github.com/ExoSpaceLabs/CCSDSPack/blob/e48bd05c372f25c14585021ba6812e344d5affb0/docs/PUS_CUC_COMPLIANCE.md)
- [v2.1 release notes](https://github.com/ExoSpaceLabs/CCSDSPack/blob/e48bd05c372f25c14585021ba6812e344d5affb0/RELEASE_NOTES.md)
- [Historical v1.2 third-party notice](https://github.com/ExoSpaceLabs/CCSDSPack/blob/v1.2.0/Notice.md) (v1.2 STM32 example attribution)

## v2.2 development

- [v2.2 architecture audit](https://github.com/ExoSpaceLabs/CCSDSPack/blob/e48bd05c372f25c14585021ba6812e344d5affb0/docs/V2_2_ARCHITECTURE_AUDIT.md)
- [v2.2 duplication audit](https://github.com/ExoSpaceLabs/CCSDSPack/blob/e48bd05c372f25c14585021ba6812e344d5affb0/docs/V2_2_DUPLICATION_FINAL_AUDIT.md)
- [C11/C++ boundary audit](https://github.com/ExoSpaceLabs/CCSDSPack/blob/e48bd05c372f25c14585021ba6812e344d5affb0/docs/C_CPP_BOUNDARY.md)
- [Complete performance history and campaign tables](https://github.com/ExoSpaceLabs/CCSDSPack/blob/e48bd05c372f25c14585021ba6812e344d5affb0/docs/PERFORMANCE.md)
- [Current hosted performance disposition](../PERFORMANCE.md)

The historical document links in the preceding three version sections use commit `e48bd05c372f25c14585021ba6812e344d5affb0` except the explicitly tagged v1.2 notice. The archived records retain their original wording and source-specific limitations.

## Retired CI campaigns

- [Historical Linux workflow with completed branch-specific campaigns](https://github.com/ExoSpaceLabs/CCSDSPack/blob/1624bf6b099aabf8bed267612e1af9edc98fec0f/.github/workflows/linux.yml)
- [Historical manual UML generator](https://github.com/ExoSpaceLabs/CCSDSPack/blob/1624bf6b099aabf8bed267612e1af9edc98fec0f/.github/workflows/uml.yml) and [configuration](https://github.com/ExoSpaceLabs/CCSDSPack/blob/1624bf6b099aabf8bed267612e1af9edc98fec0f/clang-uml.yaml)
- [Repeated matched qualification workflow](https://github.com/ExoSpaceLabs/CCSDSPack/blob/97efe21bcf3413978600d7d19f67ee6e1ebb5214/.github/workflows/release-wide-performance.yml)

The maintained architecture diagrams use Mermaid. The matched runner is retained in the current repository; see [performance qualification](../PERFORMANCE.md#reproducing-matched-qualification). Historical workflow runs and evidence remain associated with their original commits.

## Historical diagram snapshots

The old draw.io architecture and packet illustrations are preserved at the immutable [architecture source](https://github.com/ExoSpaceLabs/CCSDSPack/blob/58826e2b8e750e238eb77dfd33536551a2d8d762/docs/imgs/CCSDSPack_architecture.drawio), [architecture PNG](https://github.com/ExoSpaceLabs/CCSDSPack/blob/58826e2b8e750e238eb77dfd33536551a2d8d762/docs/imgs/CCSDSPack_architecture.drawio.png), [packet source](https://github.com/ExoSpaceLabs/CCSDSPack/blob/58826e2b8e750e238eb77dfd33536551a2d8d762/docs/imgs/ccsdsPacket.drawio), and [packet PNG](https://github.com/ExoSpaceLabs/CCSDSPack/blob/58826e2b8e750e238eb77dfd33536551a2d8d762/docs/imgs/ccsdsPacket.drawio.png). The architecture illustration is superseded by the [maintained architecture](../ARCHITECTURE.md). The original packet illustration and its editable source have been restored to the [main README](../../README.md#space-packet-model), with clarifications in the surrounding text; the [Space Packet profile](../CCSDS_133_0_B_2_PROFILE.md) defines the current wire contract.
