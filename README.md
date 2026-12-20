# Tracker for the original OP-1

First milestone: a portable C sequencer, terminal event preview and experimental Opus 2 registration probe. Target: firmware #246 with Opus core 2.31 or later. No device validation yet.

## Try the host build

On x86_64 Linux, run `nix flake check` and `nix develop -c make sanitize`. Start the terminal editor with `nix develop -c make preview`. Enter one command per line:

    00 1 60 90 40
    00 2 67 70 12
    01 1 -2 0 0
    view
    play
    quit

Enter row (hex), column (1-4), MIDI note, velocity and gate in ticks. Use -1 to clear or -2 for note off. Zero velocity selects 100, zero gate selects 24 ticks. Expect C4 and G4 at tick 0, G4 off at 12 and C4 off at 24. Playback prints one loop without audio. Edits are in memory only.

## Plan review and SDK decision

Use a native `.opmod`. In the [pinned Opus API](https://github.com/LizardMan245/opus/blob/281b8bd4c651c672ce72d4d7a1fbfd37998c7153/plugin-kit/docs/api.md#sequencers), registration provides a player for synth or drum, a custom screen, page input and MIDI start. The selection occupies Finger's slot per mode. Opus saves selection, not pattern contents. The [op1r Euclid implementation](https://github.com/pcppcp/op1r-src/blob/44b84fc7ba410a9ab317e2e3ebf1c295769ed106/synth_sdk/seq/euclid.c#L566-L598) is useful for player layout. A bridge dependency would add another compatibility check without solving a missing API here.

Prioritize these checks before building out the release checklist:

1. Prove clock and note ownership on hardware. At 96 ticks per beat, use 24 ticks per sixteenth. The OS position wraps after 48 ticks, so count callbacks locally. Check restart, stop, switching instruments mid-gate and tape recording. VoiceCtl releases the first matching pitch (SDK `op1fw.h:546-560`). Suppress duplicate tracker pitches while held. Manually played unisons and mode changes need separate tests: the firmware routes by current instrument. Four columns do not imply four available voices or independent patches.
2. Add a 320 x 160 editor after the probe. Keep content within y=2..146. Use page-local encoder detents. Leave octave arrows to the OS and verify Record and FN conflicts before binding them. Keep displayed edits separate from the tick thread with a bounded handoff.
3. Measure before setting project limits. One dense pattern costs 768 bytes before effects. The tick path uses fixed storage and bounded scans. Measure worst-case timing with chords and effects on the device. Budget undo and arrangements separately. Save versioned patterns from the main thread. Defer sample engines, live recording and parameter effects until single-instrument playback is reliable.

## Device build milestone

The flake pins the SDK and host tools. The Linux Blackfin cross compiler is a separate prerequisite (SDK baseline GCC 13.3.0 and binutils 2.38). Set `OP1_BFIN_TOOLCHAIN` to its prefix containing `bin/`, enter `nix develop`, then run:

    python3 "$SDK/plugin_tool.py" doctor
    make example
    make probe

Inspect the SDK reports before testing. The probe uses a fixed C major chord followed by D, E and G one bar apart, repeated every four bars. It uses absolute MIDI pitches, disables USB echo for generated notes and leaves the default Finger screen and controls in place. It does not read desktop edits. Host tests mock the firmware calls, not Blackfin binary layout, scheduling, routing or audio. First validate the SDK example and back up the device before any plugin tests.
