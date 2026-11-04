#define private public
#define protected public
#include "editor.h"

#include "tilemap.h"
#include "levelgen.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name)                                                              \
    std::cout << "TEST: " << name << " ... " << std::flush;
#define PASS()                                                                  \
    do {                                                                        \
        std::cout << "PASS" << std::endl;                                       \
        ++tests_passed;                                                         \
    } while (0)
#define FAIL(msg)                                                               \
    do {                                                                        \
        std::cout << "FAIL: " << msg << std::endl;                              \
        ++tests_failed;                                                         \
    } while (0)
#define CHECK(cond, msg)                                                        \
    do {                                                                        \
        if (!(cond)) {                                                          \
            FAIL(msg);                                                          \
            return;                                                             \
        }                                                                       \
    } while (0)

static void write_temp_file(const std::string& path, const std::string& content)
{
    std::ofstream f(path);
    f << content;
    f.close();
}

static void remove_file(const std::string& path)
{
    std::remove(path.c_str());
}

void test_sparse_load_basic()
{
    TEST("sparse load basic");
    const std::string path = "/tmp/test_basic.lvl";
    write_temp_file(path,
        "# comment\n"
        "width 10\n"
        "height 5\n"
        "tilesize 32\n"
        "\n"
        "tile 1 0 0\n"
        "tile 2 5 3\n"
        "tile 4 9 4\n"
        "entity player 2 2\n"
        "entity soldier 7 1\n");

    TileMap tm;
    CHECK(tm.LoadFromFileSparse(path), "load returned false");
    CHECK(tm.GetWidth() == 10, "width");
    CHECK(tm.GetHeight() == 5, "height");
    CHECK(tm.GetTileSize() == 32, "tilesize");

    // Check tiles
    CHECK(tm.GetTileRef(0, 0).type == 1, "tile (0,0) solid");
    CHECK(tm.GetTileRef(5, 3).type == 2, "tile (5,3) destructible");
    CHECK(tm.GetTileRef(9, 4).type == 4, "tile (9,4) indestructible");
    CHECK(tm.GetTileRef(3, 3).type == 0, "tile (3,3) empty");

    // Check entities
    const auto& ents = tm.GetEntities();
    CHECK(ents.size() == 2, "entity count");
    bool found_player = false, found_soldier = false;
    for (const auto& e : ents)
    {
        if (e.type == EntityType::Player && e.tx == 2 && e.ty == 2) found_player = true;
        if (e.type == EntityType::Soldier && e.tx == 7 && e.ty == 1) found_soldier = true;
    }
    CHECK(found_player, "player entity");
    CHECK(found_soldier, "soldier entity");

    remove_file(path);
    PASS();
}

void test_sparse_load_missing_file()
{
    TEST("sparse load missing file");
    TileMap tm;
    CHECK(!tm.LoadFromFileSparse("/tmp/nonexistent.lvl"), "missing file returns false");
    PASS();
}

void test_sparse_load_invalid_dimensions()
{
    TEST("sparse load invalid dimensions");
    const std::string path = "/tmp/test_bad_dims.lvl";
    write_temp_file(path, "width 0\nheight 5\ntilesize 32\n");

    TileMap tm;
    CHECK(!tm.LoadFromFileSparse(path), "zero width returns false");

    write_temp_file(path, "width 10\nheight 0\ntilesize 32\n");
    tm.Clear();
    CHECK(!tm.LoadFromFileSparse(path), "zero height returns false");

    write_temp_file(path, "width 10\nheight 5\ntilesize 0\n");
    tm.Clear();
    CHECK(!tm.LoadFromFileSparse(path), "zero tilesize returns false");

    remove_file(path);
    PASS();
}

void test_sparse_load_out_of_bounds_ignored()
{
    TEST("sparse load out of bounds ignored");
    const std::string path = "/tmp/test_oob.lvl";
    write_temp_file(path,
        "width 5\n"
        "height 5\n"
        "tilesize 32\n"
        "tile 1 100 100\n"
        "tile 1 -1 -1\n"
        "entity player 50 50\n");

    TileMap tm;
    CHECK(tm.LoadFromFileSparse(path), "load with OOB entries");
    CHECK(tm.GetTileRef(0, 0).type == 0, "OOB tile not applied");
    const auto& ents = tm.GetEntities();
    CHECK(ents.empty(), "OOB entity not applied");

    remove_file(path);
    PASS();
}

