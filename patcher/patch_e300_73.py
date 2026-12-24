#!/usr/bin/env python3
# Olympus E-300 1.5 Custom Firmware Patcher (DV2D73-A, 1st Release Package)
# Zero external dependencies (Python 3 stdlib only). Contains NO OEM bytes.
from __future__ import annotations
import argparse
import base64
import hashlib
import json
import sys
import zlib
from pathlib import Path

STOCK_SHA256 = "4ec107f7cc9bbeb04cb378e879627eb65efd7aadb3e0bb38d3d564ae6333dde4"
EXPECT_ALL_LANGS_SHA256 = "c0b9f38ca4f268bfb1bbb77ef910b5367572d4e6d30a819e3c39d07928004f3f"
EXPECT_STOCK_LANGS_SHA256 = "dcaa207953f5e41e0b92883758896230c55cc52e19cc6c93aefd30c958bfe2ea"
PATCH_BLOB_ZLIB_B64 = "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"

# --- Embedded Olympus OE Firmware Container Codec (stdlib only) ---
#!/usr/bin/env python3
"""Inspect and make guarded, same-size edits to Olympus scrambled OE firmware.

This tool is an offline container editor. It does not establish that modified
instructions are valid, bootable, or recoverable on a camera.
"""


import argparse
import hashlib
import json
import re
import struct
import sys
from dataclasses import dataclass
from pathlib import Path


HEADER_SIZE = 32
TRAILER_SIZE = 32
DECODE_ORDER = (1, 3, 0, 2, 6, 4, 7, 5, 11, 10, 9, 8, 13, 14, 12, 15)
INVERT = bytes(value ^ 0xFF for value in range(256))
STRING_RE = re.compile(rb"[\x20-\x7e]{6,}")


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def checksum32(data: bytes) -> int:
    if len(data) % 4:
        raise ValueError("checksum input length must be a multiple of four")
    return sum(struct.unpack(f"<{len(data) // 4}I", data)) & 0xFFFFFFFF


def decode_payload(data: bytes) -> bytes:
    if len(data) % 16:
        raise ValueError("encoded payload length must be a multiple of sixteen")
    output = bytearray(len(data))
    for output_index, input_index in enumerate(DECODE_ORDER):
        output[output_index::16] = data[input_index::16].translate(INVERT)
    return bytes(output)


def encode_payload(data: bytes) -> bytes:
    if len(data) % 16:
        raise ValueError("decoded payload length must be a multiple of sixteen")
    output = bytearray(len(data))
    for input_index, output_index in enumerate(DECODE_ORDER):
        output[output_index::16] = data[input_index::16].translate(INVERT)
    return bytes(output)


@dataclass(frozen=True)
class Component:
    index: int
    offset: int
    header: bytes
    decoded_payload: bytes
    trailer: bytes

    @property
    def address(self) -> int:
        return struct.unpack_from("<I", self.header, 8)[0]

    @property
    def payload_size(self) -> int:
        return len(self.decoded_payload)

    @property
    def build(self) -> int:
        return struct.unpack_from("<H", self.header, 16)[0]

    @property
    def kind(self) -> int:
        return struct.unpack_from("<H", self.header, 20)[0]

    @property
    def file_name(self) -> str:
        return f"component-{self.index:02d}-kind-{self.kind:04x}-address-{self.address:08x}.decoded.bin"

    def metadata(self) -> dict:
        return {
            "index": self.index,
            "container_offset": f"0x{self.offset:x}",
            "payload_size": self.payload_size,
            "model_bytes": self.header[2:4].hex(),
            "container_address": f"0x{self.address:08x}",
            "container_address_plus_header": f"0x{self.address + HEADER_SIZE:08x}",
            "internal_build": self.build,
            "component_kind": f"0x{self.kind:04x}",
            "decoded_sha256": sha256(self.decoded_payload),
            "header_hex": self.header.hex(),
            "trailer_hex": self.trailer.hex(),
        }


