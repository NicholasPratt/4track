# Ultramaster KR-106 DSP (vendored)

The DSP headers of Ultramaster KR-106, a Juno-6/60/106 emulation, copied from
https://github.com/kayrockscreenprinting/ultramaster_kr106 at commit
bc15caee5843ab238a25d0969e68d57db2b1615f (7 May 2026).

Licence: GNU GPL v3 (see LICENSE); authors in AUTHORS. Hachi Studio uses the voice engine
(KR106_DSP.h) for its Juno-style synth and the BBD chorus (KR106Chorus.h) for the Juno modes
of its Chorus effect.

## Changes in Hachi Studio

- `KR106_DSP.h` / `KR106Voice.h`: voices that have finished their note and whose VCA has
  closed are paused instead of processed (`Voice::IsSilent`). Upstream runs every voice's full
  DCO, VCF and VCA chain at 4x all the time, about half a CPU core per synth even in silence.