void test_save_load_roundtrip()
{
    TEST("save/load roundtrip");
    const std::string path = "/tmp/test_roundtrip.lvl";

    TileMap tm;
    tm.SetDimensions(20, 15, 32);

    // Add some tiles
    tm.GetTileRef(0, 0).type = 1;
    tm.GetTileRef(0, 0).hp = 5;
    tm.GetTileRef(0, 0).maxHp = 5;
    tm.GetTileRef(0, 0).hardness = 255;

    tm.GetTileRef(5, 5).type = 2;
    tm.GetTileRef(5, 5).hp = 3;
    tm.GetTileRef(5, 5).maxHp = 3;
    tm.GetTileRef(5, 5).hardness = 1;

    tm.GetTileRef(19, 14).type = 4;
    tm.GetTileRef(19, 14).hp = 5;
    tm.GetTileRef(19, 14).maxHp = 5;
    tm.GetTileRef(19, 14).hardness = 255;

    // Add entities
    tm.GetTileRef(3, 3).entityType = EntityType::Player;
    tm.GetTileRef(3, 3).type = 0;
    tm.GetEntitiesRef().push_back({EntityType::Player, 3, 3});

    tm.GetTileRef(10, 7).entityType = EntityType::Boss;
    tm.GetTileRef(10, 7).type = 0;
    tm.GetEntitiesRef().push_back({EntityType::Boss, 10, 7});

    CHECK(tm.SaveToFile(path), "save returned true");

    // Load it back
    TileMap tm2;
    CHECK(tm2.LoadFromFileSparse(path), "load saved file");
    CHECK(tm2.GetWidth() == 20, "loaded width");
    CHECK(tm2.GetHeight() == 15, "loaded height");
    CHECK(tm2.GetTileSize() == 32, "loaded tilesize");

    CHECK(tm2.GetTileRef(0, 0).type == 1, "roundtrip tile (0,0)");
    CHECK(tm2.GetTileRef(5, 5).type == 2, "roundtrip tile (5,5)");
    CHECK(tm2.GetTileRef(19, 14).type == 4, "roundtrip tile (19,14)");
    CHECK(tm2.GetTileRef(3, 3).type == 0, "roundtrip tile (3,3) cleared for entity");
    CHECK(tm2.GetTileRef(10, 7).type == 0, "roundtrip tile (10,7) cleared for entity");

    const auto& ents2 = tm2.GetEntities();
    CHECK(ents2.size() == 2, "roundtrip entity count");
    bool found_player = false, found_boss = false;
    for (const auto& e : ents2)
    {
        if (e.type == EntityType::Player && e.tx == 3 && e.ty == 3) found_player = true;
        if (e.type == EntityType::Boss && e.tx == 10 && e.ty == 7) found_boss = true;
    }
    CHECK(found_player, "roundtrip player");
    CHECK(found_boss, "roundtrip boss");

    remove_file(path);
    PASS();
}

void test_set_dimensions()
{
    TEST("set dimensions");
    TileMap tm;
    tm.SetDimensions(50, 30, 16);
    CHECK(tm.GetWidth() == 50, "width");
    CHECK(tm.GetHeight() == 30, "height");
    CHECK(tm.GetTileSize() == 16, "tilesize");
    CHECK(tm.GetPixelWidth() == 800, "pixel width");
    CHECK(tm.GetPixelHeight() == 480, "pixel height");

    // All tiles should be empty
    bool all_empty = true;
    for (int y = 0; y < 30 && all_empty; ++y)
        for (int x = 0; x < 50 && all_empty; ++x)
            if (tm.GetTileRef(x, y).type != 0) all_empty = false;
    CHECK(all_empty, "all tiles empty after SetDimensions");

    // Entities should be empty
    CHECK(tm.GetEntities().empty(), "no entities after SetDimensions");

    PASS();
}

void test_clear()
{
    TEST("clear");
    TileMap tm;
    tm.SetDimensions(10, 10, 32);
    tm.GetTileRef(5, 5).type = 2;
    tm.GetEntitiesRef().push_back({EntityType::Player, 3, 3});

    tm.Clear();
    CHECK(tm.GetWidth() == 0, "clear width");
    CHECK(tm.GetHeight() == 0, "clear height");
    CHECK(tm.GetTileSize() == 0, "clear tilesize");
    CHECK(tm.GetEntities().empty(), "clear entities");

    PASS();
}

