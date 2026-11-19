#!/usr/bin/env python3

import argparse
import os
import struct
import sys
import zlib

IMAGE_HDR_SIZE = 0x200
IMAGE_MAGIC_APP = 0xDEADC0DE
IMAGE_HDR_VERSION = 0x0100
IMAGE_TYPE_APP = 2

OFFSET_MAGIC = 0x00
OFFSET_HDR_VERSION = 0x04
OFFSET_IMAGE_TYPE = 0x06
OFFSET_VECTOR_ADDR = 0x10
OFFSET_DATA_SIZE = 0x14

RAM_RANGES = (
    (0x20000000, 0x20020000),  # SRAM1 + SRAM2
    (0x10000000, 0x10010000),  # CCM RAM
)
VTOR_ALIGN = 0x200
FLASH_WORD = 4


class MergeError(Exception):
    pass


def in_ram(addr: int) -> bool:
    # Initial SP may point to the first address after the RAM region.
    return any(start < addr <= end for start, end in RAM_RANGES)


def read_file(path: str) -> bytes:
    with open(path, "rb") as f:
        return f.read()


def check_bootloader(bl: bytes, flash_base: int, bl_size: int) -> None:
    if len(bl) < 8:
        raise MergeError("bootloader.bin is too small to hold a vector table")
    if len(bl) > bl_size:
        raise MergeError(
            f"bootloader too large: {len(bl)} > 0x{bl_size:X} bytes"
        )

    sp, reset = struct.unpack_from("<II", bl, 0)
    if not in_ram(sp):
        raise MergeError(f"bootloader initial SP 0x{sp:08X} is outside RAM")
    if (reset & 1) == 0:
        raise MergeError(f"bootloader reset vector 0x{reset:08X} has no Thumb bit")
    if not (flash_base <= (reset & ~1) < flash_base + len(bl)):
        raise MergeError(
            f"bootloader reset vector 0x{reset:08X} is outside bootloader image"
        )


def check_app(app: bytes, app_addr: int, flash_end: int) -> None:
    if len(app) < IMAGE_HDR_SIZE + 8:
        raise MergeError("app.bin is smaller than header + minimal vector table")

    (magic,) = struct.unpack_from("<I", app, OFFSET_MAGIC)
    (version,) = struct.unpack_from("<H", app, OFFSET_HDR_VERSION)
    image_type = app[OFFSET_IMAGE_TYPE]
    (vector_addr,) = struct.unpack_from("<I", app, OFFSET_VECTOR_ADDR)
    (data_size,) = struct.unpack_from("<I", app, OFFSET_DATA_SIZE)

    if magic != IMAGE_MAGIC_APP:
        raise MergeError(
            f"app header magic is 0x{magic:08X}, expected 0x{IMAGE_MAGIC_APP:08X} "
            "(was app.bin file placed at the header offset?)"
        )
    if version != IMAGE_HDR_VERSION:
        raise MergeError(f"app header version is 0x{version:04X}")
    if image_type != IMAGE_TYPE_APP:
        raise MergeError(f"app image_type is {image_type}, expected {IMAGE_TYPE_APP}")

    expected_vector = app_addr + IMAGE_HDR_SIZE
    if expected_vector % VTOR_ALIGN != 0:
        raise MergeError(f"vector address 0x{expected_vector:08X} is not 0x{VTOR_ALIGN:X}-aligned")
    if vector_addr != expected_vector:
        raise MergeError(
            f"header vector_addr is 0x{vector_addr:08X}, expected 0x{expected_vector:08X} "
            "(header not patched? use app.bin, not app_raw.bin)"
        )
    if data_size != len(app) - IMAGE_HDR_SIZE:
        raise MergeError(
            f"header data_size is {data_size}, actual {len(app) - IMAGE_HDR_SIZE} "
            "(header not patched or file was modified)"
        )
    if data_size % FLASH_WORD != 0:
        raise MergeError(f"data_size {data_size} is not a multiple of {FLASH_WORD}")

    app_end = expected_vector + data_size
    if app_end > flash_end:
        raise MergeError(
            f"app does not fit: end 0x{app_end:08X} > flash end 0x{flash_end:08X}"
        )

    sp, reset = struct.unpack_from("<II", app, IMAGE_HDR_SIZE)
    if not in_ram(sp):
        raise MergeError(f"app initial SP 0x{sp:08X} is outside RAM")
    if (reset & 1) == 0:
        raise MergeError(f"app reset vector 0x{reset:08X} has no Thumb bit")
    if not (expected_vector <= (reset & ~1) < app_end):
        raise MergeError(f"app reset vector 0x{reset:08X} is outside the image")


def merge(bl_path: str, app_path: str, out_path: str,
          flash_base: int, app_addr: int, bl_size: int, flash_end: int) -> None:
    if app_addr < flash_base + bl_size:
        raise MergeError(
            f"app address 0x{app_addr:08X} overlaps bootloader area "
            f"0x{flash_base:08X}..0x{flash_base + bl_size:08X}"
        )
    if app_addr >= flash_end:
        raise MergeError("app address is outside flash")

    bl = read_file(bl_path)
    app = read_file(app_path)

    check_bootloader(bl, flash_base, bl_size)
    check_app(app, app_addr, flash_end)

    app_offset = app_addr - flash_base
    merged = bl + b"\xFF" * (app_offset - len(bl)) + app

    # The header must sit strictly at app_offset.
    if merged[app_offset:app_offset + 4] != struct.pack("<I", IMAGE_MAGIC_APP):
        raise MergeError("internal error: app header is not at the expected offset")
    if len(merged) > flash_end - flash_base:
        raise MergeError("merged image exceeds flash size")

    with open(out_path, "wb") as f:
        f.write(merged)

    print(f"MERGED IMAGE: {out_path}")
    print(f"  bootloader : {len(bl)} bytes @ 0x{flash_base:08X} "
          f"(padding {app_offset - len(bl)} to 0x{app_addr:08X})")
    print(f"  app        : {len(app)} bytes @ 0x{app_addr:08X} "
          f"(header 0x{IMAGE_HDR_SIZE:X} + data {len(app) - IMAGE_HDR_SIZE})")
    print(f"  total      : {len(merged)} bytes, end 0x{flash_base + len(merged):08X}")
    print(f"  crc32      : 0x{zlib.crc32(merged) & 0xFFFFFFFF:08X}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("bootloader", help="bootloader.bin")
    parser.add_argument("app", help="patched app.bin (header included)")
    parser.add_argument("output", help="firmware.bin")
    parser.add_argument("--flash-base", type=lambda x: int(x, 0), default=0x08000000)
    parser.add_argument("--app-addr", type=lambda x: int(x, 0), required=True,
                        help="address of the app image header (FLASH_HDR)")
    parser.add_argument("--bl-size", type=lambda x: int(x, 0), default=0x4000,
                        help="size of the bootloader area")
    parser.add_argument("--flash-end", type=lambda x: int(x, 0), default=0x08100000,
                        help="first address after flash")
    args = parser.parse_args()

    try:
        merge(args.bootloader, args.app, args.output,
              args.flash_base, args.app_addr, args.bl_size, args.flash_end)
    except (MergeError, OSError) as exc:
        if os.path.exists(args.output):
            os.remove(args.output)
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())