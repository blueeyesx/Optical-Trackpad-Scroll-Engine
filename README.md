# Optical Scroll Engine

Experimental system-wide optical trackpad scrolling project for the Nokia E72 (Symbian S60 3rd Edition, Feature Pack 2).

## Goal
Explore BlackBerry-like scrolling using the E72 optical navigation sensor:
- variable scroll speed based on movement,
- acceleration and smooth scrolling,
- optional kinetic/momentum scrolling,
- configurable sensitivity,
- preserve the standard D-pad and center/OK key,
- keep the original Symbian UI unchanged.

## Status
This repository is an early engineering scaffold, not a working SIS application or firmware patch.

The key unresolved task is identifying how the E72 exposes optical sensor movement to applications or system components. Intercepting ordinary key events alone may not provide the raw movement data needed for true accelerated scrolling.

## Planned work
1. Verify the E72 optical sensor/driver interface and available Symbian APIs.
2. Implement and test a portable motion/scroll engine.
3. Add an S60v3 FP2-specific adapter.
4. Validate compatibility with standard list and text controls.
5. Build, sign, and test a SIS package on real hardware.

No firmware replacement or UI redesign is intended.
