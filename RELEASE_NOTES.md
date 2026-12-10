# CCSDSPack v2.1.0

Released 25 October 2026. [Published packages](https://github.com/ExoSpaceLabs/CCSDSPack/releases/tag/v2.1.0) · [Changelog](CHANGELOG.md) · [Integration guides](docs/README.md)

## Highlights

- Standalone allocation-free C11 protocol core with caller-owned buffers and explicit status codes.
- Compatible optional C++17 Packet/Manager ownership API and exported CMake targets.
- Reduced copying and allocation in raw parsing and packet serialization.
- Hosted and bare-metal package profiles, independent wire evidence and native/physical qualification.

The [compliance statement](COMPLIANCE.md) defines the supported standards scope. [Full release-era technical notes](https://github.com/ExoSpaceLabs/CCSDSPack/blob/e48bd05c372f25c14585021ba6812e344d5affb0/RELEASE_NOTES.md) and the [historical performance campaign](https://github.com/ExoSpaceLabs/CCSDSPack/blob/e48bd05c372f25c14585021ba6812e344d5affb0/docs/PERFORMANCE.md) preserve detailed measurements and coverage.

## Release and publication evidence

The frozen implementation `8d6fe89a946fafd2be0d48917aa77fe473f89ecf` passed native Raspberry Pi 5 and physical STM32H755 qualification on 25 October 2026. Source, package, library and firmware identities are recorded in [hardware evidence](https://github.com/ExoSpaceLabs/CCSDSPack/blob/e48bd05c372f25c14585021ba6812e344d5affb0/docs/V2_HARDWARE_VALIDATION.md).

Promotion PR #178 merged at `92a345e71a6f85c07683126d9789973a4cf76937`. The diff from the qualified implementation contains six Markdown files. Final main CI passed: [Linux](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/40196365818), [Windows](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/40196365733), [Robustness](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/40196365735) and [Doxygen](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/40196365691). Annotated tag `v2.1.0` points to the promotion commit.

The [tagged publication workflow](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/40196549442) uploaded the packages and published both GHCR tags on 25 October 2026. The following published asset digests were independently verified on 10 December 2026:

| Asset | SHA-256 |
| --- | --- |
| `ccsdspack-v2.1.0-Generic-arm.tar.gz` | `e0933f678e5f2410c780f1100acd5995bab23716d3eeaffb13bdcccaaca644c5` |
| `ccsdspack-v2.1.0-Linux-arm64.deb` | `6b851a7084b3b1e9d16d4db2a382fe5c8317a993814e0802fb543bd75e090280` |
| `ccsdspack-v2.1.0-Linux-x86_64.deb` | `3262f1d03a6db031fecdc0e2caba912ab43d042e8425727bd4d9f2fb50f7d377` |

The publication log records both `ghcr.io/exospacelabs/ccsdspack:v2.1.0` and `:latest` at digest `sha256:a3ec7ef88036d1bc49fdd4224f164567a98cfb1aee2a2212569ffc04bedca474` at publication time. The [independent verification workflow](https://github.com/ExoSpaceLabs/CCSDSPack/actions/runs/48509638160) on 10 December 2026 downloaded all three assets and matched their SHA-256 values, checked the DEB package names, versions and architectures, listed the MCU archive contents, verified both live registry manifests against their computed digests and successfully pulled the image by digest. Evidence artifact: `v2.1.0-publication-verification` (16383879505). Published package hashes and hardware-campaign package hashes identify distinct builds.

See the [acceptance record](V2_TRANSITION_ACCEPTANCE_LIST.md) and [release control](CONTRIBUTING.md) for the corresponding gates. The [v2.2 roadmap](docs/V2_2_ROADMAP.md) tracks the next qualification campaign.
