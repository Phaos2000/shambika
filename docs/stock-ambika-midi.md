# Stock Ambika MIDI

Open **OPTIONS → HARDWARE MIDI** in the Shambika Standalone Panel.
Select the MIDI input wired from the Ambika and the MIDI output wired to
the Ambika. On the hardware, enable SysEx reception and choose
**controllr** MIDI output for the NRPN monitor.

## First physical check

1. Connect and select a part. Click **Read patch**. Compare the displayed
   filter resonance and a few other patch values with the Ambika.
2. Change filter 1 resonance by one step in Shambika and click
   **Send resonance**. The tool rereads the active patch, writes the edited
   patch to the selected part, and verifies the entire returned patch before
   it displays **Verified**.
3. Select the part's MIDI channel in the monitor, then turn filter 1
   resonance on the Ambika. Check the **Hardware resonance** readout. If the
   part is in omni mode, its controller output uses MIDI channel 1.
4. Read the active patch again, then click **Restore original**. Verify the
   restored value on the hardware and confirm that Shambika reports
   **Verified** again.

The original resonance is the value from the first successful read after
connecting or selecting a different part. Restore uses the same preflight
and verification as Send. A hardware change detected during preflight
requires a fresh explicit read.

Stock firmware sends one patch response without a transaction identifier
or destination alias. Use a dedicated MIDI input for the Ambika and avoid
starting a front-panel dump during an exchange. The addressed write changes
the active patch. The firmware does not provide atomic compare-and-write
between preflight and the edit.

Select a parameter before sending an edit. Editable stock parameters are both
oscillators' tune and range, mixer noise, and filter 1 cutoff and resonance.
Restore returns the selected parameter to the value from the first read.
The monitor shows incoming NRPN changes for these seven parameters. The
CoreMIDI qualification uses a separate simulated stock peer.
