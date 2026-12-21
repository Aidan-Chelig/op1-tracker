# Tracker for the original OP-1

Tracker is a four-column sequencer for [Opus](https://github.com/LizardMan245/opus). Write synth chords or drum patterns, set the velocity and duration of each note, and add ProTracker-style arpeggios. Each instrument has its own loop of up to 64 sixteenth notes.

![Tracker grid with a chord on row 00 and an arpeggio on row 03](grid.png)

**Requirements:** Original OP-1, firmware #246, Opus core 2.31 or later.

**Tracker 0.6.0** adds automatic session restore and eight pattern slots each for Synth and Drum. Press **T4** to open the [pattern bank](#save-and-load-patterns).

## Install or update

Start with `tracker.opmod` ([build from source](#build-from-source)). Back up your tape and sounds first. If upgrading, keep a copy of the previous plugin.

1. Press **Shift + COM**, then **T3** to enter disk mode. Copy `tracker.opmod` into `mods/`, replacing any older copy. Eject the OP-1 and restart it. With developer mode enabled on core 2.53, wait for the automatic restart.
2. Press **Synth + Drum + Tape + Mixer** together, then **T2**. Turn Blue to Tracker and check for `loaded`.
3. Select a polyphonic synth and start at low volume. Press **Shift + Sequencer**, choose `tracker` in the Finger slot and enable it. The first time you open Tracker, you'll hear the demo.

To uninstall, delete `mods/tracker.opmod` in disk mode, eject and restart. If startup fails, hold **Stop** while powering on to skip plugins. Check `logs/` for a crash report.

## Write a pattern

1. Press **T1** for the grid. Hold **Shift** and turn **Blue** until `LEN` reads `16` for one bar of 4/4. Row numbers are hexadecimal (`00` to `0F` for one bar), but `LEN` is decimal. Shortening a loop hides later rows without erasing them.
2. Turn **Blue** to an empty row and **Green** to a column. Press **T3** to enter WRITE. Play four notes, then press **T3** again. Listen on the next pass.
3. For a chord, turn **Orange** to set `STEP` to `0` and press **T3** to re-enter WRITE. Play a note, turn **Green** to the next column and play another. Press **T3** to finish and set `STEP` back to `1`.
4. For an arpeggio, select a synth note and press **T2**. Use **Green** to select a field and **White** to edit it. Set `GATE` to `24`, `X` to `4` and `Y` to `7`. On C, you'll hear C E G C E G in one row. Set both offsets to `0` to turn it off.

Orange marks the playhead, blue marks the cursor and red means WRITE is active. Green bars show velocity. A `+` marks an arpeggio. All four columns play the current instrument.

## Save and load patterns

Synth and Drum each have a **working copy** and **eight slots**. After two seconds without edits, Tracker saves the working copies to internal flash as the file system becomes available. On startup, you get the last saved notes, effects, loop length, entry step and playback mode. All 64 rows are saved, even those outside the loop.

Press **T4** to open BANK. Select a slot with **Blue**. Check for `EMPTY` or `IN USE` before saving.

| In BANK | Action |
| --- | --- |
| T1 twice | Save the working copy to the selected slot, replacing its contents. |
| T2 twice | Replace the working copy with the selected pattern and rewind to row `00`. |
| T3 | Save the working copy now, independently of the numbered slots. |
| T4 | Cancel a pending confirmation and return to the editor. |
| Orange | Change playback mode. |

Save to a slot before loading another pattern if you want to keep both. After loading, you can edit freely and save a variation to a different slot. Autosave only updates the working copy.

An orange dot beside BANK means edits are pending. **Wait for `WORKING COPY SAVED` before switching off.** If BANK turns red, check the error on T4 and retry with T3 after resolving it. `RECOVERED` means one of the two copies failed validation or could not be read. Tracker uses the newest valid copy. Flash persistence has been tested on a simulated file system and needs verification on the OP-1.

## Play from Tape

On the Tracker page, tap **T4** to open BANK. Turn **Orange** to select a mode in the top right. Tap **T4** again, then switch to Tape. Choose a mode separately for Synth and Drum. Changing modes exits WRITE and resets playback.

| Mode | Keyboard behaviour |
| --- | --- |
| **ALWAYS** (default) | The pattern loops continuously. Play the keyboard normally. |
| **ON HOLD** | Hold a key to loop from row `00`. Release all keys to stop. Overlap keys to change pitch without restarting. Release the newest key to return to the previous pitch. |
| **TOGGLE** | Tap a key to start from row `00`. Tap another key to transpose in time. Tap the current key again to stop. |

In **ON HOLD** and **TOGGLE**, play the lower physical C for the written synth pitches, D for +2 semitones or the upper C for +12. The interval applies to new notes and arpeggio steps, independently of the octave buttons. Drum pads keep their assignments.

Keyboard triggering from Tape has been tested with simulated player callbacks and still needs confirmation on hardware.

## Controls

| Control | Action | With Shift |
| --- | --- | --- |
| T1 | Show grid | Toggle playhead follow |
| T2 | Edit a cell | Insert OFF to cut a held note in this column |
| T3 | Toggle WRITE | |
| T4 | Open or close the pattern bank | |
| Blue | Move between rows | Set loop length (1–64 rows) |
| Green | Select a column or cell field | Select a column in cell view |
| White | Edit pitch or the selected field | Adjust by an octave, 8 velocity units or 6 ticks |
| Orange | Set entry step (0–16 rows). In BANK, select playback mode. | |
| Lift / Drop | Cut / paste a cell. Press Drop again for another copy. | |
| Split | Tap to clear a cell. Hold and turn Blue or Green to erase cells as you leave them. | Undo the last edit. Repeat to redo. |

In cell view, set `NOTE` to a synth pitch or drum pad (`P01`–`P24`), `VEL` to 1–127 and `GATE` to 1–255 ticks (24 ticks per row). `X` and `Y` are hexadecimal semitone offsets (`0`–`F`). Drum arpeggio steps outside the pad range are silent.

## Build from source

On x86-64 Linux with Nix flakes enabled, run these commands from the repository root:

```sh
mkdir -p build
nix build -o build/package
```

Copy `build/package/tracker.opmod` to the OP-1. The first build may take a while to compile the Blackfin toolchain.

For local device builds, run `nix develop .#device -c make probe`. This produces `build/tracker.opmod`. Keep the matching `build/tracker.build` directory to decode crash logs.

## Host development

Run the tests, sanitizers and screen previews without the Blackfin toolchain:

```sh
nix flake check
nix develop -c make sanitize
nix develop -c env TRACKER_RENDER=1 make test
```

Open `build/grid.ppm`, `build/cell.ppm`, `build/bank.ppm` and `build/drum.ppm` to inspect the simulated device screens.

Run `nix develop -c make preview` for a terminal editor. Enter a hexadecimal row, column (1–4), MIDI note, velocity, gate in ticks and an optional hexadecimal arpeggio byte. Use `-1` for an empty cell or `-2` for note off. Try:

```text
00 1 60 90 24 47
view
play
quit
```

`play` prints one loop of note events without audio. The example plays a C major arpeggio.

Tracker uses the [Opus sequencer API](https://github.com/LizardMan245/opus/blob/281b8bd4c651c672ce72d4d7a1fbfd37998c7153/plugin-kit/docs/api.md#sequencers) for timing and playback. The `0xy` arpeggio effect uses Jean-François Del Nero's [HxCModPlayer](https://github.com/jfdelnero/HxCModPlayer/tree/cb5c9f586b61eacc3b6f038f2129db9fb9a1e08e) (Unlicense). Tracker converts effect pitches back to MIDI notes for the OP-1 synth or drum engine.