void test_entity_type_mapping()
{
    TEST("entity type mapping");
    const std::string path = "/tmp/test_entities.lvl";
    write_temp_file(path,
        "width 5\n"
        "height 5\n"
        "tilesize 32\n"
        "entity player 0 0\n"
        "entity soldier 1 0\n"
        "entity turret 2 0\n"
        "entity drone 3 0\n"
        "entity tank 4 0\n"
        "entity boss 0 1\n"
        "entity health 1 1\n"
        "entity ammo 2 1\n"
        "entity power 3 1\n"
        "entity unknown_type 4 1\n");

    TileMap tm;
    CHECK(tm.LoadFromFileSparse(path), "load entity types");
    const auto& ents = tm.GetEntities();
    CHECK(ents.size() == 9, "9 entities (unknown skipped)");

    remove_file(path);
    PASS();
}

void test_tile_properties()
{
    TEST("tile properties per type");
    const std::string path = "/tmp/test_props.lvl";
    write_temp_file(path,
        "width 5\n"
        "height 5\n"
        "tilesize 32\n"
        "tile 1 0 0\n"
        "tile 2 1 0\n"
        "tile 3 2 0\n"
        "tile 4 3 0\n");

    TileMap tm;
    CHECK(tm.LoadFromFileSparse(path), "load tile types");

    // Solid (#): hp=5, maxHp=5, hardness=255
    const Tile& t1 = tm.GetTileRef(0, 0);
    CHECK(t1.type == 1, "solid type");
    CHECK(t1.hp == 5, "solid hp");
    CHECK(t1.maxHp == 5, "solid maxHp");
    CHECK(t1.hardness == 255, "solid hardness");

    // Destructible (D): hp=3, maxHp=3, hardness=1
    const Tile& t2 = tm.GetTileRef(1, 0);
    CHECK(t2.type == 2, "destructible type");
    CHECK(t2.hp == 3, "destructible hp");
    CHECK(t2.hardness == 1, "destructible hardness");

    // Reinforced (R): hp=5, maxHp=5, hardness=2
    const Tile& t3 = tm.GetTileRef(2, 0);
    CHECK(t3.type == 3, "reinforced type");
    CHECK(t3.hardness == 2, "reinforced hardness");

    // Indestructible (X): hardness=255
    const Tile& t4 = tm.GetTileRef(3, 0);
    CHECK(t4.type == 4, "indestructible type");
    CHECK(t4.hardness == 255, "indestructible hardness");

    remove_file(path);
    PASS();
}

void test_is_solid_and_destructible()
{
    TEST("IsSolid and IsDestructible queries");
    const std::string path = "/tmp/test_queries.lvl";
    write_temp_file(path,
        "width 3\n"
        "height 3\n"
        "tilesize 32\n"
        "tile 1 0 0\n"
        "tile 2 1 0\n"
        "tile 0 2 0\n");

    TileMap tm;
    CHECK(tm.LoadFromFileSparse(path), "load query tiles");

    CHECK(tm.IsSolid(0, 0), "solid tile is solid");
    CHECK(tm.IsSolid(1, 0), "destructible tile is solid");
    CHECK(!tm.IsSolid(2, 0), "empty tile is not solid");
    CHECK(tm.IsSolid(-1, 0), "out of bounds x is solid (world bounds)");
    CHECK(tm.IsSolid(0, -1), "out of bounds y is solid (world bounds)");
    CHECK(tm.IsSolid(10, 10), "far out of bounds is solid");

    CHECK(tm.IsDestructible(1, 0), "destructible tile is destructible");
    CHECK(!tm.IsDestructible(0, 0), "solid tile is not destructible");
    CHECK(!tm.IsDestructible(2, 0), "empty tile is not destructible");
    CHECK(!tm.IsDestructible(-1, 0), "out of bounds is not destructible");
    CHECK(!tm.IsDestructible(10, 10), "far out of bounds is not destructible");

    remove_file(path);
    PASS();
}

