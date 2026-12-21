"""Review kit intake. Only known entries are read. No archive paths become destinations."""
import argparse
import io
import json
import os
import tempfile
from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile

SOURCE = "7d47454b4b801616927f81e095983aa30dc2be15cb081aeedad596f1b09b8af9"
ZONE = "Synetica/Enlink Zone aka IAQ/"
IAQ = "Synetica/Enlink IAQ aka IAQ+/"
OAQ = "Synetica/Enlink OAQ aka OAQ/"
MS = "Multisensor/MS Firmware 2026 Forward/FW_MS_0.16.6_US"
# Family, operator-facing variant, exact member under Firmware_Production, size, ZIP CRC32.
IMAGES = [
    (0, "ENL-ZN-LVC  /  GSS", ZONE+"ENL-ZN-LVC with GSS/fw-zn-lvc_915H_release-7.17.hex", 425335, 0x29f7fe47),
    (0, "ENL-ZN-LVCM  /  GSS", ZONE+"ENL-ZN-LVCM with GSS/fw-zn-lvcm_915H_release-7.17.hex", 442030, 0x9b6d6023),
    (1, "ENL-IAQ-C  /  GSS + Sensirion", IAQ+"ENL-IAQ-C with GSS and Sensirion/fw-aq-vcp+_915H_release-7.17.hex", 441114, 0x75736d60),
    (1, "ENL-IAQ-C  /  Sunrise + Sensirion", IAQ+"ENL-IAQ-C with Sunrise and Sensirion/fw-aq-vcp+_915H_SRX_release-7.17.hex", 443695, 0xabd19f9b),
    (2, "ENL-OAQ  /  Basic", OAQ+"ENL-OAQ Basic/fw-aq-vdp+_915H_release-7.17.hex", 442525, 0x2d12045e),
    (2, "ENL-OAQ-C  /  GSS", OAQ+"ENL-OAQ-C with GSS/fw-aq-vcdp+_915H_release-7.17.hex", 478750, 0x87259aed),
    (2, "ENL-OAQ-C  /  Sunrise", OAQ+"ENL-OAQ-C with Sunrise/fw-aq-vcdp+_915H_SRX_release-7.17.hex", 481405, 0xe7b2e542),
    (3, "Multisensor  /  US", MS+"/0.16.6/US/lorasensor-0.16.6-Release-LD_USA.elf", 2173532, 0x279aa035),
]
PHOTOS = [
    (ZONE+"Synetica Zone.jpg", "zone.jpg", 22257, 0xaad30880),
    (IAQ+"Synetica IAQ.jpg", "iaq.jpg", 27223, 0x891d6591),
    (OAQ+"Synetica OAQ.jpg", "oaq.jpg", 39757, 0x1b0b4c25),
    ("Synetica/GSS Sensor Identify.png", "gss.png", 981140, 0x468c24da),
    ("Synetica/Sunrise Sensor Identify.png", "sunrise.png", 505471, 0xefa3dbdd),
]

def entries():
    for family, label, member, size, crc in IMAGES:
        yield member, ("multisensor/" if family == 3 else "synetica/")+member.split("/")[-1], size, crc
    for member, name, size, crc in PHOTOS:
        yield member, "photos/"+name, size, crc

def header():
    lines = ["static const KitFile kit_files[] = {"]
    for _, name, size, crc in entries():
        lines.append(f'    {{"firmware/{name}", {size}, 0x{crc:08x}u}},')
    lines += ["};", "static const Variant variants[] = {"]
    for family, label, *_ in IMAGES:
        lines.append(f'    {{{family}, "{label}"}},')
    return "\n".join(lines+["};", ""])

def check_hex(data):
    eof = payload = False
    for line in data.splitlines():
        if eof or not line.startswith(b":"):
            raise ValueError("Unexpected Intel HEX line")
        record = bytes.fromhex(line[1:].decode("ascii"))
        if len(record)<5 or len(record)!=record[0]+5 or sum(record)%256:
            raise ValueError("Invalid Intel HEX length or checksum")
        count, kind = record[0], record[3]
        if kind == 0:
            payload |= count > 0
        elif kind in (1,4,5) and count == {1:0,4:2,5:4}[kind] and record[1:3]==b"\0\0":
            eof = kind == 1
        else:
            raise ValueError("Unexpected Intel HEX record")
    if not (eof and payload):
        raise ValueError("Incomplete Intel HEX")

def read_kit(source):
    digest = sha256()
    with source.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024*1024), b""):
            digest.update(chunk)
        if digest.hexdigest()!=SOURCE:
            raise ValueError("Unreviewed archive. Check the release and mapping before updating the pin.")
        with ZipFile(stream) as z:
            payload = {}
            manifest = {"source_sha256": SOURCE, "status":"engineering review only", "files":[]}
            for member, dest, size, crc in entries():
                info = z.getinfo("Firmware_Production/"+member)
                if info.file_size != size or info.CRC != crc or dest in payload:
                    raise ValueError(f"Catalog mismatch for {member}")
                data = z.read(info)
                if dest.endswith(".hex"):
                    check_hex(data)
                if dest.endswith(".elf"):
                    if data[:7]!=b"\x7fELF\x01\x01\x01" or data[16:20]!=b"\x02\x00\x28\x00":
                        raise ValueError("Expected a little-endian ARM ELF32 executable")
                    with ZipFile(io.BytesIO(z.read("Firmware_Production/"+MS+".zip"))) as nested:
                        if data != nested.read("0.16.6/US/lorasensor.elf"):
                            raise ValueError("Multisensor copies disagree")
                payload[dest] = data
                manifest["files"].append(dict(member=member, path=dest, bytes=size, sha256=sha256(data).hexdigest()))
    payload["review.json"] = (json.dumps(manifest, indent=2)+"\n").encode()
    return payload

def review(source, root, verify):
    payload = read_kit(source)
    folder = root/"firmware"
    if verify or folder.exists():
        actual = {p.relative_to(folder).as_posix() for p in folder.rglob("*") if p.is_file()}
        if actual!=set(payload) or any((folder/p).read_bytes()!=b for p,b in payload.items()):
            raise ValueError("Kit differs from reviewed files. Use a fresh staging directory.")
    else:
        root.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=root) as temp:
            staged = Path(temp)/"firmware"
            for name, data in payload.items():
                out = staged/name
                out.parent.mkdir(parents=True, exist_ok=True)
                out.write_bytes(data)
            staged.rename(folder)
    print(f"Matched {len(IMAGES)} firmware images and {len(PHOTOS)} photos in {folder}")

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--header", action="store_true")
    mode.add_argument("--import-zip", type=Path)
    mode.add_argument("--verify", type=Path)
    parser.add_argument("--kit", type=Path, default=os.getenv("POLYGON_DIST","dist"))
    args = parser.parse_args()
    if args.header:
        print(header(), end="")
    else:
        review(args.verify or args.import_zip, args.kit, bool(args.verify))
