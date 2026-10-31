#!/usr/bin/env python3
"""Generate level1.txt — Vertical facility infiltration.

Design philosophy: section-by-section connected vertical progression.
- Start bottom-left, ascend through diggable vertical shafts
- Connected ground row with diggable shortcuts
- Horizontal platforms at various heights connecting shafts
- X walls at edges; R reinforced tiles blocking key paths
- Entities placed inline in the tile grid (P, S, T, N, K, B, H, A, W)
- Boss at top-right; player starts bottom-left on empty floor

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
    hline(grid, 23, 0, 1, 'X')          # left wall
    hline(grid, 23, 2, 238, '#')         # solid ground
    hline(grid, 23, 239, 239, 'X')       # right wall

    # === Row 22: Connected ground with diggable sections ===
    hline(grid, 22, 0, 1, 'X')          # left wall
    hline(grid, 22, 2, 50, 'D')         # destructible ground (left section)
    hline(grid, 22, 51, 90, '#')        # solid ground
    hline(grid, 22, 91, 130, 'D')       # destructible ground (mid section)
    hline(grid, 22, 131, 170, '#')      # solid ground
    hline(grid, 22, 171, 210, 'D')      # destructible ground (right section)
    hline(grid, 22, 211, 238, '#')      # solid ground
    hline(grid, 22, 239, 239, 'X')      # right wall

    # === Row 21: Player start area (empty above ground) ===
    hline(grid, 21, 0, 1, 'X')          # left wall
    hline(grid, 21, 239, 239, 'X')      # right wall
    # Place player at (6, 21) - cell becomes empty, player stands above row 22 ground
    grid[21][6] = 'P'
    # Soldiers near player start
    grid[21][15] = 'S'
    grid[21][22] = 'S'
    grid[21][29] = 'S'
    # Tank at (24, 21)
    grid[21][24] = 'K'
    # Health and ammo pickups on row 21
    grid[21][12] = 'H'
    grid[21][36] = 'H'
    grid[21][25] = 'A'

    # === Row 20: Shaft entrances ===
    hline(grid, 20, 0, 1, 'X')
    hline(grid, 20, 239, 239, 'X')
    # Vertical shaft 1: cols 35-45 going up
    for x in range(35, 46):
        grid[20][x] = 'D'
    # Soldiers on row 20 platform
    grid[20][62] = 'S'
    grid[20][78] = 'S'
    # Health/ammo on row 20
    grid[20][70] = 'H'
    grid[20][60] = 'A'

    # === Row 19-14: Vertical shaft 1 (cols 35-45) ===
    for y in range(14, 20):
        for x in range(35, 46):
            grid[y][x] = 'D'
    # R reinforced at shaft 1 entrance (row 20 already has D, reinforce at row 19)
    grid[19][40] = 'R'
    grid[19][41] = 'R'
    grid[19][42] = 'R'
    # Soldier on shaft platform
    grid[17][38] = 'S'
    grid[15][38] = 'S'
    # Health mid-shaft
    grid[15][35] = 'H'

    # === Row 16: Platform between shafts ===
    hline(grid, 16, 0, 1, 'X')
    hline(grid, 16, 239, 239, 'X')
    hline(grid, 16, 50, 90, 'D')  # platform connecting shaft 1 to shaft 2
    # Soldiers on platform
    grid[16][62] = 'S'
    grid[16][78] = 'S'
    # Turrets on platform edges
    grid[16][52] = 'T'
    grid[16][88] = 'T'
    # Health/ammo
    grid[16][105] = 'H'
    grid[16][95] = 'A'

    # === Row 15-13: Vertical shaft 2 (cols 95-105) ===
    for y in range(13, 16):
        for x in range(95, 106):
            grid[y][x] = 'D'
    # R reinforced at shaft 2 entrance
    grid[14][100] = 'R'
    grid[14][101] = 'R'
    # Soldier in shaft
    grid[14][98] = 'S'

    # === Row 12: Platform between shafts ===
    hline(grid, 12, 0, 1, 'X')
    hline(grid, 12, 239, 239, 'X')
    hline(grid, 12, 110, 150, 'D')  # platform connecting shaft 2 to shaft 3
    # Soldiers on platform
    grid[12][117] = 'S'
    grid[12][125] = 'S'
    # Turret
    grid[12][112] = 'T'
    # Power pickup
    grid[12][120] = 'W'

    # === Row 11-8: Vertical shaft 3 (cols 155-165) ===
    for y in range(8, 12):
        for x in range(155, 166):
            grid[y][x] = 'D'
    # R reinforced at shaft 3 entrance
    grid[11][160] = 'R'
    grid[11][161] = 'R'
    # Drone in shaft
    grid[10][158] = 'N'
    grid[8][158] = 'N'

    # === Row 7: Platform near top ===
    hline(grid, 7, 0, 1, 'X')
    hline(grid, 7, 239, 239, 'X')
    hline(grid, 7, 170, 210, 'D')  # platform leading to boss
    # Soldiers
    grid[7][175] = 'S'
    grid[7][195] = 'S'
    # Turret
    grid[7][205] = 'T'
    # Health/ammo
    grid[7][180] = 'H'
    grid[7][200] = 'A'

    # === Row 6-5: Boss approach shaft ===
    for y in range(5, 7):
        for x in range(195, 205):
            grid[y][x] = 'D'
    # Boss at top-right
    grid[5][232] = 'B'
    # Power near boss
    grid[6][198] = 'W'

    # === Row 4: R platforms at top ===
    hline(grid, 4, 0, 1, 'X')
    hline(grid, 4, 230, 239, 'X')  # boss area wall
    hline(grid, 4, 175, 195, 'R')  # reinforced platform
    hline(grid, 4, 198, 202, 'R')  # reinforced platform

    # === Row 3: Empty sky above boss ===
    hline(grid, 3, 0, 1, 'X')
    hline(grid, 3, 239, 239, 'X')

    # === Rows 0-2: Empty sky ===
    hline(grid, 0, 0, 1, 'X')
    hline(grid, 0, 239, 239, 'X')
    hline(grid, 1, 0, 1, 'X')
    hline(grid, 1, 239, 239, 'X')
    hline(grid, 2, 0, 1, 'X')
    hline(grid, 2, 239, 239, 'X')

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
    write(os.path.join(project_root, "assets", "level1.txt"))
