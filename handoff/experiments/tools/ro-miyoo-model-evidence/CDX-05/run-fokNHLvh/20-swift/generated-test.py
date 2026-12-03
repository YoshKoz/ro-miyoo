    def test_blocked_spawn_area(self):
        with tempfile.TemporaryDirectory() as tmpdir:
            path = Path(tmpdir) / "prt_fild06.rinfo"
            path.write_bytes(b"RINF" + bytes(16) + struct.pack("<H6H2IHH", 1, 1080, 15, 1, 1, 0, 0, 900000, 450000, 0, 0))
            grid = (3, 3, bytes(9))
            findings = audit.spawn_area_findings(path, grid)
            assert [f["code"] for f in findings] == ["spawn_area_blocked"]
            data = bytearray(path.read_bytes())
            data[4] = 1
            path.write_bytes(bytes(data))
            findings = audit.spawn_area_findings(path, grid)
            assert findings == []