def parse_components(image: bytes) -> list[Component]:
    if not image:
        raise ValueError("empty firmware image")
    components: list[Component] = []
    offset = 0
    model_bytes: bytes | None = None
    while offset < len(image):
        if len(image) - offset < HEADER_SIZE + TRAILER_SIZE:
            raise ValueError(f"truncated component header/trailer at 0x{offset:x}")
        header = image[offset:offset + HEADER_SIZE]
        if header[:2] != b"OE":
            raise ValueError(f"unsupported signature at 0x{offset:x}: {header[:2]!r}")
        if header[28:32] != b"\0\0\0\0":
            raise ValueError(f"unexpected reserved header bytes at 0x{offset + 28:x}")
        if struct.unpack_from("<I", header, 20)[0] == 0:
            raise ValueError(f"unsupported unscrambled component at 0x{offset:x}")
        current_model = header[2:4]
        if model_bytes is None:
            model_bytes = current_model
        elif current_model != model_bytes:
            raise ValueError(f"mixed model IDs at 0x{offset:x}")

        payload_size = struct.unpack_from("<I", header, 12)[0]
        if payload_size == 0 or payload_size % 16:
            raise ValueError(f"invalid payload length {payload_size} at 0x{offset:x}")
        end = offset + HEADER_SIZE + payload_size + TRAILER_SIZE
        if end > len(image):
            raise ValueError(f"component payload exceeds image at 0x{offset:x}")
        encoded = image[offset + HEADER_SIZE:end - TRAILER_SIZE]
        trailer = image[end - TRAILER_SIZE:end]
        if header[:28] != trailer[:28]:
            raise ValueError(f"header/trailer metadata mismatch at 0x{offset:x}")

        decoded = decode_payload(encoded)
        if (checksum32(header) + checksum32(decoded) + checksum32(trailer)) & 0xFFFFFFFF:
            raise ValueError(f"additive checksum mismatch at 0x{offset:x}")
        components.append(Component(len(components), offset, header, decoded, trailer))
        offset = end
    return components


def assemble(components: list[Component]) -> bytes:
    image = b"".join(component.header + encode_payload(component.decoded_payload) + component.trailer
                    for component in components)
    # Parsing the assembled bytes verifies block boundaries and checksums.
    parsed = parse_components(image)
    if len(parsed) != len(components):
        raise ValueError("component count changed while assembling image")
    return image


def replace_payload(component: Component, payload: bytes) -> Component:
    if len(payload) != len(component.decoded_payload) or len(payload) % 16:
        raise ValueError("replacement payload must keep its original aligned size")
    trailer = bytearray(component.trailer)
    trailer[28:32] = b"\0\0\0\0"
    checksum = (-(checksum32(component.header) + checksum32(payload) + checksum32(trailer))) & 0xFFFFFFFF
    struct.pack_into("<I", trailer, 28, checksum)
    return Component(component.index, component.offset, component.header, payload, bytes(trailer))


def string_leads(components: list[Component]) -> list[dict]:
    found = []
    for component in components:
        for match in STRING_RE.finditer(component.decoded_payload):
            found.append({
                "component": component.index,
                "payload_offset": f"0x{match.start():x}",
                "container_address_candidate": f"0x{component.address + HEADER_SIZE + match.start():08x}",
                "text": match.group().decode("ascii"),
            })
    return found


