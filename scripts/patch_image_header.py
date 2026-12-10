#!/usr/bin/env python3

import argparse
import struct
import sys

IMAGE_HDR_SIZE = 0x200

IMAGE_MAGIC_APP = 0xDEADC0DE
IMAGE_MAGIC_UPDATER = 0xC0FFEE00

IMAGE_HDR_VERSION = 0x0100

OFFSET_DATA_SIZE = 0x14
OFFSET_VECTOR_ADDR = 0x10

def patch(input_file: str, output_file: str, base_addr: int) -> None:
    with open(input_file, "rb") as f:
        raw = f.read()

    if len(raw) < IMAGE_HDR_SIZE + 8:
        print("ERROR: binary is smaller than header + minimal vector table", file=sys.stderr)
        sys.exit(1)

    header = bytearray(raw[:IMAGE_HDR_SIZE])
    data = bytearray(raw[IMAGE_HDR_SIZE:])

    (magic,) = struct.unpack_from("<I", header, 0x00)
    (version,) = struct.unpack_from("<H", header, 0x04)

    if magic not in (IMAGE_MAGIC_APP, IMAGE_MAGIC_UPDATER):
        raise RuntimeError(f"Bad magic: 0x{magic:08X}")
    if version != IMAGE_HDR_VERSION:
        raise RuntimeError(f"Bad header version: 0x{version:04X}")

    size = len(data)
    vector_addr = base_addr + IMAGE_HDR_SIZE

    struct.pack_into("<I", header, OFFSET_VECTOR_ADDR, vector_addr)
    struct.pack_into("<I", header, OFFSET_DATA_SIZE, size)

    with open(output_file, "wb") as f:
        f.write(header)
        f.write(data)

    print(f"Patched: {output_file}")
    print(f"  type        : {'APP' if magic == IMAGE_MAGIC_APP else 'UPDATER'}")
    print(f"  base        : 0x{base_addr:08X}")
    print(f"  vector_addr : 0x{vector_addr:08X}")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("input")
    parser.add_argument("output")
    parser.add_argument("--base-addr", type=lambda x: int(x, 0), required=True, 
                        help="flash header start address (FLASH_HDR)")
    args = parser.parse_args()
    
    patch(args.input, args.output, args.base_addr)


if __name__ == "__main__":
    main()