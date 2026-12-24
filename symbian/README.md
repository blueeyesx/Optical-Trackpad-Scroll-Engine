# Symbian S60v3 FP2 Adapter

This directory is reserved for Nokia E72 / S60v3 FP2-specific integration.

Before implementation, verify:
- the optical navigation sensor's exposed driver or API,
- whether raw movement samples are available,
- supported event injection or control scrolling APIs,
- application security/capability requirements,
- behavior on standard Avkon list and text controls.

Do not assume that a normal SIS background application can globally intercept or replace all system scrolling behavior.
