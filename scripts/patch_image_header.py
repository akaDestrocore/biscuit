#!/usr/bin/env python3

import argparse
import struct
import sys

IMAGE_HDR_SIZE = 0x200
IMAGE_MAGIC_APP = 0xDEADC0DE
IMAGE_MAGIC_UPDATER = 0xC0FFEE00
IMAGE_HDR_VERSION = 0x0100

OFFSET_MAGIC = 0x00
OFFSET_HDR_VERSION = 0x04
OFFSET_VECTOR_ADDR = 0x10
OFFSET_DATA_SIZE = 0x14

RAM_START = 0x20000000
RAM_END = 0x20020000
VTOR_ALIGN = 0x200


def fail(msg: str) -> None:
    print(f"ERROR: {msg}", file=sys.stderr)
    sys.exit(1)


def patch(input_file: str, output_file: str, base_addr: int, flash_end: int) -> None:
    with open(input_file, "rb") as f:
        raw = f.read()

    if len(raw) < IMAGE_HDR_SIZE + 8:
        fail("binary is smaller than header + minimal vector table")

    header = bytearray(raw[:IMAGE_HDR_SIZE])
    data = bytearray(raw[IMAGE_HDR_SIZE:])

    (magic,) = struct.unpack_from("<I", header, OFFSET_MAGIC)
    (version,) = struct.unpack_from("<H", header, OFFSET_HDR_VERSION)

    if magic not in (IMAGE_MAGIC_APP, IMAGE_MAGIC_UPDATER):
        fail(f"bad magic: 0x{magic:08X}")
    if version != IMAGE_HDR_VERSION:
        fail(f"bad header version: 0x{version:04X}")

    vector_addr = base_addr + IMAGE_HDR_SIZE
    if vector_addr % VTOR_ALIGN != 0:
        fail(f"vector_addr 0x{vector_addr:08X} is not 0x{VTOR_ALIGN:X}-aligned")

    pad = (-len(data)) % 4
    if pad:
        data += b"\xFF" * pad
    size = len(data)

    if vector_addr + size > flash_end:
        fail(f"image does not fit: end 0x{vector_addr + size:08X} > flash end 0x{flash_end:08X}")

    sp, reset = struct.unpack_from("<II", data, 0)
    if not (RAM_START < sp <= RAM_END):
        fail(f"initial SP 0x{sp:08X} is outside RAM")
    if (reset & 1) == 0:
        fail(f"reset vector 0x{reset:08X} has no Thumb bit")
    if not (vector_addr <= (reset & ~1) < vector_addr + size):
        fail(f"reset vector 0x{reset:08X} is outside the image")

    struct.pack_into("<I", header, OFFSET_VECTOR_ADDR, vector_addr)
    struct.pack_into("<I", header, OFFSET_DATA_SIZE, size)

    with open(output_file, "wb") as f:
        f.write(header)
        f.write(data)

    print(f"Patched: {output_file}")
    print(f"  type        : {'APP' if magic == IMAGE_MAGIC_APP else 'UPDATER'}")
    print(f"  base        : 0x{base_addr:08X}")
    print(f"  vector_addr : 0x{vector_addr:08X}")
    print(f"  data_size   : {size} (padding {pad})")
    print(f"  initial SP  : 0x{sp:08X}")
    print(f"  reset       : 0x{reset:08X}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input")
    parser.add_argument("output")
    parser.add_argument("--base-addr", type=lambda x: int(x, 0), required=True,
                        help="flash header start address (FLASH_HDR)")
    parser.add_argument("--flash-end", type=lambda x: int(x, 0), default=0x08100000,
                        help="first address after flash")
    args = parser.parse_args()
    patch(args.input, args.output, args.base_addr, args.flash_end)


if __name__ == "__main__":
    main()