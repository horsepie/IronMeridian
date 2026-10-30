# Bug Log

| ID | Severity | Description | Reproduction | Status | Commit |
|----|----------|-------------|--------------|--------|--------|
| 001 | Low | Falling rubble previously converted to terrain on wall/ceiling contact, creating floating terrain on surfaces. | Shoot near a ceiling or wall; observe debris lodging against surface and converting to solid. | Fixed | 990e73c |
| 002 | Medium | Terrain chunks moved down one tile after destruction, creating glitchy floating fragments. | Destroy terrain and observe unsupported fragments shifting downward. | Fixed | 7a77447 |
| 003 | Medium | Pre-existing platforms in level files floated forever because support checks only ran on dirty regions. | Load any level; observe floating platforms that were never carved. | Fixed | 8c9cae6 |
| 004 | Low | Rapid fire cut off previous shoot sounds because SDL_ClearAudioStream was called before each play. | Hold fire button; observe sounds cutting out mid-playback. | Fixed | d918080 |
| 005 | Low | All sounds played at full volume regardless of distance from player. | Fire weapon off-screen; observe sound is just as loud as on-screen. | Fixed | d918080 |
| 006 | Medium | Leftover debris clutters levels after explosions and obstructs traversal routes. | Play through a level with explosions; observe accumulated rubble on the floor. | Fixed — added hoover/vacuum debris-cleanup ability | debris-cleanup commit |
