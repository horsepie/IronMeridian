# Level Format

File: `assets/level1.txt` (and `assets/level2.txt`)

```
width=240
height=24
tilesize=32
tiles:
<grid rows>
spawns:
player x y
enemy_<type> x y
pickup_<type> x y
```

## Tile Characters
- `.` empty
- `#` solid (destructible, HP 5)
- `D` destructible (HP 3)

## Spawns
- Coordinates are in tile units.
- Enemy types: turret, drone, soldier, tank, boss.
- Pickup types: health, ammo, power.

## Notes
- Level dimensions in tiles; pixel size = width * tilesize.
- PixelTerrain uses scale=2 (terrain pixels = screen pixels / 2).
