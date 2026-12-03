#!/usr/bin/env bash
# The emulator smoke test: the real app and UI in the emery emulator, against the fake Workbench.
# It checks that the list arrives, that Select on a live stream asks, that confirming sends a stop,
# and that nothing crashed. Run after `pebble build`; CI runs it on every pull request.
set -euo pipefail

platform=${PLATFORM:-emery}
python=${PEBBLE_PYTHON:-$HOME/.local/share/uv/tools/pebble-tool/bin/python}
out=${SMOKE_OUT:-build-smoke}
mkdir -p "$out"

PYTHONUNBUFFERED=1 pebble logs --emulator "$platform" >"$out/logs.txt" 2>&1 &
logs=$!
trap 'kill $logs 2>/dev/null || true' EXIT
# Starting the logs boots the emulator; installing before it's up races it.
sleep "${BOOT_SECONDS:-25}"
pebble install --emulator "$platform"
sleep 3

"$python" tools/fake-workbench.py --platform "$platform" --expect stop --seconds 45 >"$out/fake.txt" 2>&1 &
fake=$!
sleep 5
pebble screenshot --no-open --emulator "$platform" "$out/list.png"
# The first stream is live: Select asks, Select again stops it.
pebble emu-button click select --emulator "$platform"
sleep 2
pebble screenshot --no-open --emulator "$platform" "$out/confirm.png"
pebble emu-button click select --emulator "$platform"

status=0
wait $fake || status=$?
cat "$out/fake.txt"
if grep -qiE "app fault|crashed|hard fault" "$out/logs.txt"; then
  echo "The app crashed:" >&2
  cat "$out/logs.txt" >&2
  status=1
fi
[ $status -eq 0 ] && echo "Smoke test passed." || echo "Smoke test failed." >&2
exit $status
