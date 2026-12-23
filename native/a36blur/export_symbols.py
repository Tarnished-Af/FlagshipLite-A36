"""Make the hidden functions in these ELF64 object files visible to other libraries."""
import struct
import sys

SHT_SYMTAB = 2
KEEP_HIDDEN = (b"__compilerrt_", b"__aarch64_have_lse_atomics", b"__fe_")

for path in sys.argv[1:]:
    data = bytearray(open(path, "rb").read())
    if data[:6] != b"\x7fELF\x02\x01":
        sys.exit(f"{path}: not a little-endian ELF64 file")
    shoff = struct.unpack_from("<Q", data, 0x28)[0]
    shentsize, shnum = struct.unpack_from("<HH", data, 0x3A)
    headers = [struct.unpack_from("<IIQQQQIIQQ", data, shoff + i * shentsize) for i in range(shnum)]
    for header in headers:
        if header[1] != SHT_SYMTAB:
            continue
        strings = headers[header[6]][4]
        for offset in range(header[4], header[4] + header[5], 24):
            name_offset, info, _, section = struct.unpack_from("<IBBH", data, offset)
            start = strings + name_offset
            name = bytes(data[start:data.index(0, start)])
            if info >> 4 and section and not name.startswith(KEEP_HIDDEN):
                data[offset + 5] &= ~3
    open(path, "wb").write(data)
