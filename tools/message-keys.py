#!/usr/bin/env python3
"""Writes package.json's message keys as C definitions, for the unit tests' stand-in pebble.h."""

import json
import sys

keys = json.load(open(sys.argv[1]))["pebble"]["messageKeys"]
print("// Generated from package.json by tools/message-keys.py.")
print("#include <stdint.h>")
for name, number in keys.items():
    print(f"uint32_t MESSAGE_KEY_{name} = {number};")
