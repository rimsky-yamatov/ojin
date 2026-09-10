#!/usr/bin/env python3
import sys, struct
def main():
    out_path = sys.argv[1]
    entries = sys.argv[2:]
    with open(out_path, "wb") as out:
        for entry in entries:
