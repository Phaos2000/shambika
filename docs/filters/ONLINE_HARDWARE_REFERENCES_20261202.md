# Online hardware recordings — extended search, 2026-12-02

No physical hardware available. Search across French Audiofanzine, Russian RMMedia, English KVR/Gearspace/Elektronauts, ModWiggler-indexed pages, Mutable forum RSS mirror, TubeOhm, SoundCloud, YouTube, Matrixsynth, German/French/Russian search terms. No calibrated DAC+output captures or known exact patch/CV recordings found. This is a supplement to HARDWARE_RECORDINGS_SEARCH.md, not a replacement for controlled measurements.

## Recovered files
Directory: docs/filters/refs/online-20261202. All 10 MP3s obtained from public media URLs with successful HTTP 200 and SHA-256 manifest. Source files preserved, no transcoding. Not yet decoded/analyzed. HTML player metadata saved in audiofanzine-list.html. Do not redistribute recordings without appropriate permission.

### Audiofanzine, voicetrack, Nov 4 2019 (post 19, discussion started 2013)
https://fr.audiofanzine.com/synthetiseur-hybride-analogique-numerique/mutable-instruments/ambika/forums/t.532627,achat-du-ambika.html
https://en.audiofanzine.com/hybrid-synth/mutable-instruments/ambika/medias/audio/
Same 36-second sequence, notes/chords/high and low notes, manually opening cutoff at zero resonance, then raising resonance to half and maximum and lowering cutoff. Direct mix output, no effects, normalized; timing of sweeps not identical. Unknown exact waveform/patch and gain. The discussion mentions a modified SMR4 with software-selectable taps: do not assume its 12/24 dB recordings are stock topology until revision is established. 6 dB is out of current scope.
IDs: 486023 SVF HP; 486024 SVF LP; 486025 SVF BP; 486026 SMR4 LP24; 486027 SMR4 LP6; 486028 SMR4 LP12. Direct URLs https://medias.audiofanzine.com/audio/{id}.mp3 (confirmed from player metadata).

### Audiofanzine, voicetrack, March 2016
478053 single-voice SVF, Konnekt48 direct, 4:22; 478049 SVF Poly : 4, 4:00. Same media page/direct URL pattern. Exact patch/knob movements unknown.

### RMMedia, superfake, Oct 11 2021, post 51
https://rmmedia.ru/threads/141585/page-2
https://rmmedia.ru/attachments/208116/
Original SMR4 (explicitly not Plus), simultaneous three-card recordings, two saws two octaves apart, slight detune, cutoff trimmed to match a resonance peak. SMR4 MP3 recovered (5,959,710 bytes). No precise patch, CV automation, or calibrated level. Other two cards out of scope.

### Official comparison
https://pichenettes.github.io/mutable-instruments-diy-archive/ambika/voicecards/
https://pichenettes.github.io/mutable-instruments-diy-archive/static/audio/ambika_filters.mp3
Known order SMR4, SVF LP, SVF BP, SVF HP, 4P. Recovered; lossy and unknown patch.

## Additional leads (not recovered)
- KVR build log, justin3am, 2014, six SVF cards: https://www.kvraudio.com/forum/viewtopic.php?t=416644 ; https://soundcloud.com/justin3am/ambika-chords-vowels-and-stuff ; https://soundcloud.com/justin3am/ambika-arp . SoundCloud fetch restricted, playback unverified.
- Gearspace post 259/262, Dude163, 25 Oct 2013, first single SVF card demo mixed with hi-hats and later four-card unit: https://gearspace.com/threads/mutable-instruments-ambika.862633/page-9 ; embedded SoundCloud link not recovered; owner mentions very hot output and possible distortion.
- Gearspace post around 363, prontold, 12 June 2014: https://gearspace.com/threads/mutable-instruments-ambika.862633/page-13 ; attachment ambika 4p vs smr4 vs ladder.mp3. Described note assignments and sync/filter sweep; file not recovered.
- Ipsum Audio 6x SMR4, dry no FX, 18 Nov 2023: https://www.matrixsynth.com/2023_11_18_archive.html ; musical presets, variant unconfirmed.
- chris962x, 5 SMR4 MkII cards, mostly dry preset sweeps with occasional effects: https://www.matrixsynth.com/2016/04/ambikademo.html ; original video March 1 2015.
- ludotex, six SVF cards, 2017 custom patches, small amount of reverb, patch download mentioned: https://www.youtube.com/watch?v=lwXCkbB3eJk . Patch-linked candidate; not a dry capture.
- TubeOhm demo links https://www.tubeohm.com/tubika.html ; vendor SMR4 Plus not interchangeable with original; https://soundcloud.com/sebastian-hennig-17/ambika-voicacard-test1-4p-svf-smr4-polivoks inaccessible to web fetch.
- Mutable forum RSS mirror https://mutable84.rssing.com/chan-64837682/all_p2.html : indexed assembly discussions, reports of offset and card-to-card variations; direct mirror access blocked/429, no usable audio found there. No new calibrated measurements recovered.

## Analysis plan
Determine native MP3 sample rate/encoder bandwidth before analysis; decode once without normalization, document decoder. Extract isolated notes and spectral ridge tracks, establish oscillator harmonic comb, estimate cutoff trajectories from harmonics and resonance ridge. Recreate known two-saw interval/detune in isolated model; fit nuisance controls (pitch/cutoff/time/gain) on a subset, test held-out regions. For AF compare normalized spectral shape, not absolute gain; identify SMR revision. Compare 8x/16x SVF candidates in matched observation bandwidth. Unknown patch/control and MP3 low-pass/noise preclude concluding whether very weak solver folds are physically absent. No production filter changes warranted by discovery alone.
