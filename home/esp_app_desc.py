#!/bin/python3
import struct

APP_DESC_OFFSET = 0x20
APP_DESC_MAGIC  = 0xABCD5432

def fw_version_from_image(path):
    with open(path, "rb") as f:
        f.seek(APP_DESC_OFFSET)
        d = f.read(256)
    if len(d) < 256:
        raise ValueError("image te kort voor app_desc")
    magic, = struct.unpack_from("<I", d, 0)
    if magic != APP_DESC_MAGIC:
        raise ValueError("geen ESP-app-image (magic mist)")
    version  = d[16:48].split(b"\0")[0].decode(errors="replace").strip()
    project  = d[48:80].split(b"\0")[0].decode(errors="replace").strip()
    build    = d[80:96].split(b"\0")[0].decode(errors="replace").strip() + " " + \
               d[96:112].split(b"\0")[0].decode(errors="replace").strip()
    return {"version": version, "project": project, "built": build}

if __name__ == '__main__':
    v = fw_version_from_image("fw/update.bin")
    print(f"Fw version: {v['version']} project: {v['project']} Build: {v['built']}")
