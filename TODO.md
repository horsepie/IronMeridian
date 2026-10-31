# TODO

## Runtime bugs
- [x] Gate shoot audio and muzzle particle on actual fire (cooldown), not mouse-held state.
- [x] Move SDL_Init before LoadConfig so SDL_GetBasePath() works for VS2022 runs.

## Architecture / cleanup
- [x] Remove redundant GameObject base class; standardize on Entity.
- [x] Implement proposed patterns: player state machine, projectile/particle object pools, destruction event queue. (Components skipped — inheritance-based Entity is sufficient for project scope.)
- [x] Add controller/twin-stick input (gamepad connection, axes, buttons, twin-stick aim all wired into PlayerInput).

## Testing / docs
- [ ] Add automated smoke tests (build + run, edge inputs).
- [ ] Expand playtesting evidence and bug/issue logs per handbook.
