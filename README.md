# Workbench for Pebble

A Pebble watch app that lists your Helios streams and starts or stops them. It's the watch end of
[Workbench](https://github.com/kench/workbench-android): the watch asks, and Workbench on your
phone does the work with its own sign-in, through a board on the same network or the Helios cloud.

- Select starts a stopped stream, or asks before stopping a live one.
- A long press on Select refreshes the list.
- The messages between the watch and Workbench are in [PROTOCOL.md](PROTOCOL.md).

## Build

Needs the Pebble SDK: `uv tool install pebble-tool`, then `pebble sdk install latest`. The
emulator also needs `libsdl2-2.0-0 libglib2.0-0 libpixman-1-0 zlib1g libsndio7.0` on Debian or
Ubuntu.

```sh
pebble build                        # build/workbench-pebble.pbw
pebble install --emulator emery     # try it in the emulator
pebble install --phone <ip>         # or on a watch, through the Pebble app's developer connection
```

It targets emery (Pebble Time 2), basalt, diorite and flint.

## Tests

The app's logic (`src/c/streams.c`: the list, the messages, what Select does) has unit tests that
run on the computer with `gcc`, against a stand-in `pebble.h` (`tests/fake/`). Coverage needs
`uv` for gcovr and must stay at 90% of its lines or more.

```sh
make test         # the unit tests
make coverage     # with coverage
pebble build && tools/smoke-test.sh   # the app in the emery emulator, against the fake Workbench
```

`main.c` (the windows and menu) needs the watch, so the emulator smoke test covers it instead.
CI runs all of these, and the Conventional Commits check, on every pull request.

To try the app in the emulator without Workbench, run `tools/fake-workbench.py` with the Python
that pebble-tool installed: it answers the watch with made-up streams.

```sh
~/.local/share/uv/tools/pebble-tool/bin/python tools/fake-workbench.py
```
