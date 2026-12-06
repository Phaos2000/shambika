# Pixel Faceplate Grain Reduction — Next Build

Status: queued for the next Shambika build; not yet compiled or verified in the application.

## Change

In `plugin/source/PixelGfx.cpp`, reduce the faceplate's radial grain contribution from `0.08` to `0.03`. This targets the extra spun-metal texture while retaining the existing ordered pixel shading, palette, and controls. (2026-12-06: done in code, see D:\000 software projects\eureka-vst\plugin\source\PixelGfx.cpp line 579; visual check not recorded)

## Next-build check

- Build the Windows VST3 and standalone from the current reviewed source snapshot.
- Compare the Pixel faceplate with the previous build at the same zoom and display settings.
- Confirm that only the faceplate grain is less prominent and that controls, labels, gradients, scope, and nearest-neighbour pixel edges are unchanged.
- Keep the build staged; do not install until the owner reviews the result.

The visual mockup generated on 2026-12-02 is illustrative only. It is not a compiled application capture or acceptance evidence.
