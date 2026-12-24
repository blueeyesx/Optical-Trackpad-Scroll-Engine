# Technical Design

## Intended pipeline
1. **Input adapter** — obtains optical sensor movement or the closest supported input events.
2. **Motion estimator** — estimates direction, speed, and movement continuity.
3. **Scroll mapper** — maps movement to scroll distance with configurable sensitivity and acceleration.
4. **Kinetic model** — optionally continues motion with friction after the user's finger stops.
5. **Output adapter** — sends scroll commands to supported Symbian controls.

## Critical hardware investigation
The Nokia E72 optical navigation sensor's actual driver/API must be identified before selecting the input adapter. A key-event-only implementation cannot be assumed to expose raw optical movement or support smooth velocity estimation.

## Compatibility principles
- Preserve D-pad navigation and the center/OK key.
- Do not replace the stock Symbian interface.
- Prefer standard control integration where possible.
- Treat custom-drawn application controls as requiring separate compatibility work.
- Keep the motion engine independent of Symbian-specific code so it can be tested separately.
