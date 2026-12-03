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

## Check your work

```sh
pebble build
pebble install --emulator emery
pebble screenshot --no-open --emulator emery shot.png    # and look at it
```
