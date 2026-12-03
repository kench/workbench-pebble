# AGENTS.md

A Pebble watchapp in C (SDK 4.x) that starts and stops Helios streams through Workbench on the
phone. The design and the owner's decisions are in the Notion pages "Workbench Mobile app"; the
messages are in `PROTOCOL.md`.

## Rules

- The watch never talks to Helios or the network itself, and no secret crosses AppMessage.
- `package.json` numbers the message keys explicitly, because Workbench (Android) hard-codes the
  same numbers. Never renumber a key; add new ones at the end, and update `PROTOCOL.md` and
  workbench-android in step.
- The repository is public: no secrets, tokens or personal data.
- Conventional Commits for commits and PR titles, squash merges, branch first.
- Use `layer_get_bounds()` rather than screen sizes, so every target platform lays out.

## Layout

```
src/c/streams.c   the list and the messages (PROTOCOL.md), no UI: unit tested
src/c/main.c      the windows and menu around it: covered by the emulator smoke test
tests/            unit tests, and tests/fake/pebble.h, a stand-in for the SDK's header
tools/            fake-workbench.py (Workbench's part, for the emulator), smoke-test.sh
```

Keep logic in `streams.c` (or another UI-free file with tests) and `main.c` thin.

## Check your work

```sh
make coverage                  # unit tests, at least 90% of streams.c's lines
pebble build
tools/smoke-test.sh            # the app in the emery emulator against the fake Workbench
pebble screenshot --no-open --emulator emery shot.png    # for UI changes, and look at it
```
