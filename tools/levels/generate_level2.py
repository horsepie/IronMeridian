#!/usr/bin/env python3
"""Generate level2.txt — Reactor core descent.

Design philosophy: vertical descent through connected shafts.
- Start top-right, descend through multiple shaft levels to reactor at bottom-left
- Vertical shafts at cols 30-40, 90-100, 150-160 going down
- Horizontal platforms at rows 2, 6, 10, 14, 18 connecting shafts
- X walls at edges and boss room
- R reinforced blocking key descent paths
- Entities placed inline in the tile grid (P, S, T, N, K, B, H, A, W)
- Boss at bottom-left in reactor core; player starts top-right

Entity characters replace the tile cell they occupy (entity stands on
empty floor or on ground below):
  P = Player, S = Soldier, T = Turret, N = Drone, K = Tank, B = Boss
  H = Health, A = Ammo, W = Power
"""

W = 240
H = 24


def hline(grid, y, start, end, ch):
    for x in range(start, min(end + 1, W)):
        grid[y][x] = ch


def build():
    grid = [['.' for _ in range(W)] for _ in range(H)]

    # === Row 23: Solid ground across entire width ===
    hline(grid, 23, 0, 239, '#')         # solid ground

    # === Row 22: Ground with diggable sections ===
    hline(grid, 22, 0, 30, '#')          # solid ground left
    hline(grid, 22, 31, 70, 'D')         # destructible ground
    hline(grid, 22, 71, 110, '#')        # solid ground
    hline(grid, 22, 111, 150, 'D')       # destructible ground
    hline(grid, 22, 151, 190, '#')       # solid ground
    hline(grid, 22, 191, 230, 'D')       # destructible ground
    hline(grid, 22, 231, 239, '#')       # solid ground right

    # === Row 21: Boss area (bottom-left reactor core) ===
    hline(grid, 21, 0, 1, 'X')           # left wall
    hline(grid, 21, 239, 239, 'X')       # right wall
    # Boss at bottom-left reactor core
    grid[21][10] = 'B'
    # Soldiers near boss
    grid[21][15] = 'S'
    grid[21][28] = 'S'
    # Tank near boss
    grid[21][40] = 'K'
    # Health/ammo near boss
    grid[21][12] = 'H'
    grid[21][30] = 'A'

    # === Row 20: Platform above boss area ===
    hline(grid, 20, 0, 1, 'X')
    hline(grid, 20, 239, 239, 'X')
    hline(grid, 20, 40, 80, 'D')         # platform
    hline(grid, 20, 100, 140, 'D')       # platform
    # Soldiers
    grid[20][48] = 'S'
    grid[20][110] = 'S'
    # Health/ammo
    grid[20][70] = 'H'
    grid[20][120] = 'A'

    # === Row 19: Shaft entrances ===
    hline(grid, 19, 0, 1, 'X')
    hline(grid, 19, 239, 239, 'X')
    # Shaft C: cols 150-160
    for x in range(150, 161):
        grid[19][x] = 'D'
    # Soldier
    grid[19][140] = 'S'
    # Power
    grid[19][135] = 'W'

    # === Row 18: Platform between shafts ===
    hline(grid, 18, 0, 1, 'X')
    hline(grid, 18, 239, 239, 'X')
    hline(grid, 18, 40, 80, 'D')
    hline(grid, 18, 100, 140, 'D')
    # Soldiers
    grid[18][48] = 'S'
    grid[18][110] = 'S'
    # Turrets
    grid[18][42] = 'T'
    grid[18][105] = 'T'

    # === Row 17-15: Vertical shaft C (cols 150-160) ===
    for y in range(15, 19):
        for x in range(150, 161):
            grid[y][x] = 'D'
    # R reinforced at shaft C entrance
    grid[16][155] = 'R'
    grid[16][156] = 'R'
    grid[16][157] = 'R'
    # Drone in shaft
    grid[17][155] = 'N'
    grid[15][158] = 'N'

    # === Row 14: Platform between shafts ===
    hline(grid, 14, 0, 1, 'X')
    hline(grid, 14, 239, 239, 'X')
    hline(grid, 14, 40, 80, 'D')
    hline(grid, 14, 100, 140, 'D')
    # Soldiers
    grid[14][48] = 'S'
    grid[14][110] = 'S'
    # Health/ammo
    grid[14][70] = 'H'
    grid[14][120] = 'A'

    # === Row 13-11: Vertical shaft B (cols 90-100) ===
    for y in range(11, 14):
        for x in range(90, 101):
            grid[y][x] = 'D'
    # R reinforced at shaft B entrance
    grid[12][95] = 'R'
    grid[12][96] = 'R'
    grid[12][97] = 'R'
    # Soldier in shaft
    grid[12][93] = 'S'

    # === Row 10: Platform between shafts ===
    hline(grid, 10, 0, 1, 'X')
    hline(grid, 10, 239, 239, 'X')
    hline(grid, 10, 40, 80, 'D')
    hline(grid, 10, 100, 140, 'D')
    # Soldiers
    grid[10][48] = 'S'
    grid[10][110] = 'S'
    # Turrets
    grid[10][42] = 'T'
    grid[10][105] = 'T'
    # Power
    grid[10][65] = 'W'

    # === Row 9-7: Vertical shaft A (cols 30-40) ===
    for y in range(7, 10):
        for x in range(30, 41):
            grid[y][x] = 'D'
    # R reinforced at shaft A entrance
    grid[8][35] = 'R'
    grid[8][36] = 'R'
    grid[8][37] = 'R'
    # Drone in shaft
    grid[8][33] = 'N'
    grid[7][33] = 'N'

    # === Row 6: Platform near top ===
    hline(grid, 6, 0, 1, 'X')
    hline(grid, 6, 239, 239, 'X')
    hline(grid, 6, 40, 80, 'D')
    hline(grid, 6, 100, 140, 'D')
    # Soldiers
    grid[6][48] = 'S'
    grid[6][110] = 'S'
    # Health/ammo
    grid[6][70] = 'H'
    grid[6][120] = 'A'

    # === Row 5-3: Top shafts ===
    for y in range(3, 6):
        for x in range(30, 41):
            grid[y][x] = 'D'
        for x in range(90, 101):
            grid[y][x] = 'D'
        for x in range(150, 161):
            grid[y][x] = 'D'
    # Drones at top
    grid[5][33] = 'N'
    grid[5][93] = 'N'
    grid[5][153] = 'N'

    # === Row 2: Entry platform ===
    hline(grid, 2, 0, 1, 'X')
    hline(grid, 2, 239, 239, 'X')
    hline(grid, 2, 40, 80, 'D')
    hline(grid, 2, 100, 140, 'D')
    hline(grid, 2, 160, 200, 'D')

    # === Row 1: Player entry area (top-right) ===
    hline(grid, 1, 0, 1, 'X')
    hline(grid, 1, 239, 239, 'X')
    # Player at top-right (230, 1) - cell becomes empty
    grid[1][230] = 'P'
    # Top-right area is empty space for entry

    # === Row 0: Top wall ===
    hline(grid, 0, 0, 1, 'X')
    hline(grid, 0, 220, 239, 'X')  # top right entry wall

    # === X walls at edges of platform rows ===
    for y in [2, 6, 10, 14, 18, 20]:
        hline(grid, y, 0, 1, 'X')
        hline(grid, y, 238, 239, 'X')

    return grid


def write(path):
    grid = build()
    with open(path, "w") as f:
        f.write("width=240\n")
        f.write("height=24\n")
        f.write("tilesize=32\n")
        f.write("tiles:\n")
        for row in grid:
            f.write("".join(row) + "\n")
        # No separate spawns section - entities are inline in the tile grid
    # Verify all rows are exactly W chars
    for i, row in enumerate(grid):
        assert len("".join(row)) == W, f"Row {i} has length {len(''.join(row))}, expected {W}"
    print(f"Wrote {path}")


if __name__ == "__main__":
    import os
    project_root = os.path.join(os.path.dirname(__file__), "..", "..")
    write(os.path.join(project_root, "assets", "level2.txt"))
