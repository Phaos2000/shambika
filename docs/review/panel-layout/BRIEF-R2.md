# Round 2: cross-examination

Read BRIEF.md (scope additions and the binding constraint M58: keep the sprites, LCD, fonts, logo, 16-ink palette and look; change only layout and controls). Then read ALL round-1 files in D:\000 software projects\eureka-vst\docs\review\panel-layout\:
r1-01-grid, r1-02-outlining, r1-03-grouping, r1-04-width, r1-05-hierarchy, r1-06-type, r1-07-vertical, r1-08-pages, r1-09-precedent, r1-10-redteam, r1-11-mod-matrix, r1-12-sparse-pages, r1-13-multi-seq. Sketches some reviewers drew are in r1-sketches\.

## Where round 1 converged (attack this)
- Cause: the break between modules (16 px of rule, 24 px of visible panel) equals the gap between knobs, while rows float 47 px apart; module edges fall at different x on every row; modules on sparse pages cluster top-left.
- Frame: a 1 px mid-grey outline (ink 7) around every module, shared or near walls, title inside or in a band; gutters proposed from 4 to 32 px.
- Width: 1024 px or less (proposals: 64 pitch minus margins, 60 px cells, 56 px pitch at 1008 x 608).
- Synth page: move ENV/LFO 1 and 3 so module edges align across rows; OUT relocated.
- MOD, MULTI, SEQ: replace knob grids of discrete values with tables (24 or 30 px rows) with a selected-cell cursor edited by click, drag, wheel, DATA and arrow keys; MOD as the real firmware's one page; MULTI with a keyboard strip.
- Fill rule: sparse pages become full-width tables or key lists with printed explanations.

## Your job
1. Break the other proposals. Name the strongest flaw in each competing grid and frame with pixel numbers; check every one against M58 (reject new colours, focus in lime, new sprites, redrawn small sprites) and against the 1024 px limit.
2. Settle the open choices with a decision and reason: grid (pitch, cell, width/height), gutter between modules, outline vs band vs tint, title placement, row height for tables, how 0.75x is produced (resampled, given the integer-halves size limit at HardwarePanelView.cpp:134/258, or not offered).
3. State the one combined design you would accept, precise enough to draw, and what still worries you.

Hard rules: READ-ONLY on plugin\. No build, no commit. Write only your own file r2-NN-<angle>.md (same NN and angle as your round-1 file). Bash is broken: use PowerShell or node. No Python. Return a summary of at most 200 words.