def inspect(args: argparse.Namespace) -> None:
    source = args.image.resolve(strict=True)
    raw = source.read_bytes()
    if args.expect_sha256 and sha256(raw) != args.expect_sha256.lower():
        raise ValueError("source SHA-256 does not match --expect-sha256")
    components = parse_components(raw)
    rebuilt = assemble(components)
    if rebuilt != raw:
        raise ValueError("decode/encode round trip differs from the input image")
    report = {
        "source": str(source),
        "source_size": len(raw),
        "source_sha256": sha256(raw),
        "roundtrip_identical": True,
        "scope": "container integrity only; CPU mapping, execution, and camera update are not verified",
        "components": [component.metadata() for component in components],
    }
    print(json.dumps(report, ensure_ascii=False, indent=2))
    if args.out:
        output = args.out.resolve()
        if output == source.parent or output == source:
            raise ValueError("output must be a separate directory")
        output.mkdir(parents=True, exist_ok=False)
        (output / "manifest.json").write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        for component in components:
            (output / component.file_name).write_bytes(component.decoded_payload)
        with (output / "strings.jsonl").open("w", encoding="utf-8", newline="\n") as handle:
            for lead in string_leads(components):
                handle.write(json.dumps(lead, ensure_ascii=False) + "\n")


def apply_patch_file(args: argparse.Namespace) -> None:
    source = args.image.resolve(strict=True)
    output = args.out.resolve()
    if source == output or source.parent == output.parent and source.name.casefold() == output.name.casefold():
        raise ValueError("candidate output must not overwrite the source firmware")
    raw = source.read_bytes()
    source_hash = sha256(raw)
    patch_doc = json.loads(args.patch.read_text(encoding="utf-8"))
    expected_hash = patch_doc.get("source_sha256")
    if not isinstance(expected_hash, str) or source_hash != expected_hash.lower():
        raise ValueError("patch source_sha256 must exactly match this firmware")
    if patch_doc.get("format") != "e300-firmware-patch" or patch_doc.get("schema_version") != 1:
        raise ValueError("unsupported patch file format/schema")
    components = parse_components(raw)
    index = patch_doc.get("component")
    if not isinstance(index, int) or index < 0 or index >= len(components):
        raise ValueError("patch component index is out of range")
    payload = bytearray(components[index].decoded_payload)
    edits = patch_doc.get("edits")
    if not isinstance(edits, list) or not edits:
        raise ValueError("patch must contain at least one guarded edit")
    touched: set[int] = set()
    for edit in edits:
        if not isinstance(edit, dict):
            raise ValueError("each edit must be an object")
        offset = edit.get("offset")
        try:
            offset = int(offset, 0) if isinstance(offset, str) else int(offset)
            expected = bytes.fromhex(edit["expected"])
            replacement = bytes.fromhex(edit["replacement"])
        except (KeyError, TypeError, ValueError) as exc:
            raise ValueError(f"invalid patch edit: {exc}") from exc
        if not expected or len(expected) != len(replacement):
            raise ValueError("expected and replacement must be non-empty and equal length")
        if offset < 0 or offset + len(expected) > len(payload):
            raise ValueError("edit lies outside decoded component")
        # This zero run is property 0x0134's 3072 x 4-byte payload,
        # not free executable space. See CAVE-OWNERSHIP-AUDIT.md.
        if (source_hash == "4ec107f7cc9bbeb04cb378e879627eb65efd7aadb3e0bb38d3d564ae6333dde4"
                and index == 0 and offset < 0x13CAA8
                and offset + len(expected) > 0x139AA8):
            raise ValueError("edit overlaps E-300 property 0x0134 data; retired probe cave is not free space")
        locations = set(range(offset, offset + len(expected)))
        if touched.intersection(locations):
            raise ValueError("patch edits overlap")
        if payload[offset:offset + len(expected)] != expected:
            raise ValueError(f"expected bytes do not match at payload offset 0x{offset:x}")
        payload[offset:offset + len(replacement)] = replacement
        touched.update(locations)

    components[index] = replace_payload(components[index], bytes(payload))
    candidate = assemble(components)
    reparsed = parse_components(candidate)
    if reparsed[index].decoded_payload != bytes(payload):
        raise ValueError("candidate re-decode differs from patched payload")
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(candidate)
    print(json.dumps({
        "source": str(source),
        "source_sha256": source_hash,
        "candidate": str(output),
        "candidate_sha256": sha256(candidate),
        "component": index,
        "edits": len(edits),
        "container_checksums_valid": True,
        "scope": "does not verify instructions, checksums beyond container, bootability, or recovery",
    }, ensure_ascii=False, indent=2))


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    inspect_parser = commands.add_parser("inspect", help="decode, identify, and export an OE image")
    inspect_parser.add_argument("image", type=Path)
    inspect_parser.add_argument("--out", type=Path, help="new output directory for decoded components")
    inspect_parser.add_argument("--expect-sha256", help="require an exact source SHA-256")
    inspect_parser.set_defaults(func=inspect)
    patch_parser = commands.add_parser("patch", help="apply guarded same-size edits and write a separate candidate")
    patch_parser.add_argument("image", type=Path)
    patch_parser.add_argument("patch", type=Path)
    patch_parser.add_argument("--out", type=Path, required=True)
    patch_parser.set_defaults(func=apply_patch_file)
    args = parser.parse_args()
    args.func(args)


