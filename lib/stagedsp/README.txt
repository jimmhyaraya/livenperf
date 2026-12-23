stagedsp
========
High quality building blocks for software synthesizers on small computers: a ladder filter voice, a reverb and an
amplifier with a loudspeaker. C99, single precision, no allocation, no globals; every state belongs to the caller.

Status: in development; names and functions may still change.
Copyright (C) 2026 ARAMAR SpA. Licensed under the Apache License, Version 2.0 (LICENSE).

  sds_ladder_*   voices of three oscillators, a mixer that saturates and a 4-pole ladder, at 8 times the rate
  sds_dec_*      back down to the rate (once for all the voices of a part)
  sds_reverb_*   16 modulated delay lines, mono in, stereo out
  sds_amp_*      three saturating stages at 8 times the rate and a loudspeaker cabinet

Build
-----
As its own object, without -ffast-math:
  cc -O3 -fno-math-errno -ffp-contract=off -c stagedsp.c
Then x86-64 (gcc, clang) and WebAssembly give the same bits (test/bits.sh); AArch64 is checked with CC_A64 and qemu.

Test
----
  sh test/bits.sh       the same bits from every compiler at hand (gcc, clang, zig's wasm32 through node)

Methods
-------
Each is named with its source where stagedsp.c uses it. Nothing is copied from another project.
Cost on the target board: not measured yet.