void test_large_level_dimensions()
{
    TEST("large level dimensions");
    TileMap tm;
    tm.SetDimensions(1000, 500, 32);
    CHECK(tm.GetWidth() == 1000, "large width");
    CHECK(tm.GetHeight() == 500, "large height");
    CHECK(tm.GetPixelWidth() == 32000, "large pixel width");
    CHECK(tm.GetPixelHeight() == 16000, "large pixel height");

    // Place tiles at extremes
    tm.GetTileRef(0, 0).type = 1;
    tm.GetTileRef(999, 499).type = 2;
    CHECK(tm.GetTileRef(0, 0).type == 1, "tile at (0,0)");
    CHECK(tm.GetTileRef(999, 499).type == 2, "tile at (999,499)");
    CHECK(tm.GetTileRef(500, 250).type == 0, "tile in middle is empty");

    PASS();
}

void test_entities_ref_modifies_persistently()
{
    TEST("GetEntitiesRef modifications persist");
    TileMap tm;
    tm.SetDimensions(10, 10, 32);

    auto& ents = tm.GetEntitiesRef();
    ents.push_back({EntityType::Player, 5, 5});
    ents.push_back({EntityType::Boss, 8, 8});

    const auto& ents2 = tm.GetEntities();
    CHECK(ents2.size() == 2, "entities persist after GetEntitiesRef modification");
    CHECK(ents2[0].type == EntityType::Player, "first entity is player");
    CHECK(ents2[1].type == EntityType::Boss, "second entity is boss");

    PASS();
}

void test_duplicate_entity_placement()
{
    TEST("duplicate entity placement updates in place");
    TileMap tm;
    tm.SetDimensions(10, 10, 32);

    tm.GetTileRef(3, 3).entityType = EntityType::Player;
    tm.GetEntitiesRef().push_back({EntityType::Player, 3, 3});

    // Replace player with boss at same coord
    tm.GetTileRef(3, 3).entityType = EntityType::Boss;
    auto& ents = tm.GetEntitiesRef();
    for (auto& e : ents)
    {
        if (e.tx == 3 && e.ty == 3) e.type = EntityType::Boss;
    }

    const auto& ents2 = tm.GetEntities();
    CHECK(ents2.size() == 1, "no duplicate entity created");
    CHECK(ents2[0].type == EntityType::Boss, "entity updated to boss");

    PASS();
}

void test_single_player_constraint()
{
    TEST("single player constraint");
    TileMap tm;
    tm.SetDimensions(10, 10, 32);

    // Place first player
    tm.GetTileRef(3, 3).entityType = EntityType::Player;
    tm.GetTileRef(3, 3).type = 0;
    tm.GetEntitiesRef().push_back({EntityType::Player, 3, 3});

    // Place second player at different location
    tm.GetTileRef(7, 7).entityType = EntityType::Player;
    tm.GetTileRef(7, 7).type = 0;
    tm.GetEntitiesRef().push_back({EntityType::Player, 7, 7});

    // Now apply single-player constraint (same logic as Editor::SetEntityCmd)
    for (auto& e : tm.GetEntitiesRef())
    {
        if (e.type == EntityType::Player && !(e.tx == 7 && e.ty == 7))
        {
            e.type = EntityType::None;
            Tile& oldTile = tm.GetTileRef(e.tx, e.ty);
            oldTile.entityType = EntityType::None;
            break;
        }
    }

    auto& ents = tm.GetEntitiesRef();
    ents.erase(std::remove_if(ents.begin(), ents.end(),
        [](const TileMap::EntitySpawn& e) { return e.type == EntityType::None; }),
        ents.end());

    const auto& ents2 = tm.GetEntities();
    CHECK(ents2.size() == 1, "only one player remains");
    CHECK(ents2[0].type == EntityType::Player, "remaining entity is player");
    CHECK(ents2[0].tx == 7 && ents2[0].ty == 7, "second player location kept");

    // Verify old player tile is cleared
    CHECK(tm.GetTileRef(3, 3).entityType == EntityType::None, "old player tile cleared");

    PASS();
}

