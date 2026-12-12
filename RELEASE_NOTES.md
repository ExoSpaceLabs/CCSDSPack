# CCSDSPack v2.2.0

Release approved on 12 December 2026 following hosted regression, matched performance review and physical target acceptance. The [qualification tracker](https://github.com/ExoSpaceLabs/CCSDSPack/issues/251) and [roadmap](https://github.com/ExoSpaceLabs/CCSDSPack/blob/v2.2.0/docs/V2_2_ROADMAP.md) track approval and execution of the release gates. Published releases are available in the [release catalogue](https://github.com/ExoSpaceLabs/CCSDSPack/releases).

## Highlights

- Incremental C11 stream reception with caller-owned storage, bounded synchronization recovery and explicit transport timeout handling.
- Unified contiguous and split-input packet validation, structured parse diagnostics and improved C++ ownership paths.
- Bounded numeric CUC interfaces, stateless validation and full-width Manager count/index APIs.
- Transactional PUS TM codecs, Packet finalization, raw buffer setters and configuration paths.
- Verified installed-package examples, including exact wire vectors, validated segmentation and sequence rollover; versioned public API reference.
- Relocatable hosted install runtime paths and explicit installed library isolation checks; native Raspberry Pi qualification includes all three C11 regression suites. Release CI requires the complete fresh versioned package set and checks package identities before upload.

See the [changelog](https://github.com/ExoSpaceLabs/CCSDSPack/blob/v2.2.0/CHANGELOG.md) for detailed changes and the [documentation index](https://github.com/ExoSpaceLabs/CCSDSPack/blob/v2.2.0/docs/README.md) for application guidance. The [compliance statement](https://github.com/ExoSpaceLabs/CCSDSPack/blob/v2.2.0/COMPLIANCE.md) defines the implemented standards subsets.

## Qualification

The pre-freeze implementation completed integrated hosted CI and independent fixed/negative tests. The [matched performance disposition](https://github.com/ExoSpaceLabs/CCSDSPack/blob/v2.2.0/docs/PERFORMANCE.md) records 15 paired observations per scenario and baseline, allocation results and explicitly accepted hosted timing tradeoffs. Candidate-specific evidence must be attributed to the approved source/build identity.

The replacement candidate `58826e2b8e750e238eb77dfd33536551a2d8d762` passed [both physical campaigns](https://github.com/ExoSpaceLabs/CCSDSPack/blob/v2.2.0/docs/V2_HARDWARE_VALIDATION.md) on 12 December 2026: native Pi 5 (C11 3/3, C++ 190/190, installed package integrity/runtime isolation, CLI and shared acceptance) and NUCLEO-H755ZI-Q Cortex-M7 (eight sections, verified flash, target PASS). Linux, Windows and robustness CI passed on the same candidate; the final [exact-source matched performance and documentation rerun](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/49004025665) passed and its measured hosted tradeoffs are accepted. See [performance results](https://github.com/ExoSpaceLabs/CCSDSPack/blob/v2.2.0/docs/PERFORMANCE.md#replacement-candidate-reconciliation-2026-12-12). No new normative scope or target timing guarantee is claimed.

## Release and publication evidence

Release approval was recorded on 12 December 2026. The release workflow gates immutable tagging and publication on successful same-SHA main CI. The live [qualification and publication record](https://github.com/ExoSpaceLabs/CCSDSPack/issues/251) and [v2.2.0 release entry](https://github.com/ExoSpaceLabs/CCSDSPack/releases/tag/v2.2.0) identify actual promotion, publication and artifact verification status. The [v2.1.0 publication record](https://github.com/ExoSpaceLabs/CCSDSPack/blob/b37cfd876aee7ae03fa488be0c786cd8d836bd3f/RELEASE_NOTES.md#release-and-publication-evidence) retains the prior release's independently verified package and registry identities. The tagged release notes record pre-promotion qualification; the live tracker records final publication evidence without modifying the immutable tag.
