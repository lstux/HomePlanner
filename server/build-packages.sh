#!/usr/bin/env bash
# Construit dist/ : binaires, archives .tar.gz et, si nfpm est installé, paquets .deb et .rpm.
#   VERSION=1.2.3 ./build-packages.sh        (sinon : git describe)
set -euo pipefail
cd "$(dirname "$0")"
VERSION="${VERSION:-$(git describe --tags --always --dirty 2>/dev/null | sed 's/^relay-v//; s/^v//' || echo 0.0.0)}"
# Les paquets veulent une version qui commence par un chiffre.
case "$VERSION" in [0-9]*) ;; *) VERSION="0.0.0+$VERSION" ;; esac
rm -rf dist && mkdir -p dist/bin

# amd64, arm64 (Raspberry Pi 64 bits), arm7 (Raspberry Pi 32 bits)
for ARCH in amd64 arm64 arm7; do
  case "$ARCH" in
    amd64) export GOARCH=amd64 GOARM= ;;
    arm64) export GOARCH=arm64 GOARM= ;;
    arm7)  export GOARCH=arm GOARM=7 ;;
  esac
  mkdir -p "dist/bin/$ARCH"
  CGO_ENABLED=0 GOOS=linux go build -trimpath -ldflags "-s -w -X main.version=$VERSION" -o "dist/bin/$ARCH/homeplanner-relay" ./cmd/homeplanner-relay

  pkg="homeplanner-relay-$VERSION-linux-$ARCH"
  stage="dist/$pkg"
  mkdir -p "$stage"
  cp "dist/bin/$ARCH/homeplanner-relay" "$stage/"
  cp packaging/homeplanner-relay.service packaging/relay.json packaging/nginx-homeplanner-relay.conf README.md ../LICENSE "$stage/"
  tar -C dist -czf "dist/$pkg.tar.gz" "$pkg"
  rm -rf "$stage"

  if command -v nfpm >/dev/null; then
    # nfpm ne développe pas ${ARCH} dans les chemins sources : on le fait ici.
    sed "s/\${ARCH}/$ARCH/g" nfpm.yaml > "dist/nfpm-$ARCH.yaml"
    for format in deb rpm; do
      VERSION="$VERSION" nfpm package --config "dist/nfpm-$ARCH.yaml" --packager "$format" --target dist/
    done
    rm "dist/nfpm-$ARCH.yaml"
  else
    echo "nfpm absent : pas de .deb/.rpm pour $ARCH" >&2
  fi
done
(cd dist && sha256sum *.tar.gz *.deb *.rpm 2>/dev/null > SHA256SUMS)
ls -l dist
