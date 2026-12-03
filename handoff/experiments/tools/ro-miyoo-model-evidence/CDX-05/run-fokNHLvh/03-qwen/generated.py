def _read_nul_terminated_lower(data: bytes, offset: int, max_len: int) -> str:
    end = data.find(b"\x00", offset)
    if end == -1 or (end - offset) >= max_len:
        raise ValueError(f"NUL terminator missing or string too long at offset {offset}")
    raw = data[offset:end]
    for byte in raw:
        c = chr(byte)
        if not ('a' <= c <= 'z' or '0' <= c <= '9' or c == '_'):
            raise ValueError(f"Invalid character {c!r} at offset {offset}")
    if not raw:
        raise ValueError("Empty sprite name")
    return raw.decode("ascii")