# --- End Embedded OE Codec ---

def main() -> int:
    ap = argparse.ArgumentParser(description="Patch stock Olympus E-300 v1.5 E0129999.BIN to DV2D73-A host.")
    ap.add_argument("stock_bin", type=Path, help="Path to stock E-300 v1.5 E0129999.BIN")
    ap.add_argument("out_dir", nargs="?", type=Path, default=Path("."), help="Output directory (creates DCOLYMP/E0129999.BIN)")
    ap.add_argument("--stock-langs", action="store_true", help="Keep stock region language filter (disable 9-language unlock)")
    args = ap.parse_args()

    if not args.stock_bin.is_file():
        print(f"[ERROR] File not found: {args.stock_bin}", file=sys.stderr)
        return 1

    raw = args.stock_bin.read_bytes()
    got_sha = hashlib.sha256(raw).hexdigest()
    if got_sha != STOCK_SHA256:
        print("[ERROR] Input file is NOT stock Olympus E-300 v1.5 E0129999.BIN.", file=sys.stderr)
        print(f"  Expected SHA-256: {STOCK_SHA256}", file=sys.stderr)
        print(f"  Actual   SHA-256: {got_sha}", file=sys.stderr)
        return 2

    comps = parse_components(raw)
    if len(comps) != 1:
        print(f"[ERROR] Unexpected component count: {len(comps)}", file=sys.stderr)
        return 3
    comp = comps[0]
    payload = bytearray(comp.decoded_payload)

    patch_data = json.loads(zlib.decompress(base64.b64decode(PATCH_BLOB_ZLIB_B64)).decode("utf-8"))
    for off, bs_b64 in patch_data["core"]:
        bs = base64.b64decode(bs_b64)
        payload[off:off + len(bs)] = bs
    if not args.stock_langs:
        for off, bs_b64 in patch_data["lang"]:
            bs = base64.b64decode(bs_b64)
            payload[off:off + len(bs)] = bs

    patched = assemble([replace_payload(comp, bytes(payload))])
    out_sha = hashlib.sha256(patched).hexdigest()
    expect_sha = EXPECT_STOCK_LANGS_SHA256 if args.stock_langs else EXPECT_ALL_LANGS_SHA256
    if out_sha != expect_sha:
        print(f"[ERROR] Output SHA-256 mismatch: {out_sha} != {expect_sha}", file=sys.stderr)
        return 4

    out_bin = args.out_dir / "DCOLYMP" / "E0129999.BIN"
    out_bin.parent.mkdir(parents=True, exist_ok=True)
    out_bin.write_bytes(patched)
    mode_str = "stock region languages" if args.stock_langs else "9 languages unlocked (incl. KOR)"
    print(f"[OK] Patched E-300 v1.5 -> DV2D73-A ({mode_str})")
    print(f"     Output : {out_bin.resolve()}")
    print(f"     SHA-256: {out_sha}")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
