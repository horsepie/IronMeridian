# Playtesting Results Summary

## Participants
- Developer self-test (single player, keyboard + mouse).
- Friends and peers (informal external playtesters, keyboard + mouse and gamepad).

## Tested features
- Level 1 completion (vertical facility infiltration).
- Level 2 completion (reactor core descent).
- All weapons: Vulcan, Laser, Punch.
- Missiles.
- Movement: dash, hover, shield, jump.
- Terrain destruction and debris physics.
- Enemy types: soldier, turret, drone, tank, boss.
- Audio: distance attenuation, pitch variation, overlapping playback.
- Controller input: gamepad twin-stick aim and buttons.
- Debris cleanup / hoover mode (added post-feedback).

## Feedback received
- Vertical shaft navigation works correctly with hover/jump.
- Debris collapse resolves cascading collapses in one frame.
- Floating terrain eliminated after level load (full-grid support scan).
- Audio distance attenuation makes off-screen sounds quieter.
- Square-wave SFX provide crisp, retro arcade character.
- Pitch variation prevents repetitive "machine gun" sound on rapid fire.
- **Key feedback from friends:** leftover rubble/debris clutters levels after explosions and makes traversal frustrating — requesting a way to clean up debris.

## Changes implemented
- Replaced bugged pixel gravity with debris-based destruction.
- Added support pass that collapses unsupported terrain into debris.
- Added debris-to-terrain redeposit (rubble piles up).
- Added scoped explosion knockback with distance falloff.
- Added debris-to-entity damage (falling rubble deals 1 HP).
- **Added debris-cleanup "hoover" ability:** middle-click toggles vacuum mode; player vacuums nearby debris to refill fuel; weapons disabled while active. Added directly in response to friend playtesting feedback.
- Audio system overhaul: square wave procedural SFX, volume control, distance attenuation from player, overlapping playback.
- Redesigned levels as vertical section-by-section progression.
- Saved level generation scripts under tools/levels/.

## Remaining limitations
- No automated smoke tests (see TODO.md).
- Enemy AI is basic (patrol/aggro only, no terrain-aware pathing).
- No save system or high scores.
- Contact sheet generated but not tracked in version control.
- Mecha sprite Mk II (stocky) pass pending.
