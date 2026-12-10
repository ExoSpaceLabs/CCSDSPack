# CCSDSPack v2.2.0

Release candidate preparation. The [qualification tracker](https://github.com/ExoSpaceLabs/CCSDSPack/issues/251) and [roadmap](docs/V2_2_ROADMAP.md) track approval and execution of the release gates. Published releases are available in the [release catalogue](https://github.com/ExoSpaceLabs/CCSDSPack/releases).

## Highlights

- Incremental C11 stream reception with caller-owned storage, bounded synchronization recovery and explicit transport timeout handling.
- Unified contiguous and split-input packet validation, structured parse diagnostics and improved C++ ownership paths.
- Bounded numeric CUC interfaces, stateless validation and full-width Manager count/index APIs.
- Transactional PUS TM codecs, Packet finalization, raw buffer setters and configuration paths.
- Verified installed-package examples, including exact wire vectors, validated segmentation and sequence rollover; versioned public API reference.

See the [changelog](CHANGELOG.md) for detailed changes and the [documentation index](docs/README.md) for application guidance. The [compliance statement](COMPLIANCE.md) defines the implemented standards subsets.

## Qualification

The pre-freeze implementation completed integrated hosted CI and independent fixed/negative tests. The [matched performance disposition](docs/PERFORMANCE.md) records 15 paired observations per scenario and baseline, allocation results and explicitly accepted hosted timing tradeoffs. Candidate-specific evidence must be attributed to the approved source/build identity.

Native Raspberry Pi 5 and physical NUCLEO-H755ZI-Q validation will use the approved frozen candidate and the [exact-source procedures](docs/V2_HARDWARE_VALIDATION.md). Target and release acceptance remain pending.

## Release and publication evidence

Candidate promotion, tagging and publication are pending. The [v2.1.0 publication record](https://github.com/ExoSpaceLabs/CCSDSPack/blob/b37cfd876aee7ae03fa488be0c786cd8d836bd3f/RELEASE_NOTES.md#release-and-publication-evidence) retains the prior release's independently verified package and registry identities. The v2.2.0 record will identify its qualified source, final CI and published artifact digests after release.
