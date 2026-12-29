#!/usr/bin/env bash
# Compila el RPM de Forclip dentro de un contenedor Podman Fedora 45.
# Deja el RPM en dist/, el tarball fuente y los binarios en native/build/
# y regenera dist/SHA256SUMS.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SPEC="$ROOT/native/packaging/forclip.spec"
IMAGE="${FORCLIP_BUILD_IMAGE:-registry.fedoraproject.org/fedora:45}"
VERSION="$(awk '/^Version:/ {print $2; exit}' "$SPEC")"
RELEASE="$(awk '/^Release:/ {sub(/%.*/, "", $2); print $2; exit}' "$SPEC")"
NAME="$(awk '/^Name:/ {print $2; exit}' "$SPEC")"

echo "[forclip-build] version=$VERSION-$RELEASE imagen=$IMAGE"

WORK="$(mktemp -d "${TMPDIR:-/tmp}/forclip-build.XXXXXXXX")"
CTR="forclip-build-$$-$(date +%s)"
cleanup() {
  podman rm -f "$CTR" >/dev/null 2>&1 || true
  rm -rf "$WORK"
}
trap cleanup EXIT

mkdir -p "$WORK/rpmbuild"/{BUILD,BUILDROOT,RPMS,SOURCES,SPECS,SRPMS} "$WORK/stage"

echo "[forclip-build] instalando dependencias y compilando en Podman..."
podman run --rm --name "$CTR" \
  --security-opt=no-new-privileges \
  --memory=4g --pids-limit=1024 --cpus=2 \
  -e NAME="$NAME" -e VERSION="$VERSION" \
  -v "$ROOT:/src:ro,Z" \
  -v "$WORK:/work:rw,Z" \
  "$IMAGE" /bin/bash -euxo pipefail -c '
    dnf -y --setopt=install_weak_deps=False --setopt=max_parallel_downloads=6 install \
      gcc pkgconf-pkg-config gtk4-devel libadwaita-devel gdk-pixbuf2-devel \
      glib2-devel at-spi2-core-devel rpm-build tar gzip findutils patch \
      coreutils util-linux

    rm -rf "/work/stage/$NAME-$VERSION"
    mkdir -p "/work/stage/$NAME-$VERSION/native"
    cp -a /src/LICENSE /src/README.md /src/COMMERCIAL-LICENSING.md \
      /src/COMMERCIAL-LICENSING.es.md "/work/stage/$NAME-$VERSION/"
    cp -a /src/native/README.md "/work/stage/$NAME-$VERSION/native/"
    cp -a /src/native/data /src/native/packaging /src/native/shell \
      /src/native/src /src/native/tests "/work/stage/$NAME-$VERSION/native/"

    tar -C /work/stage -czf "/work/rpmbuild/SOURCES/$NAME-$VERSION.tar.gz" "$NAME-$VERSION"
    cp -a /src/native/packaging/forclip.spec /work/rpmbuild/SPECS/forclip.spec
    rpmbuild --define "_topdir /work/rpmbuild" -ba /work/rpmbuild/SPECS/forclip.spec

    mkdir -p /work/bin
    CFLAGS="-std=gnu11 -O2 -g -Wall -Wextra -Wformat=2 -Werror=format-security -D_FORTIFY_SOURCE=3 -fstack-protector-strong -fstack-clash-protection -fcf-protection=full -fPIE"
    LDFLAGS="-pie -Wl,-z,relro -Wl,-z,now -Wl,-z,noexecstack -Wl,--as-needed"
    gcc $CFLAGS -I/src/native/src -o /work/bin/forclip \
      /src/native/src/main.c /src/native/src/secure.c /src/native/src/util.c \
      /src/native/src/history.c /src/native/src/settings.c /src/native/src/tray.c \
      /src/native/src/autocomplete.c \
      $(pkg-config --cflags --libs gtk4 libadwaita-1 gdk-pixbuf-2.0 glib-2.0 gio-unix-2.0 atspi-2) \
      $LDFLAGS
    gcc $CFLAGS -I/src/native/src -o /work/bin/test-core \
      /src/native/tests/test-core.c /src/native/src/secure.c /src/native/src/util.c \
      /src/native/src/history.c /src/native/src/settings.c \
      $(pkg-config --cflags --libs glib-2.0) $LDFLAGS
    /work/bin/test-core
  '

RPM_SRC="$(find "$WORK/rpmbuild/RPMS" -type f -name "$NAME-$VERSION-$RELEASE.*.rpm" | head -n1)"
if [[ -z "$RPM_SRC" || ! -f "$RPM_SRC" ]]; then
  echo "[forclip-build] ERROR: no se generó el RPM esperado" >&2
  exit 1
fi
TARBALL="$WORK/rpmbuild/SOURCES/$NAME-$VERSION.tar.gz"

mkdir -p "$ROOT/dist" "$ROOT/native/build"
cp -f "$RPM_SRC" "$ROOT/dist/"
cp -f "$TARBALL" "$ROOT/native/build/"
cp -f "$WORK/bin/forclip" "$ROOT/native/build/forclip"
cp -f "$WORK/bin/test-core" "$ROOT/native/build/test-core"
chmod 0755 "$ROOT/native/build/forclip" "$ROOT/native/build/test-core"

(
  cd "$ROOT/dist"
  shopt -s nullglob
  files=(forclip-*.rpm)
  if [[ -f RPM-GPG-KEY-forclip ]]; then
    files+=(RPM-GPG-KEY-forclip)
  fi
  sha256sum "${files[@]}" > SHA256SUMS
  sha256sum -c SHA256SUMS
)

RPM_DEST="$ROOT/dist/$(basename "$RPM_SRC")"
echo "[forclip-build] RPM: $RPM_DEST"
rpm -qp --qf '[%{NAME}-%{VERSION}-%{RELEASE}.%{ARCH}\n]' "$RPM_DEST"
rpm -qpl "$RPM_DEST"
echo "[forclip-build] tarball: $ROOT/native/build/$NAME-$VERSION.tar.gz ($(tar tzf "$ROOT/native/build/$NAME-$VERSION.tar.gz" | wc -l) entradas)"
echo "[forclip-build] COMPLETADO"
