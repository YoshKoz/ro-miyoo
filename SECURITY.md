# Security policy

RO Miyoo is an offline single-player program. It has no network service, no account system and no database. The
realistic attack surface is the files it reads: a converted map, sprite, save file or pack on the SD card.

## Supported versions

Only the current `main` is supported. Fixes land on `main`; there are no maintained release branches.

## Reporting a vulnerability

Do not open a public issue for a memory-safety bug, a malformed-file crash, or a path traversal in the asset or save
loader. Use GitHub's private vulnerability reporting on this repository (Security → Advisories → Report a
vulnerability), or contact the owner directly.

Include the build identity, the file that triggers the problem (or its size and a redacted hex dump), and the
smallest reproduction you have. A crash from a truncated or hostile file counts: the loaders must reject bad input
instead of reading past it.

## What is not a vulnerability

- Running with `data.grf` or converted Gravity assets: those files are the user's own.
- A crash caused by a full `/config` partition or an out-of-memory device, where the program only receives the
  failure from the OS.
- Anything that requires the attacker to already control the SD card content and the device.
