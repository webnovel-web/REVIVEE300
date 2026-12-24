#!/usr/bin/env python3
"""Inspect and make guarded, same-size edits to Olympus scrambled OE firmware.

This tool is an offline container editor. It does not establish that modified
instructions are valid, bootable, or recoverable on a camera.
"""

from __future__ import annotations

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


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, json.JSONDecodeError) as exc:
        sys.exit(f"error: {exc}")
