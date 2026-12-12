# Ambika hardware MIDI

Open **OPTIONS → HARDWARE MIDI** in the Panel. Select **Stock firmware** or **YAM firmware**, choose the input from the Ambika and the output to the Ambika, then click **Connect**. Enable SysEx reception on the Ambika. For knob monitoring, select **controllr** for the Ambika's MIDI output and select the matching channel in Shambika. An omni part sends controller changes on MIDI channel 1.

| Shambika format | Hardware dialog transport | Project reopen |
| --- | --- | --- |
| Standalone | Selected system MIDI input and output | Hardware starts disconnected |
| VST3 | Selected system MIDI input and output | The project restores port identifiers, part and monitor channel. Connect explicitly. |

The dialog uses dedicated system ports. Keep the DAW from echoing the Ambika input to the same output. The dialog does not add a host MIDI output bus. If a saved device is unavailable, select an available port before connecting.

## Edit a stock parameter

1. Select the hardware part and a parameter. Click **Read patch** or **Read part**.
2. Set a value and click **Send value**. Shambika reads the selected object again before sending, edits exactly one byte, then verifies the full object.
3. For a quick reversal, click **Restore original** to recover that parameter's value from the first read of the selected object.

Patch controls cover the stock firmware's oscillators, mixer, filters, envelope and LFO fields, modulation rows and modifiers. Part controls include volume, tuning, play mode, arpeggiator and sequence lengths. The monitor displays stock NRPN parameter changes for the chosen channel without sending MIDI in response. Read again to refresh the full object after a front-panel change.

## Transfer a control value between the editors

Read the patch or part data first. **Copy readback to Shambika** applies the selected hardware value to the same numbered Shambika part. **Send Shambika value** reads the selected control from Shambika and uses the same hardware preflight and verification as **Send value**. Shambika-only values and hardware-only modes are rejected. An incoming knob message updates the monitor. Copy and send remain explicit.

The **Copy patch controls** and **Send Shambika patch controls** actions transfer every compatible control for the selected part. The part-data actions use the same process for the selectable part settings. A grouped transfer requires every shared control value to be representable. Sends preserve the hardware's second filter, reserved bytes and sequence data. Use backup capture and restore to transfer the sequence data itself.

## Back up and restore active hardware

1. Select **Patch**, **Sequence**, **Program**, **Multi** or **Part data**, then click **Capture backup**.
2. Click **Save backup** to save the captured SysEx file.
3. To restore, first select the target part or **Multi** for all six active parts. Click **Load backup**, select a matching file, and review the destination.
4. Click **Send to hardware** to replace active data. The dialog reads back the transferred object or objects and compares all bytes.

## Recall an existing SD card slot

Select **Program** or **Multi**, then click **Recall SD slot**. Choose a bank from A through Z and a slot from 000 through 127. Program recall rereads the active multi and proceeds only when the selected part can receive the Program Change without affecting another part. Multi recall targets all six parts. Enable Program Change reception on the Ambika before using recall. A recall sends Bank Select and Program Change. The controller reports no slot-load acknowledgement, so use a fresh read to see the active settings after recall.

A program includes its patch and part data. A multi includes global settings and the six active patch/part pairs. These transfers address active memory. Use the Ambika's own storage controls to save a slot on its card. Stock SysEx has no transaction identifier or atomic multi-object write. A disconnect during transfer can leave partial changes, so capture the active setup before replacing it. Use a dedicated MIDI input and avoid front-panel dumps during an exchange.

The YAM profile adds its waveforms, hardware notch mode, and cutoff velocity and tracking controls. It translates YAM waveforms for Shambika. Hardware-only filter modes stay available in the hardware dialog. The selected firmware is saved with the project and can be changed while disconnected. Use backups from the same firmware profile. Shambika's YAM file import setting remains independent.

The YAM profile follows the [upstream firmware source](https://github.com/bjoeri/ambika/tree/d110867de7da32a4ddfa905f0cc80106765bc346).
