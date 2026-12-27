#!/bin/bash
# Install the XuanTie C-SKY ELF ABI v2 toolchain (Xuantie-800 Tools V3.10.33,
# GCC 6.3.0, minilibc) into .venv/csky-elfabiv2, along with Debian Bookworm
# libncurses5/libtinfo5 (6.4-4) in .venv/csky-elfabiv2/gdb-lib so
# csky-elfabiv2-gdb works on Ubuntu 24.04+.
# Toolchain release and ncurses5 package hashes match
# https://github.com/Taixin-Semiconductor/XuanTie-CSKY-Toolchains
# (release tag untagged-714ed6e395fc96712ea8).
# tar keeps the archive's mtimes, so touch marks the install as newer than its key.

url=https://github.com/Taixin-Semiconductor/XuanTie-CSKY-Toolchains/releases/download/untagged-714ed6e395fc96712ea8/csky-elfabiv2-tools-x86_64-minilibc-20250328.tar.gz
sha256=ad5c8564ada7fbf77acb952448b03a394d7aafb56c945b2f8698d598076a69f9
tinfo_url=https://deb.debian.org/debian/pool/main/n/ncurses/libtinfo5_6.4-4_amd64.deb
tinfo_sha256=dd347f794e651039e7b4c391f86c674fed7f415b3dca6b0937beb0d470f09c1a
ncurses_url=https://deb.debian.org/debian/pool/main/n/ncurses/libncurses5_6.4-4_amd64.deb
ncurses_sha256=02f4f7f52c4ce2fc4021793a931bfd85f7870554b8e4d56576d73a4ed0bdb390

if [ "$(uname -m)" != x86_64 ]; then
  echo "setup: csky-toolchain requires Linux x86_64 (found $(uname -m))."
  exit 1
fi

# shellcheck source=setup/lib.sh
. setup/lib.sh
logged csky-toolchain "installing XuanTie C-SKY toolchain"
src=setup/build/src/csky-toolchain
fresh .venv/csky-elfabiv2 "$src"
fetch "$url" "$src/csky-elfabiv2-tools.tar.gz" "$sha256"
tar -xzf "$src/csky-elfabiv2-tools.tar.gz" -C .venv/csky-elfabiv2

# Bundle libncurses.so.5 and libtinfo.so.5 for GDB, scoped via a wrapper.
fetch "$tinfo_url" "$src/libtinfo5.deb" "$tinfo_sha256"
fetch "$ncurses_url" "$src/libncurses5.deb" "$ncurses_sha256"
dpkg-deb -x "$src/libtinfo5.deb" "$src/ncurses5"
dpkg-deb -x "$src/libncurses5.deb" "$src/ncurses5"
mkdir -p .venv/csky-elfabiv2/gdb-lib
cp -a "$src"/ncurses5/lib/x86_64-linux-gnu/libtinfo.so.5* \
  "$src"/ncurses5/lib/x86_64-linux-gnu/libncurses.so.5* \
  .venv/csky-elfabiv2/gdb-lib/

mv .venv/csky-elfabiv2/bin/csky-elfabiv2-gdb \
  .venv/csky-elfabiv2/bin/csky-elfabiv2-gdb.real
cat <<'EOF' >.venv/csky-elfabiv2/bin/csky-elfabiv2-gdb
#!/bin/sh
dir=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
export LD_LIBRARY_PATH="${dir}/gdb-lib${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"
exec "${dir}/bin/csky-elfabiv2-gdb.real" "$@"
EOF
chmod +x .venv/csky-elfabiv2/bin/csky-elfabiv2-gdb

rm -rf "$src"
touch .venv/csky-elfabiv2/bin/csky-elfabiv2-gcc