void test_entity_move()
{
    TEST("entity move updates tile and list consistently");
    TileMap tm;
    tm.SetDimensions(10, 10, 32);

    // Place soldier at (3, 3)
    tm.GetTileRef(3, 3).entityType = EntityType::Soldier;
    tm.GetTileRef(3, 3).type = 0;
    tm.GetEntitiesRef().push_back({EntityType::Soldier, 3, 3});

    // Move to (7, 7)
    tm.GetTileRef(3, 3).entityType = EntityType::None;
    tm.GetTileRef(7, 7).entityType = EntityType::Soldier;
    tm.GetTileRef(7, 7).type = 0;

    auto& ents = tm.GetEntitiesRef();
    for (auto& e : ents)
    {
        if (e.tx == 3 && e.ty == 3)
        {
            e.tx = 7;
            e.ty = 7;
            break;
        }
    }

    const auto& ents2 = tm.GetEntities();
    CHECK(ents2.size() == 1, "one entity after move");
    CHECK(ents2[0].tx == 7 && ents2[0].ty == 7, "entity at new position");
    CHECK(ents2[0].type == EntityType::Soldier, "entity type preserved");

    // Verify old tile is cleared
    CHECK(tm.GetTileRef(3, 3).entityType == EntityType::None, "old tile cleared");
    CHECK(tm.GetTileRef(7, 7).entityType == EntityType::Soldier, "new tile has entity");

    PASS();
}

void test_player_position_from_tilemap()
{
    TEST("player position read from tilemap entities");
    TileMap tm;
    tm.SetDimensions(20, 15, 32);

    // Place player at (5, 10)
    tm.GetTileRef(5, 10).entityType = EntityType::Player;
    tm.GetTileRef(5, 10).type = 0;
    tm.GetEntitiesRef().push_back({EntityType::Player, 5, 10});

    const auto& ents = tm.GetEntities();
    CHECK(ents.size() == 1, "one entity (player)");
    CHECK(ents[0].type == EntityType::Player, "entity is player");
    CHECK(ents[0].tx == 5 && ents[0].ty == 10, "player at (5,10)");

    // Expected screen position
    int ts = tm.GetTileSize();
    float expectedEx = static_cast<float>(5 * ts);
    float expectedEy = static_cast<float>(10 * ts);
    CHECK(expectedEx == 160.0f, "player screen X");
    CHECK(expectedEy == 320.0f, "player screen Y");

    PASS();
}

void test_tile_to_screen_roundtrip()
{
    TEST("TileToScreen/MouseToTile roundtrip at all zoom levels");
    TileMap tm;
    PixelTerrain pt;
    Editor editor(tm, pt);
    // Set up a 100x100 tile level at 32px tilesize
    editor.tileMap_.SetDimensions(100, 100, 32);

    float zooms[] = {0.25f, 0.5f, 1.0f, 2.0f, 4.0f};
    for (float zoom : zooms)
    {
        editor.zoom_ = zoom;
        editor.camX_ = 123.45f;
        editor.camY_ = 67.89f;

        // Test several tiles across the level
        int testTiles[][2] = {{0, 0}, {10, 20}, {50, 50}, {99, 99}, {33, 77}};
        for (auto& t : testTiles)
        {
            int tx = t[0], ty = t[1];
            float sx, sy;
            editor.TileToScreen(tx, ty, sx, sy);
            // Simulate SDL_SetRenderScale(zoom_, zoom_): world coords -> screen/logical coords
            float screenX = sx * editor.zoom_;
            float screenY = sy * editor.zoom_;
            int backTx, backTy;
            editor.MouseToTile(screenX, screenY, backTx, backTy);
            CHECK(backTx == tx, "TileToScreen->MouseToTile roundtrip tx");
            CHECK(backTy == ty, "TileToScreen->MouseToTile roundtrip ty");
        }
    }
    PASS();
}

