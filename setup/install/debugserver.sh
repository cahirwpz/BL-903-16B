#!/bin/bash
# Install T-Head DebugServer 5.16.7 (2023-01-09), the GDB server for CK-Link
# probes, into .venv/debugserver. It is closed source, so it is opt-in:
#
#   make -s -f setup/Makefile debugserver
#
# Keep this version: its bundled CK-Link Lite firmware (2.36) is the one that
# docs/probe.md puts on a Blue Pill. A newer server may try to upgrade it.
# T-Head publishes no hash; sha256 is from our own download on 2026-12-27.

url=https://occ-oss-prod.oss-cn-hangzhou.aliyuncs.com/resource//1673423345494/T-Head-DebugServer-linux-x86_64-V5.16.7-20230109.sh.tar.gz
sha256=6d74304484970bc4997f378a86f1c32351a99895d3a530b193dba608e06a240d

if [ "$(uname -m)" != x86_64 ]; then
  echo "setup: debugserver requires Linux x86_64 (found $(uname -m))."
  exit 1
fi

# shellcheck source=setup/lib.sh
. setup/lib.sh
logged debugserver "installing T-Head DebugServer"
src=setup/build/src/debugserver
dest=.venv/debugserver
fresh "$dest" "$src"
fetch "$url" "$src/debugserver.tar.gz" "$sha256"
tar -xzf "$src/debugserver.tar.gz" -C "$src"

# The vendor's installer wants sudo and edits the system's library settings.
# Unpack its payload instead, which starts at line 282 (its LNUM).
tail -n +282 "$src"/T-Head-DebugServer-*.sh |
  tar -xz -C "$dest" --strip-components=1

# List the libraries without running the program.
libs=$(LD_LIBRARY_PATH=$dest /lib64/ld-linux-x86-64.so.2 --list \
  "$dest/DebugServerConsole.elf")
if grep 'not found' <<<"$libs"; then
  echo "setup: DebugServer needs the libraries above."
  exit 1
fi

rm -rf "$src"

# Written last: setup/Makefile's target.
cat <<'EOF' >"$dest/csky-debugserver"
#!/bin/sh
dir=$(dirname -- "$(readlink -f -- "$0")")
cd -- "$dir" || exit 1
export LD_LIBRARY_PATH="${dir}${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"
exec ./DebugServerConsole.elf "$@"
EOF
chmod +x "$dest/csky-debugserver"
