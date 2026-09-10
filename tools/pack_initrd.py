#!/usr/bin/env python3
import sys, struct
def main():
    out_path = sys.argv[1]
    entries = sys.argv[2:]
    with open(out_path, "wb") as out:
        for entry in entries:
            name, path = entry.split("=", 1)
            with open(path, "rb") as f:
                data = f.read()
            name_b = name.encode("ascii")
            out.write(struct.pack("<B", len(name_b)))
            out.write(name_b)
            out.write(struct.pack("<I", len(data)))
            out.write(data)
            print(f"  packed {name} ({len(data)} bytes)")
        out.write(struct.pack("<B", 0))
    print(f"initrd written to {out_path}")
if __name__ == "__main__":
    main()