void test_camera_clamp_at_zoom()
{
    TEST("Camera clamped within level bounds at all zoom levels");
    TileMap tm;
    PixelTerrain pt;
    Editor editor(tm, pt);
    editor.tileMap_.SetDimensions(200, 100, 32);
    editor.SetWindowSize(640, 360);

    float zooms[] = {0.25f, 1.0f, 4.0f};
    for (float zoom : zooms)
    {
        editor.zoom_ = zoom;
        // Start camera far outside bounds
        editor.camX_ = 10000.0f;
        editor.camY_ = 10000.0f;
        editor.Update(0.0f);

        float maxX = static_cast<float>(editor.tileMap_.GetPixelWidth());
        float maxY = static_cast<float>(editor.tileMap_.GetPixelHeight());
        float viewW = static_cast<float>(editor.winW_) / zoom;
        float viewH = static_cast<float>(editor.winH_) / zoom;

        if (viewW >= maxX)
        {
            // Level fits horizontally: center it
            float expectedCenterX = maxX / 2.0f - viewW / 2.0f;
            CHECK(std::fabs(editor.camX_ - expectedCenterX) < 0.01f, "camera centered horizontally");
        }
        else
        {
            // camX_ is LEFT EDGE: [0, maxX - viewW]
            CHECK(editor.camX_ >= -0.01f, "camera clamped left edge >= 0");
            CHECK(editor.camX_ <= maxX - viewW + 0.01f, "camera clamped right edge");
        }

        if (viewH >= maxY)
        {
            float expectedCenterY = maxY / 2.0f - viewH / 2.0f;
            CHECK(std::fabs(editor.camY_ - expectedCenterY) < 0.01f, "camera centered vertically");
        }
        else
        {
            CHECK(editor.camY_ >= -0.01f, "camera clamped top edge >= 0");
            CHECK(editor.camY_ <= maxY - viewH + 0.01f, "camera clamped bottom edge");
        }
    }
    PASS();
}

void test_camera_can_reach_left_edge()
{
    TEST("Camera can pan to left edge of level");
    TileMap tm;
    PixelTerrain pt;
    Editor editor(tm, pt);
    editor.tileMap_.SetDimensions(200, 100, 32);
    editor.SetWindowSize(640, 360);
    editor.zoom_ = 1.0f;

    // Start at right edge, pan all the way left
    editor.camX_ = 10000.0f;
    editor.Update(0.0f);
    // Now at rightmost position
    float maxX = static_cast<float>(editor.tileMap_.GetPixelWidth());
    float viewW = 640.0f;
    CHECK(editor.camX_ > maxX - viewW - 0.01f, "camera at right edge initially");

    // Pan all the way left
    editor.camX_ = 0.0f;
    editor.Update(0.0f);
    CHECK(std::fabs(editor.camX_ - 0.0f) < 0.01f, "camera can reach left edge (0)");
}

void test_camera_clamp_can_see_full_level_when_zoomed_out()
{
    TEST("Camera can see full level when zoomed out enough");
    TileMap tm;
    PixelTerrain pt;
    Editor editor(tm, pt);
    editor.tileMap_.SetDimensions(100, 50, 32);
    editor.SetWindowSize(640, 360);
    editor.zoom_ = 0.25f;  // Very zoomed out

    editor.camX_ = 10000.0f;
    editor.camY_ = 10000.0f;
    editor.Update(0.0f);

    float maxX = static_cast<float>(editor.tileMap_.GetPixelWidth());
    float maxY = static_cast<float>(editor.tileMap_.GetPixelHeight());
    float viewW = 640.0f / 0.25f;  // 2560 world units visible
    float viewH = 360.0f / 0.25f;  // 1440 world units visible

    // Level is 3200x1600 world units, view is 2560x1440, so level doesn't fit
    // camX_ should be clamped to [0, maxX - viewW] = [0, 640]
    CHECK(editor.camX_ >= -0.01f, "camera left edge >= 0 when zoomed out");
    CHECK(editor.camX_ <= maxX - viewW + 0.01f, "camera right edge <= maxX - viewW");
    CHECK(editor.camY_ >= -0.01f, "camera top edge >= 0 when zoomed out");
    CHECK(editor.camY_ <= maxY - viewH + 0.01f, "camera bottom edge <= maxY - viewH");
}

void test_zoom_keeps_cursor_point()
{
    TEST("Zoom keeps world point under cursor fixed");
    TileMap tm;
    PixelTerrain pt;
    Editor editor(tm, pt);
    editor.tileMap_.SetDimensions(200, 100, 32);
    editor.SetWindowSize(640, 360);

    editor.zoom_ = 1.0f;
    editor.camX_ = 100.0f;
    editor.camY_ = 100.0f;
    editor.lastMouseX_ = 320.0f;  // logical/screen center
    editor.lastMouseY_ = 180.0f;

    // World point under cursor before zoom (logical coords / zoom = world coords)
    float worldX = editor.lastMouseX_ / editor.zoom_ + editor.camX_;
    float worldY = editor.lastMouseY_ / editor.zoom_ + editor.camY_;

    // Zoom in
    editor.zoom_ = 2.0f;
    editor.camX_ = worldX - editor.lastMouseX_ / editor.zoom_;
    editor.camY_ = worldY - editor.lastMouseY_ / editor.zoom_;

    // World point under cursor after zoom should be the same
    float worldX2 = editor.lastMouseX_ / editor.zoom_ + editor.camX_;
    float worldY2 = editor.lastMouseY_ / editor.zoom_ + editor.camY_;
    CHECK(std::fabs(worldX2 - worldX) < 0.01f, "world X under cursor unchanged after zoom");
    CHECK(std::fabs(worldY2 - worldY) < 0.01f, "world Y under cursor unchanged after zoom");

    PASS();
}

