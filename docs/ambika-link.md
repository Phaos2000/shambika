# AMBIKA LINK: edit a real Ambika from Shambika

Shambika can drive a real Ambika through a MIDI interface. The plug-in opens the MIDI port itself, so it works the same in every host and format.

## Set up

1. Connect the interface's MIDI OUT to the Ambika's MIDI IN. For FOLLOW and GET, also connect the Ambika's MIDI OUT to the interface's MIDI IN.
2. On the Ambika's SYSTEM page, let MIDI IN receive SysEx and NRPN, and set MIDI OUT to **ctrl**.
3. In your host, turn the interface's ports off. On Windows without Windows MIDI Services, a port can only be open in one program at a time.
4. In Shambika, open OPTIONS > LINK, choose MIDI OUT and MIDI IN, and set LINK to ON.
5. Press SEND ALL PARTS (the plug-in's sounds go to the Ambika) or GET ALL PARTS (the Ambika's sounds come into the plug-in), so both start in step.

## What it does

- Knob moves, host automation and preset loads in the plug-in reach the Ambika. Single edits go as NRPN messages on the part's MIDI channel. Many edits at once go as one SysEx dump of the patch or part. The multi (MIDI channels, key ranges, voice assignment and clock) goes as a SysEx dump.
- If several parts share a MIDI channel, or a part is on omni, that part's edits go as dumps, because an NRPN would reach the other parts too.
- SOUND chooses what plays the notes:
  - PLUGIN: the plug-in plays, and the Ambika follows the edits.
  - AMBIKA: notes go to the Ambika, and the plug-in stays silent.
  - BOTH: the plug-in and the Ambika play together.
- FOLLOW ON: edits made on the Ambika come back into the plug-in. With MIDI OUT set to **full**, a program loaded on the Ambika is read back too.
- FIRMWARE (IMPORT AS) STOCK/YAM: says which firmware the Ambika runs, so oscillator shapes and the YAM extras are numbered correctly.
- Sending is paced to MIDI's speed (31.25 kbit/s): a full SEND takes about a second.

## Limits

- Settings that exist only in the plug-in are not sent: pan, the EXTRAS, the filter cards, cyclic/poly voice modes and global unison.
- Bytes the plug-in cannot hold are kept as the Ambika sent them, once a GET has read them.
- In ctrl mode, a program loaded on the Ambika's front panel is not announced. Press GET afterwards.
