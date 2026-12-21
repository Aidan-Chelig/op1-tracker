# Tracker for the original OP-1

Native Opus 2 sequencer for firmware #246, core 2.31 or later. Playback and the 0.3.1 frame renderer have been confirmed on an original OP-1.

If the grid is missing, report whether you see four coloured bars (the base document) or a completely black screen, along with your Opus core version.

## Play from Tape

On the Tracker page, tap **T4** to open help. Turn **Orange** to select ALWAYS, ON HOLD or TOGGLE in the top right. Tap **T4** again to return, then switch to Tape. Use the musical keys to control the pattern independently of tape recording. Choose a mode separately for Synth and Drum.

- **ALWAYS** (default): loop continuously and play the keyboard normally.
- **ON HOLD**: hold a key to loop from row 00. Overlap keys to change pitch without restarting. Release the newest key to return to the previous one, or release all keys to stop.
- **TOGGLE**: tap a key to start from row 00. Tap another key to change pitch in time, or tap the current key again to stop.

In ON HOLD and TOGGLE, use the lower physical C for the written synth pitches, D for +2 semitones and the upper C for +12. The trigger interval follows physical keys, independent of the octave buttons. New notes and arpeggio steps use the interval. Drum pads keep their assignments. Changing modes exits WRITE and resets playback.

## Edit a pattern

Synth and Drum each start with a separate copy of the demo. **Session only:** restarting reloads the demo. Each pattern has four columns on the current instrument and defaults to 64 sixteenth-note rows (hex 00 to 3F). Orange marks playback, blue marks the cursor, and red means keyboard entry is armed. A green bar shows velocity and a plus marks an arpeggio.

Hold Shift and turn blue to set the loop length for the current instrument. Read LEN in decimal above the overview: 16 is one bar of 4/4 (rows 00 to 0F), 32 is two bars. Playback, navigation and note entry wrap at the new length. During playback the current row finishes first. Shortening hides later rows without erasing them. Extend the loop to recover them.

| Control | Action | With Shift |
| --- | --- | --- |
| T1 | Four-column grid | Toggle playhead follow |
| T2 | Cell detail for one column | Insert OFF to cut a held note in that column |
| T3 | Toggle keyboard entry (WRITE) on this page | Cycle modes if the firmware passes Shift + T3 through |
| T4 | Open or close help. Turn Orange here to choose ALWAYS / ON HOLD / TOGGLE | |
| Blue | Move one row per notch, wrapping at either end | Set loop length, 1 to 64 rows |
| Green | Move one column or detail field per notch | Select column in detail |
| White | Edit pitch or selected field | Octave, 8 velocity units or 6 gate ticks |
| Orange | Set keyboard entry step, 0 to 16 rows. STEP appears below the overview unless set to the default of 1. | |
| Lift / Drop | Cut / paste one cell. Press Drop again to paste another copy. | |
| Split | Tap to clear. Hold and turn blue or green to erase each cell you leave. | Undo last change, repeat to redo |

Try row 04 in a free column. Press T3, play four notes, then press T3 again. Listen on the next pass. For chords set step to 0 and turn green between notes. White edits in either mode and creates C4 (drum P01) in an empty cell. Moving or editing anchors the cursor and exits follow. Use the usual tape transport and octave keys.

In T2 select NOTE, velocity (1 to 127), gate (1 to 255 ticks, 24 per row) or arpeggio offsets X and Y (hex 0 to F). Try X=4 and Y=7 with gate 24. Set both to zero to disable the effect. Drum pads span P01 to P24. Arpeggio steps beyond that range are silent.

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

## Screen preview

Run `nix develop -c env TRACKER_RENDER=1 make test` and open `build/grid.ppm`, `build/cell.ppm`, `build/help.ppm` and `build/drum.ppm`. These are host renders of the device callbacks with simulated controls and clock.
## Plan review and SDK decision

Use a native `.opmod`. In the [pinned Opus API](https://github.com/LizardMan245/opus/blob/281b8bd4c651c672ce72d4d7a1fbfd37998c7153/plugin-kit/docs/api.md#sequencers), registration provides a player for synth or drum, a custom screen, page input and MIDI start. The selection occupies Finger's slot per mode. Opus saves selection, not pattern contents. The [op1r Euclid implementation](https://github.com/pcppcp/op1r-src/blob/44b84fc7ba410a9ab317e2e3ebf1c295769ed106/synth_sdk/seq/euclid.c#L566-L598) is useful for player layout. A bridge dependency would add another compatibility check without solving a missing API here.

Prioritize these checks before building out the release checklist:

1. Prove clock and note ownership on hardware. At 96 ticks per beat, use 24 ticks per sixteenth. The OS position wraps after 48 ticks, so count callbacks locally. Check restart, stop, switching instruments mid-gate and tape recording. VoiceCtl releases the first matching pitch (SDK `op1fw.h:546-560`). Suppress duplicate tracker pitches while held. Manually played unisons and mode changes need separate tests: the firmware routes by current instrument. Four columns do not imply four available voices or independent patches.
2. Check readability, shift combinations and keyboard release on hardware. The renderer uses logical y=2..146. The key handler publishes one aligned word per cell. Each player reads its four cells at the start of a row, so edits to a playing row take effect next pass.
3. Measure before setting project limits. One dense pattern costs 1024 bytes with arpeggios. The tick path uses fixed storage and bounded scans. Measure worst-case timing with chords and effects on the device. Budget undo and arrangements separately. Save versioned patterns from the main thread.

## Build the plugin

Run `nix build -o build/package` for `build/package/tracker.opmod`. On the first build allow time to compile Blackfin GCC 13.3.0 and binutils 2.38. The host shell and tests do not need the cross compiler.

For local iteration, enter `nix develop .#device` and run:

    python3 "$SDK/plugin_tool.py" doctor
    make example
    make probe

Inspect the SDK reports for `build/bitcrush.opmod` (the SDK example) and `build/tracker.opmod`. Keep the matching `build/tracker.build` directory to decode crash logs.

## Install or upgrade

Back up tape and sounds first. Keep the previous plugin on your computer for rollback. Test at low volume with recording off.

1. Press Shift + COM, then T3. Copy `tracker.opmod` into `mods/`, replacing the old copy. Eject and restart. On core 2.53 with developer mode enabled, wait for automatic restart instead.
2. Press Synth + Drum + Tape + Mixer together, then T2. Turn blue to Tracker and check for `loaded`.
3. Select a polyphonic synth with short attack and release. Press Shift + Sequencer, choose `tracker` and enable it. Open the sequencer page and look for TRACKER and the four columns.
4. Listen for C major, D F A D F A, then E and G, a bar apart. Try the edits above and check that the orange playhead follows the music.
5. Stop and check for stuck notes. Test drums separately. If the page is blank, check the core version and boot log.

To remove, delete `tracker.opmod` from `mods/` in disk mode, eject and restart. If startup fails, hold Stop while powering on to skip plugins. Save any crash log from `logs/` before retrying.