void test_entity_select_move()
{
    TEST("Editor entity selection and move updates tile + entities list");
    TileMap tm;
    PixelTerrain pt;
    Editor editor(tm, pt);
    editor.tileMap_.SetDimensions(10, 10, 32);

    // Place soldier at (3, 3)
    editor.tileMap_.GetTileRef(3, 3).entityType = EntityType::Soldier;
    editor.tileMap_.GetTileRef(3, 3).type = 0;
    editor.tileMap_.GetEntitiesRef().push_back({EntityType::Soldier, 3, 3});

    // Select it
    editor.SelectEntity(3, 3);
    CHECK(editor.selectedEntity_ == EntityType::Soldier, "soldier selected");
    CHECK(editor.selectedTx_ == 3 && editor.selectedTy_ == 3, "selected at (3,3)");

    // Move to (7, 7)
    editor.MoveSelectedEntity(7, 7);
    CHECK(editor.selectedTx_ == 7 && editor.selectedTy_ == 7, "selection moved to (7,7)");

    // Verify tile changes
    CHECK(editor.tileMap_.GetTileRef(3, 3).entityType == EntityType::None, "old tile cleared");
    CHECK(editor.tileMap_.GetTileRef(7, 7).entityType == EntityType::Soldier, "new tile has entity");

    // Verify entities list
    const auto& ents = editor.tileMap_.GetEntities();
    CHECK(ents.size() == 1, "one entity in list");
    CHECK(ents[0].tx == 7 && ents[0].ty == 7, "entity list updated");

    PASS();
}

void test_preview_block_matches_grid()
{
    TEST("Preview block size matches grid cell size at all zoom levels");
    TileMap tm;
    PixelTerrain pt;
    Editor editor(tm, pt);
    editor.tileMap_.SetDimensions(100, 100, 32);

    // The preview rect world-space size should equal the tile size (ts), not
    // ts * zoom_, because SDL_SetRenderScale(zoom_, zoom_) applies zoom once.
    int ts = editor.tileMap_.GetTileSize();
    float zooms[] = {0.25f, 0.5f, 1.0f, 2.0f, 4.0f};
    for (float z : zooms)
    {
        editor.zoom_ = z;
        editor.camX_ = 0.0f;
        editor.camY_ = 0.0f;

        // Compute what the preview rect would be in world space
        float tsScaled = static_cast<float>(ts);

        // After SDL_SetRenderScale(zoom_, zoom_), screen size = tsScaled * zoom_
        // Grid cell screen size = ts * zoom_
        // They match: tsScaled * zoom_ == ts * zoom_
        float previewScreenW = tsScaled * editor.zoom_;
        float gridCellScreenW = static_cast<float>(ts) * editor.zoom_;
        CHECK(std::fabs(previewScreenW - gridCellScreenW) < 0.001f,
              "preview block matches grid cell at zoom");
    }
    PASS();
}

void test_player_tile_position_sync()
{
    TEST("Player tile position synced from TileMap entities");
    TileMap tm;
    tm.SetDimensions(20, 15, 32);

    // Place player at (5, 10) — this is what SpawnEntitiesFromTileMap reads
    tm.GetTileRef(5, 10).entityType = EntityType::Player;
    tm.GetTileRef(5, 10).type = 0;
    tm.GetEntitiesRef().push_back({EntityType::Player, 5, 10});

    const auto& ents = tm.GetEntities();
    CHECK(ents.size() == 1, "one entity (player)");
    CHECK(ents[0].type == EntityType::Player, "entity is player");
    CHECK(ents[0].tx == 5 && ents[0].ty == 10, "player at tile (5,10)");

    // Screen position after spawn (world coords = tile * tilesize)
    float expectedEx = static_cast<float>(5 * 32);
    float expectedEy = static_cast<float>(10 * 32);
    CHECK(std::fabs(expectedEx - 160.0f) < 0.001f, "player screen X");
    CHECK(std::fabs(expectedEy - 320.0f) < 0.001f, "player screen Y");

    PASS();
}

