# TODO

## Runtime bugs
- [ ] Gate shoot audio and muzzle particle on actual fire (cooldown), not mouse-held state.
- [ ] Move SDL_Init before LoadConfig so SDL_GetBasePath() works for VS2022 runs.

## Architecture / cleanup
- [x] Remove redundant GameObject base class; standardize on Entity.
- [ ] Implement proposed patterns: player state machine, projectile/particle object pools, destruction event queue, components.
- [ ] Add controller/twin-stick input (currently mouse + keyboard only).

## Testing / docs
- [ ] Add automated smoke tests (build + run, edge inputs).
- [ ] Expand playtesting evidence and bug/issue logs per handbook.
