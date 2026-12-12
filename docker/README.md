# CCSDSPack Docker image

This Dockerfile builds an Ubuntu 22.04 image and installs the x86_64 DEB from an
**exact CCSDSPack GitHub release tag**. It does not implicitly resolve the latest
release.

## Build

Use an existing published tag. The examples below target v2.2.0; the
[release catalogue](https://github.com/ExoSpaceLabs/CCSDSPack/releases)
provides available tags and package assets.

From the repository root:

```bash
docker build \
  --build-arg CCSDSPACK_TAG=v2.2.0 \
  -t ccsdspack:v2.2.0 \
  -f docker/Dockerfile docker
```

Alternatively, run `bash docker/build_docker.sh v2.2.0` from any directory to build the image and execute its installed tester. This requires the release assets for the tag to exist.

The release workflow uses the same mechanism and publishes both the versioned
GHCR tag and `latest` only from a Git release tag.

## Interactive shell

```bash
docker run -it --rm ccsdspack:v2.2.0 bash
```

## Run the installed tester

```bash
docker run --rm ccsdspack:v2.2.0 /usr/bin/CCSDSPack_tester
```
