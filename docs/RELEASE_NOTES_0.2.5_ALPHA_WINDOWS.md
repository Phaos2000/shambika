# Shambika Alpha 0.2.5 for Windows x64

Shambika brings the Mutable Instruments Ambika voice engine to Windows as a six-part VST3 instrument and standalone synthesizer.

- **Choose a filter per voice.** SVF offers low-pass, band-pass and high-pass. Native Ambika 4P is a four-pole low-pass. SMR4 offers four-pole or two-pole low-pass. Set individual voices on MULTI, or change all voices assigned to the edited part with CARD.
- **Choose what happens when a preset loads.** PRESET CARDS defaults to IGNORE, so you can audition a program or multi through the cards you have fitted. Choose LOAD to recall assignments stored in the preset. Panel's OPTIONS > ALL CARDS and Pixel's OPTIONS > CARDS fit all six voices immediately and set the default for new instances and INIT ALL PARTS. The factory default is SVF.
- **Reset one part or the whole instrument.** In Panel, open OPTIONS > INIT. In Pixel, click INIT beside SAVE. Resetting one part keeps its fitted cards. Resetting all parts also restores the starting setup and fits your default card to every voice.
- **Edit from a MIDI controller.** Shambika receives Ambika NRPN messages on each part listening to the sending channel. For maximum cutoff, send CC99 = 0, CC98 = 16, CC6 = 0 and CC38 = 127, in order. Live Program Changes load asynchronously, so send them ahead of the next note. When a VST3 host requests offline processing, valid prepared PROGRAM and MULTI slots take effect at their event positions.

## Reopening a project

Shambika restores the project's saved cards and SMR4 jumper positions under either PRESET CARDS setting. Projects saved before card selection existed open with six SVFs. Native Ambika 4P assignments carry forward. Retired Shruthi pole-mix, flavour and 4P MODES settings are discarded. Reassign automation for renamed waveform and sequence-length parameters. The original eureka! has a separate plug-in ID. To use its presets, insert Shambika and load the files.

## Install and check

1. Extract the Windows x64 ZIP. Copy the entire `Shambika.vst3` folder to `C:\Program Files\Common Files\VST3\`, restart your 64-bit DAW and rescan. Insert **Phaos > Shambika** on an instrument track. For standalone use, open the extracted `Shambika.exe` and select your MIDI input and audio output.
2. Click the logo to open ABOUT and confirm version **0.2.5**. In LIBRARY, load a factory ROM program on part 1 and play on MIDI channel 1. For a recall check, save the DAW project, close it, reopen it and play the same notes.
3. If Windows reports a missing MSVCP140 or VCRUNTIME140 DLL, install or repair the [Microsoft Visual C++ v14 x64 Redistributable](https://aka.ms/vs/17/release/vc_redist.x64.exe), then relaunch. For VST3, rescan in the DAW.

The Windows ZIP contains the VST3 bundle, standalone application and GPL licence. Shambika by Phaos builds on eureka! by Tootable Instruments and Ambika by Émilie Gillet for Mutable Instruments. The software is GPLv3. The built-in Help adapts Gillet's Ambika manual and is shared under CC BY-SA 3.0. [Matching source](https://github.com/Phaos2000/shambika/tree/v0.2.5-alpha-win) · [Software licence](https://www.gnu.org/licenses/gpl-3.0.html) · [Original manual](https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/manual/) · [Manual licence](https://creativecommons.org/licenses/by-sa/3.0/)
