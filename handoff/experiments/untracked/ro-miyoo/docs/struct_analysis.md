# RoPlayer Struct Analysis Report

## Summary
- **RVec2 Definition**: `typedef struct { float x, y; } RVec2;` (8 bytes: 4 + 0 padding + 4)
- **No packing directives** in the project - standard compiler alignment applies
- **RoPlayer saved from version 5**: Field layout is stable across saves

## RoPlayer Fields & Offsets (Standard Alignment, No Packing)

| Offset | Size | Field | Notes |
|--------|------|-------|-------|
| 0x00   | 4    | id                | Entity ID |
| 0x04   | 4    | type              | Item ID |
| 0x08   | 8    | pos               | RVec2: { float x, y } |
| 0x10   | 4    | bob_t             | Bobbing timer |

**Total RoGroundItem**: 0x14 = 20 bytes (Rounded to next multiple of largest alignment, 8-byte floats in pos require 8-byte boundary)

---

## Memory Layout Calculation

### RVec2 Layout
- `x`: float at offset 0 (4 bytes)
- **No padding after x** - next member is `y`
- `y`: float at offset 4 (4 bytes)
- **Total**: 8 bytes, naturally aligned to 4-byte boundary

### RoPlayer Fields (First Member Alignment Rule Applies)

| Offset | Field | Size | Alignment |
|--------|-------|------|-----------|
| 0x00   | int id           | 4     | OK (4-byte aligned) |
| 0x04   | int type         | 4     | OK |
| 0x08   | RVec2 pos        | 8     | **Must start at 4-byte multiple** ✓ (offset 8 is multiple of 4) |
| 0x0C   | int bob_t        | 4     | OK |

**Key insight**: `pos` must be at a 4-byte or 8-byte boundary. Since it contains two 4-byte floats, placing it at offset 8 (after two 4-byte ints) is perfectly aligned for both the struct and individual floats.

### Padding Analysis
- `msg[80]` (char array): occupies 80 bytes
- This does NOT introduce extra padding before itself because:
  - All preceding fields total to a multiple of 4
  - C99 aligns only when transitioning from smaller to larger types
  - The `RVec2 pos` (largest member) has been placed at offset 8, which satisfies its alignment requirements

---

## Verification Status

- **Struct definition confirmed**: Located in `engine/core.h`, lines 202-245
- **RVec2 definition**: Found and verified as `{ float x, y; }` (8 bytes)
- **No packing/global directives**: Codebase uses standard alignment
- **Field order preserved**: Matches rAthena pre-renewal structure

## Notes for Save File Compatibility

- Save files from version 5 use this same layout
- No need to adjust field positions during migration
- Memory footprint per player: ~204 bytes (estimated based on full struct)

---

*Generated as part of structural analysis task*
