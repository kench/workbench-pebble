#!/usr/bin/env python3
"""Plays Workbench's part of PROTOCOL.md against the emulator, with made-up streams.

Run it with the Python that pebble-tool installed, which has libpebble2, while the app runs in
the emulator:

    ~/.local/share/uv/tools/pebble-tool/bin/python tools/fake-workbench.py [--status TEXT]

It answers the watch's list requests with three streams and its start and stop requests by
changing the stream's state. With --status it answers every request with that message instead.
With --expect, it exits as soon as the watch sends that command (0), or fails when time runs out
(1): tools/smoke-test.sh uses it.
"""

import argparse
import sys
import json
import threading
import time
import uuid
from pathlib import Path

from libpebble2.communication import PebbleConnection
from libpebble2.communication.transports.websocket import WebsocketTransport
from libpebble2.services.appmessage import AppMessageService, CString, Uint8

APP = uuid.UUID("6737f749-7f2f-467b-8a8b-455d0c01a139")
KEYS = json.loads((Path(__file__).parent.parent / "package.json").read_text())["pebble"]["messageKeys"]
COMMAND_LIST, COMMAND_START, COMMAND_STOP = 1, 2, 3
STOPPED, STARTING, LIVE, TROUBLE = 0, 1, 2, 3

STREAMS = [
    {"device": "d-pocket", "stream": "main", "label": "pocket · main", "state": LIVE, "live": True},
    {"device": "d-pocket", "stream": "backup", "label": "pocket · backup", "state": STOPPED, "live": False},
    {"device": "d-backpack", "stream": "main", "label": "backpack · main", "state": TROUBLE, "live": True},
]


def emulator_url(platform):
    info = json.loads(Path("/tmp/pb-emulator.json").read_text())[platform]
    port = next(iter(info.values()))["pypkjs"]["port"]
    return f"ws://localhost:{port}/"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--platform", default="emery")
    parser.add_argument("--status", help="answer with this STATUS message instead of streams")
    parser.add_argument("--seconds", type=float, default=30, help="how long to keep answering")
    parser.add_argument("--expect", choices=["list", "start", "stop"], help="exit once the watch sends it")
    args = parser.parse_args()

    pebble = PebbleConnection(WebsocketTransport(emulator_url(args.platform)))
    pebble.connect()
    pebble.run_async()
    messages = AppMessageService(pebble)
    lock = threading.Lock()
    expected = threading.Event()
    expect = {"list": COMMAND_LIST, "start": COMMAND_START, "stop": COMMAND_STOP}.get(args.expect)

    def send(values):
        messages.send_message(APP, {KEYS[name]: value for name, value in values.items()})
        time.sleep(0.3)  # one message at a time, as the watch acknowledges each

    def send_list():
        if args.status:
            send({"STATUS": CString(args.status)})
            return
        for index, s in enumerate(STREAMS):
            send({
                "INDEX": Uint8(index),
                "COUNT": Uint8(len(STREAMS)),
                "DEVICE_ID": CString(s["device"]),
                "STREAM_ID": CString(s["stream"]),
                "LABEL": CString(s["label"]),
                "STATE": Uint8(s["state"]),
                "WANTED_LIVE": Uint8(1 if s["live"] else 0),
            })

    def received(transaction_id, app_uuid, data):
        if app_uuid != APP:
            return
        command = data.get(KEYS["COMMAND"])
        print("watch sent", {k: data.get(v) for k, v in KEYS.items() if v in data}, flush=True)
        if command == expect:
            expected.set()
        with lock:
            if command in (COMMAND_START, COMMAND_STOP):
                for s in STREAMS:
                    if s["device"] == data.get(KEYS["DEVICE_ID"]) and s["stream"] == data.get(KEYS["STREAM_ID"]):
                        s["live"] = command == COMMAND_START
                        s["state"] = LIVE if s["live"] else STOPPED
            threading.Thread(target=send_list, daemon=True).start()

    messages.register_handler("appmessage", received)
    send_list()
    if expect is None:
        time.sleep(args.seconds)
        return
    if not expected.wait(args.seconds):
        print(f"the watch didn't send {args.expect} within {args.seconds}s", file=sys.stderr)
        sys.exit(1)


if __name__ == "__main__":
    main()
