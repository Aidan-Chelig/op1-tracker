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

## HxCModPlayer integration

The host and plugin use Jean-François Del Nero's [HxCModPlayer](https://github.com/jfdelnero/HxCModPlayer/tree/cb5c9f586b61eacc3b6f038f2129db9fb9a1e08e) (Unlicense). Nix pins the source, marks three unused parameters and exposes the private `worknote` and `workeffect` routines to `core/tracker.c`. Review those interfaces when updating HxC.

Try `00 1 60 90 24 47` followed by `play`. The optional final byte is ProTracker arpeggio 0xy: root, +x, +y semitones, twice per row. At speed six, each effect tick spans four Opus ticks. Expect C E G C E G. A gate can end the sequence early. Sustained notes hold the last pitch after the row.

Each player has four HxC channels. Convert each attack to a MOD note, advance the effect at musical tick boundaries and convert the resulting periods back to MIDI. Pitch changes retrigger the OP-1 voice. Opus supplies the clock and instrument. This version handles 0xy only and does not load MOD files or mix samples.

## Plan review and SDK decision

Use a native `.opmod`. In the [pinned Opus API](https://github.com/LizardMan245/opus/blob/281b8bd4c651c672ce72d4d7a1fbfd37998c7153/plugin-kit/docs/api.md#sequencers), registration provides a player for synth or drum, a custom screen, page input and MIDI start. The selection occupies Finger's slot per mode. Opus saves selection, not pattern contents. The [op1r Euclid implementation](https://github.com/pcppcp/op1r-src/blob/44b84fc7ba410a9ab317e2e3ebf1c295769ed106/synth_sdk/seq/euclid.c#L566-L598) is useful for player layout. A bridge dependency would add another compatibility check without solving a missing API here.

Prioritize these checks before building out the release checklist:

1. Prove clock and note ownership on hardware. At 96 ticks per beat, use 24 ticks per sixteenth. The OS position wraps after 48 ticks, so count callbacks locally. Check restart, stop, switching instruments mid-gate and tape recording. VoiceCtl releases the first matching pitch (SDK `op1fw.h:546-560`). Suppress duplicate tracker pitches while held. Manually played unisons and mode changes need separate tests: the firmware routes by current instrument. Four columns do not imply four available voices or independent patches.
2. Add a 320 x 160 editor after the probe. Keep content within y=2..146. Use page-local encoder detents. Leave octave arrows to the OS and verify Record and FN conflicts before binding them. Keep displayed edits separate from the tick thread with a bounded handoff.
3. Measure before setting project limits. One dense pattern costs 1024 bytes with arpeggios. The tick path uses fixed storage and bounded scans. Measure worst-case timing with chords and effects on the device. Budget undo and arrangements separately. Save versioned patterns from the main thread.

## Build the device probe

Run `nix build -o build/package` for `build/package/tracker.opmod`. On the first build allow time to compile Blackfin GCC 13.3.0 and binutils 2.38. The host shell and tests do not need the cross compiler.

For local iteration, enter `nix develop .#device` and run:

    python3 "$SDK/plugin_tool.py" doctor
    make example
    make probe

Inspect the SDK reports for `build/bitcrush.opmod` (the SDK example) and `build/tracker.opmod`. Keep the matching `build/tracker.build` directory to decode crash logs.

## First hardware test

This is a fixed test pattern, independent of desktop edits. Use an original OP-1 already running Opus 2 on firmware #246 with core 2.31 or later. Back up tape and sounds first. Test at low volume, with recording off.

1. Press Shift + COM, then T3. Copy `tracker.opmod` into `mods/`, eject and restart. On core 2.53 with developer mode enabled, wait for automatic restart instead.
2. Press Synth + Drum + Tape + Mixer together, then T2. Turn blue to Tracker and check for `loaded`.
3. Select a polyphonic synth with short attack and release. Press Shift + Sequencer, choose `tracker` and enable the sequencer. Expect the stock Finger screen, not an editor.
4. Listen for a short C major chord, a rapid D F A D F A arpeggio, then E and G. Each starts a bar apart (two seconds at 120 BPM, eight seconds per loop). The probe uses absolute pitches and suppresses generated USB MIDI echo.
5. Stop the sequencer and check for stuck notes. Report the core version, load status and what you heard. Test drums separately after the synth test.

To remove, delete `tracker.opmod` from `mods/` in disk mode, eject and restart. If startup fails, hold Stop while powering on to skip plugins. Save any crash log from `logs/` before retrying.
