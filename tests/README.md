# Test Plan

Portable engine tests should cover:
- zero movement and zero elapsed time,
- positive and negative direction,
- sensitivity scaling,
- acceleration response,
- maximum velocity clamping,
- kinetic decay and stopping threshold,
- kinetic mode disabled,
- reset behavior.

After host-side tests pass, validate input sampling and perceived smoothness on actual Nokia E72 hardware.
