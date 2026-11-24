from __future__ import annotations

import argparse
import hashlib
import json
import subprocess
import tempfile
from pathlib import Path


FRAME_SIZE = 0x8000


def xorshift_bytes(length: int, seed: int) -> bytes:
    state = seed
    result = bytearray(length)
    for index in range(length):
        state ^= (state << 13) & 0xFFFFFFFF
        state ^= state >> 17
        state ^= (state << 5) & 0xFFFFFFFF
        state &= 0xFFFFFFFF
        result[index] = state & 0xFF
    return bytes(result)


def structured_bytes(length: int) -> bytes:
    motif = bytes(((index * 29 + (index >> 3) * 7) & 0xFF) for index in range(257))
    result = bytearray(length)
    for index in range(length):
        phase = (index // 4096) % 4
        if phase == 0:
            result[index] = motif[index % len(motif)]
        elif phase == 1:
            result[index] = 0
        elif phase == 2:
            result[index] = 0xFF
        else:
            result[index] = motif[(index // 3) % len(motif)]
    return bytes(result)


def e8_bytes(length: int) -> bytes:
    result = bytearray()
    record = 0
    while len(result) < length:
        target = (0x12345678 + record * 0x10101) & 0xFFFFFFFF
        result.extend((0xE8, *target.to_bytes(4, "little"), 0x90, record & 0xFF))
        record += 1
    return bytes(result[:length])


def long_distance_bytes(length: int) -> bytes:
    # A high-entropy 192 KiB dictionary repeated verbatim forces useful
    # matches to reach farther back than 128 KiB while still wrapping the
    # 512 KiB decoder window several times.
    dictionary = xorshift_bytes(0x30000, 0x13579BDF)
    repeats = (length + len(dictionary) - 1) // len(dictionary)
    return (dictionary * repeats)[:length]


CASES = {
    "deterministic-random": lambda: xorshift_bytes(0x120025, 0xC0DEC0DE),
    "repeated-pattern": lambda: structured_bytes(0x140043),
    "long-distance-repeat": lambda: long_distance_bytes(0x160081),
    "dense-e8": lambda: e8_bytes(0x13001D),
}


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def inspect_frames(encoded: bytes) -> list[dict[str, int]]:
    frames: list[dict[str, int]] = []
    offset = 0
    while True:
        if offset + 2 > len(encoded):
            raise ValueError("truncated XMem frame header")
        first = int.from_bytes(encoded[offset : offset + 2], "big")
        if first == 0:
            if encoded[offset : offset + 5] != b"\0" * 5:
                raise ValueError("invalid XMem terminator")
            offset += 5
            break
        if encoded[offset] == 0xFF:
            if offset + 5 > len(encoded):
                raise ValueError("truncated extended XMem frame header")
            output_size = int.from_bytes(encoded[offset + 1 : offset + 3], "big")
            input_size = int.from_bytes(encoded[offset + 3 : offset + 5], "big")
            header_size = 5
        else:
            output_size = FRAME_SIZE
            input_size = first
            header_size = 2
        frames.append(
            {
                "index": len(frames),
                "input_size": input_size,
                "output_size": output_size,
            }
        )
        offset += header_size + input_size
    if offset != len(encoded):
        raise ValueError("bytes remain after XMem terminator")
    return frames


def main() -> int:
    parser = argparse.ArgumentParser(description="Regenerate Microsoft XMem LZX round-trip fixtures")
    parser.add_argument(
        "--encoder",
        type=Path,
        required=True,
        help="path to xcompress32_encode_cli.exe",
    )
    parser.add_argument("--output", type=Path, default=Path(__file__).resolve().parent)
    args = parser.parse_args()

    encoder_path = args.encoder.resolve()
    output_dir = args.output.resolve()
    output_dir.mkdir(parents=True, exist_ok=True)
    if not encoder_path.is_file():
        raise FileNotFoundError(f"XMem encoder not found: {encoder_path}")

    report: dict[str, object] = {
        "encoder": encoder_path.name,
        "encoder_sha256": sha256(encoder_path.read_bytes()),
        "parameters": {"window_size": "0x00080000", "partition_size": "0x00080000"},
        "cases": [],
    }
    # Keep temporary raw inputs under the output directory; they are removed
    # after the encoder has consumed them.
    with tempfile.TemporaryDirectory(prefix="oat-xmem-roundtrip-", dir=output_dir) as temp_name:
        temp_dir = Path(temp_name)
        for name, generate in CASES.items():
            raw = generate()
            raw_path = temp_dir / f"{name}.raw"
            encoded_path = output_dir / f"{name}.xmem"
            raw_path.write_bytes(raw)
            completed = subprocess.run(
                [
                    str(encoder_path),
                    str(raw_path),
                    str(encoded_path),
                    "--window",
                    "0x80000",
                    "--partition",
                    "0x80000",
                ],
                check=True,
                capture_output=True,
                text=True,
            )
            encoder_result = json.loads(completed.stdout)
            encoded = encoded_path.read_bytes()
            frames = inspect_frames(encoded)
            report["cases"].append(
                {
                    "name": name,
                    "raw_size": len(raw),
                    "raw_sha256": sha256(raw),
                    "encoded_size": len(encoded),
                    "encoded_sha256": sha256(encoded),
                    "frame_count": len(frames),
                    "decoded_size_from_frames": sum(frame["output_size"] for frame in frames),
                    "encoder_status": encoder_result["status"],
                }
            )

    (output_dir / "manifest.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