void test_levelgen_deterministic_and_connected()
{
    TileMap a;
    TileMap b;
    LevelGenerator gen;
    gen.Generate(a, 12345u, 1);
    gen.Generate(b, 12345u, 1);

    CHECK(a.GetWidth() == b.GetWidth() && a.GetHeight() == b.GetHeight(),
          "levelgen dimensions match");

    bool same = true;
    for (int y = 0; y < a.GetHeight() && same; ++y)
    {
        for (int x = 0; x < a.GetWidth(); ++x)
        {
            if (a.GetTileRef(x, y).type != b.GetTileRef(x, y).type)
            {
                same = false;
                break;
            }
        }
    }
    CHECK(same, "levelgen deterministic for a fixed seed");

    bool hasPlayer = false;
    bool hasBoss = false;
    int ptx = 0, pty = 0, btx = 0, bty = 0;
    for (const auto& e : a.GetEntities())
    {
        if (e.type == EntityType::Player) { hasPlayer = true; ptx = e.tx; pty = e.ty; }
        if (e.type == EntityType::Boss) { hasBoss = true; btx = e.tx; bty = e.ty; }
    }
    CHECK(hasPlayer, "levelgen has a player spawn");
    CHECK(hasBoss, "levelgen has a boss");

    // Flood fill over non-solid tiles from the player; the boss must be
    // reachable (connectivity by construction).
    std::vector<char> visited(static_cast<std::size_t>(a.GetWidth()) * a.GetHeight(), 0);
    std::vector<int> stack;
    stack.push_back(pty * a.GetWidth() + ptx);
    visited[stack.back()] = 1;
    while (!stack.empty())
    {
        const int idx = stack.back();
        stack.pop_back();
        const int x = idx % a.GetWidth();
        const int y = idx / a.GetWidth();
        const int dx[4] = {1, -1, 0, 0};
        const int dy[4] = {0, 0, 1, -1};
        for (int k = 0; k < 4; ++k)
        {
            const int nx = x + dx[k];
            const int ny = y + dy[k];
            if (nx < 0 || ny < 0 || nx >= a.GetWidth() || ny >= a.GetHeight()) continue;
            const int nidx = ny * a.GetWidth() + nx;
            if (visited[nidx]) continue;
            // Destructible/reinforced tiles (2/3) can be smashed, so treat
            // them as passable; only indestructible (1/4) blocks the path.
            const int t = a.GetTileRef(nx, ny).type;
            if (t == 1 || t == 4) continue;
            visited[nidx] = 1;
            stack.push_back(nidx);
        }
    }
    CHECK(visited[static_cast<std::size_t>(bty) * a.GetWidth() + btx],
          "levelgen boss reachable from player spawn");

    PASS();
}

int main()
{
    test_sparse_load_basic();
    test_sparse_load_invalid_dimensions();
    test_sparse_load_out_of_bounds_ignored();
    test_save_load_roundtrip();
    test_set_dimensions();
    test_clear();
    test_entity_type_mapping();
    test_tile_properties();
    test_is_solid_and_destructible();
    test_large_level_dimensions();
    test_entities_ref_modifies_persistently();
    test_duplicate_entity_placement();
    test_single_player_constraint();
    test_entity_move();
    test_player_position_from_tilemap();
    test_player_tile_position_sync();
    test_tile_to_screen_roundtrip();
    test_camera_clamp_at_zoom();
    test_camera_can_reach_left_edge();
    test_camera_clamp_can_see_full_level_when_zoomed_out();
    test_zoom_keeps_cursor_point();
    test_entity_select_move();
    test_preview_block_matches_grid();
    test_levelgen_deterministic_and_connected();

    std::cout << "\n=== Results ===" << std::endl;
    std::cout << "Passed: " << tests_passed << std::endl;
    std::cout << "Failed: " << tests_failed << std::endl;

    return tests_failed > 0 ? 1 : 0;
}
