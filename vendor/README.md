# Vendored dependencies

Everything here is pinned and checked in so the build needs no network access or
system package manager.

## raylib 6.2

- Source: https://github.com/raysan5/raylib/releases/tag/6.2
- Archive: `raylib-6.2_win64_mingw-w64.zip`
- SHA-256 of archive: `48ba378d100fe7e13fc2c35d708764b855b815596f3b0a31746e37259283961f`
- Contents kept: `include/`, `lib/libraylib.a`, `LICENSE`
- License: zlib (see `vendor/raylib/LICENSE`)

Toolchain target for this copy: Windows x64, MinGW-w64 ABI (w64devkit / GCC).
Other platforms will get their own pinned copy under `vendor/` when supported.

## nob.h

Checked in at the repository root as `nob.h`.

- Source: https://github.com/tsoding/nob.h
- Version: v3.11.0
- Commit: `27d5b12d987cd77efb56852a0df2d9da16c6d84e`
- License: public domain (see header)
