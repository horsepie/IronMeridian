#include "editor.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <sstream>

Editor::Editor(TileMap& tileMap, PixelTerrain& terrain)
    : tileMap_(tileMap), terrain_(terrain), renderer_(nullptr), font_(nullptr),
      winW_(640), winH_(360)
{
}

void Editor::SetRenderContext(SDL_Renderer* renderer, TTF_Font* font)
{
    renderer_ = renderer;
    font_ = font;
}

void Editor::SetWindowSize(int w, int h)
{
    winW_ = w;
    winH_ = h;
}

void Editor::SetEditing(bool editing)
{
    editing_ = editing;
    if (editing)
    {
        // Center camera on level
        camX_ = static_cast<float>(tileMap_.GetPixelWidth()) / 2.0f;
        camY_ = static_cast<float>(tileMap_.GetPixelHeight()) / 2.0f;
    }
}

bool Editor::HandleEvent(const SDL_Event& event)
{
    if (!editing_)
        return false;

    if (event.type == SDL_EVENT_KEY_DOWN)
    {
        // Brush type: 0-4
        if (event.key.key == SDLK_0) { brushType_ = 0; brushEntity_ = EntityType::None; return true; }
        if (event.key.key == SDLK_1) { brushType_ = 1; brushEntity_ = EntityType::None; return true; }
        if (event.key.key == SDLK_2) { brushType_ = 2; brushEntity_ = EntityType::None; return true; }
        if (event.key.key == SDLK_3) { brushType_ = 3; brushEntity_ = EntityType::None; return true; }
        if (event.key.key == SDLK_4) { brushType_ = 4; brushEntity_ = EntityType::None; return true; }

        // Tool: TAB cycles
        if (event.key.key == SDLK_TAB)
        {
            tool_ = static_cast<Tool>((static_cast<int>(tool_) + 1) % 5);
            return true;
        }

        // Grid toggle
        if (event.key.key == SDLK_G)
        {
            showGrid_ = !showGrid_;
            return true;
        }

        // Entity brushes
        if (event.key.key == SDLK_Q) { brushType_ = 0; brushEntity_ = EntityType::Player; return true; }
        if (event.key.key == SDLK_W) { brushType_ = 0; brushEntity_ = EntityType::Soldier; return true; }
        if (event.key.key == SDLK_E) { brushType_ = 0; brushEntity_ = EntityType::Turret; return true; }
        if (event.key.key == SDLK_R) { brushType_ = 0; brushEntity_ = EntityType::Drone; return true; }
        if (event.key.key == SDLK_T) { brushType_ = 0; brushEntity_ = EntityType::Tank; return true; }
        if (event.key.key == SDLK_Y) { brushType_ = 0; brushEntity_ = EntityType::Boss; return true; }
        if (event.key.key == SDLK_U) { brushType_ = 0; brushEntity_ = EntityType::Health; return true; }
        if (event.key.key == SDLK_I) { brushType_ = 0; brushEntity_ = EntityType::Ammo; return true; }
        if (event.key.key == SDLK_O) { brushType_ = 0; brushEntity_ = EntityType::Power; return true; }

        // Save / load
        if (event.key.key == SDLK_S)
        {
            SaveLevel("assets/levels/level1.lvl");
            return true;
        }
        if (event.key.key == SDLK_L)
        {
            LoadLevel("assets/levels/level1.lvl");
            return true;
        }

        // Undo / redo
        if (event.key.key == SDLK_Z)
        {
            Undo();
            return true;
        }
        if (event.key.key == SDLK_Y && !(event.key.mod & SDL_KMOD_SHIFT))
        {
            Redo();
            return true;
        }

        // WASD / arrow keys pan the camera in world pixels.
        const float panSpeed = 100.0f;
        if (event.key.key == SDLK_LEFT  || event.key.key == SDLK_A) camX_ -= panSpeed;
        if (event.key.key == SDLK_RIGHT || event.key.key == SDLK_D) camX_ += panSpeed;
        if (event.key.key == SDLK_UP    || event.key.key == SDLK_W) camY_ -= panSpeed;
        if (event.key.key == SDLK_DOWN  || event.key.key == SDLK_S) camY_ += panSpeed;
        if (event.key.key == SDLK_LEFT || event.key.key == SDLK_RIGHT ||
            event.key.key == SDLK_UP   || event.key.key == SDLK_DOWN ||
            event.key.key == SDLK_A    || event.key.key == SDLK_D    ||
            event.key.key == SDLK_W    || event.key.key == SDLK_S)
        {
            Update(0.0f);
            return true;
        }
    }
    else if (event.type == SDL_EVENT_MOUSE_MOTION)
    {
        // Only handle hover tracking when no buttons are pressed. Drag events
        // (left/middle/right button down) are handled below so right-drag pan
        // and left-drag paint/reach their respective handlers.
        if (event.motion.state & (SDL_BUTTON_LMASK | SDL_BUTTON_RMASK | SDL_BUTTON_MMASK))
        {
            return false;
        }

        SDL_Event ev = event;
        SDL_ConvertEventToRenderCoordinates(renderer_, &ev);
        lastMouseX_ = ev.motion.x;
        lastMouseY_ = ev.motion.y;
        float mx = ev.motion.x;
        float my = ev.motion.y;

        // Sidebar is roughly the right 220px
        if (mx > static_cast<float>(winW_) - 220.0f)
        {
            mouseInCanvas_ = false;
        }
        else
        {
            mouseInCanvas_ = true;
            MouseToTile(mx, my, hoverTx_, hoverTy_);
        }
        return true;
    }
    else if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
    {
        if (event.button.button == SDL_BUTTON_LEFT && mouseInCanvas_)
        {
            SDL_Event ev = event;
            SDL_ConvertEventToRenderCoordinates(renderer_, &ev);
            int tx, ty;
            MouseToTile(ev.button.x, ev.button.y, tx, ty);
            if (tx >= 0 && tx < tileMap_.GetWidth() && ty >= 0 && ty < tileMap_.GetHeight())
            {
                // Check if clicking on an entity → select it
                bool clickedEntity = false;
                for (const auto& e : tileMap_.GetEntities())
                {
                    if (e.tx == tx && e.ty == ty)
                    {
                        SelectEntity(tx, ty);
                        clickedEntity = true;
                        break;
                    }
                }

                if (!clickedEntity)
                {
                    ClearSelection();
                    if (tool_ == Tool::PlaceEntity || tool_ == Tool::RemoveEntity)
                    {
                        SetEntityCmd(tx, ty,
                            (tool_ == Tool::PlaceEntity) ? brushEntity_ : EntityType::None);
                    }
                    else if (tool_ == Tool::Erase)
                    {
                        SetTileCmd(tx, ty, 0);
                        SetEntityCmd(tx, ty, EntityType::None);
                    }
                    else // Paint
                    {
                        SetTileCmd(tx, ty, brushType_);
                        if (brushEntity_ != EntityType::None)
                            SetEntityCmd(tx, ty, brushEntity_);
                        else
                            SetEntityCmd(tx, ty, EntityType::None);
                    }
                }
            }
            return true;
        }
        else if (event.button.button == SDL_BUTTON_RIGHT && mouseInCanvas_)
        {
            // Right-click = erase
            SDL_Event ev = event;
            SDL_ConvertEventToRenderCoordinates(renderer_, &ev);
            int tx, ty;
            MouseToTile(ev.button.x, ev.button.y, tx, ty);
            if (tx >= 0 && tx < tileMap_.GetWidth() && ty >= 0 && ty < tileMap_.GetHeight())
            {
                ClearSelection();
                SetTileCmd(tx, ty, 0);
                SetEntityCmd(tx, ty, EntityType::None);
            }
            return true;
        }
    }
    else if (event.type == SDL_EVENT_MOUSE_WHEEL)
    {
        if (mouseInCanvas_)
        {
            // Zoom toward mouse cursor: keep world point under mouse fixed.
            // lastMouseX_/lastMouseY_ are logical render coordinates. Un-scale
            // them by dividing by zoom_ to get world coordinates.
            float worldX = lastMouseX_ / zoom_ + camX_;
            float worldY = lastMouseY_ / zoom_ + camY_;

            float zoomDelta = event.wheel.y > 0 ? 0.1f : -0.1f;
            float newZoom = zoom_ + zoomDelta;
            if (newZoom < 0.25f) newZoom = 0.25f;
            if (newZoom > 4.0f) newZoom = 4.0f;
            zoom_ = newZoom;

            camX_ = worldX - lastMouseX_ / zoom_;
            camY_ = worldY - lastMouseY_ / zoom_;

            // Re-clamp camera to level bounds at new zoom.
            Update(0.0f);
            return true;
        }
    }
    else if (event.type == SDL_EVENT_MOUSE_MOTION && event.motion.state & SDL_BUTTON_LMASK)
    {
        if (mouseInCanvas_)
        {
            SDL_Event ev = event;
            SDL_ConvertEventToRenderCoordinates(renderer_, &ev);
            int tx, ty;
            MouseToTile(ev.motion.x, ev.motion.y, tx, ty);
            if (tx >= 0 && tx < tileMap_.GetWidth() && ty >= 0 && ty < tileMap_.GetHeight())
            {
                // If an entity is selected, drag it instead of painting
                if (selectedEntity_ != EntityType::None &&
                    (selectedTx_ != tx || selectedTy_ != ty))
                {
                    MoveSelectedEntity(tx, ty);
                }
                else
                {
                    ClearSelection();
                    if (tool_ == Tool::PlaceEntity || tool_ == Tool::RemoveEntity)
                    {
                        SetEntityCmd(tx, ty,
                            (tool_ == Tool::PlaceEntity) ? brushEntity_ : EntityType::None);
                    }
                    else if (tool_ == Tool::Erase)
                    {
                        SetTileCmd(tx, ty, 0);
                        SetEntityCmd(tx, ty, EntityType::None);
                    }
                    else // Paint
                    {
                        SetTileCmd(tx, ty, brushType_);
                        if (brushEntity_ != EntityType::None)
                            SetEntityCmd(tx, ty, brushEntity_);
                        else
                            SetEntityCmd(tx, ty, EntityType::None);
                    }
                }
            }
        }
    }
    else if (event.type == SDL_EVENT_MOUSE_MOTION && event.motion.state & SDL_BUTTON_RMASK)
    {
        // Drag to pan camera. Convert motion to logical coords first, then
        // divide by zoom so 1 logical pixel moves consistently at any zoom.
        SDL_Event ev = event;
        SDL_ConvertEventToRenderCoordinates(renderer_, &ev);
        camX_ -= ev.motion.xrel / zoom_;
        camY_ -= ev.motion.yrel / zoom_;
        return true;
    }

    return false;
}

void Editor::Update(float deltaTime)
{
    (void)deltaTime;
    // Clamp camera to level bounds with margin so you can't pan into empty space
    float maxX = static_cast<float>(tileMap_.GetPixelWidth());
    float maxY = static_cast<float>(tileMap_.GetPixelHeight());
    float viewW = static_cast<float>(winW_) / zoom_;
    float viewH = static_cast<float>(winH_) / zoom_;

    if (viewW >= maxX)
        camX_ = maxX / 2.0f - viewW / 2.0f;  // Center level horizontally when it fits
    else
    {
        if (camX_ < 0.0f) camX_ = 0.0f;                      // Left edge at level start
        if (camX_ > maxX - viewW) camX_ = maxX - viewW;      // Right edge at level end
    }

    if (viewH >= maxY)
        camY_ = maxY / 2.0f - viewH / 2.0f;  // Center level vertically when it fits
    else
    {
        if (camY_ < 0.0f) camY_ = 0.0f;                      // Top edge at level start
        if (camY_ > maxY - viewH) camY_ = maxY - viewH;      // Bottom edge at level end
    }
}

void Editor::MouseToTile(float mx, float my, int& tx, int& ty) const
{
    // mx/my are logical render coordinates from SDL_ConvertEventToRenderCoordinates.
    // SDL_SetRenderScale(zoom_, zoom_) scales all drawing, so un-scale mouse
    // coords before converting to world/tile space.
    float worldX = mx / zoom_ + camX_;
    float worldY = my / zoom_ + camY_;
    int ts = tileMap_.GetTileSize();
    tx = static_cast<int>(worldX / ts);
    ty = static_cast<int>(worldY / ts);
}

void Editor::TileToScreen(int tx, int ty, float& sx, float& sy) const
{
    int ts = tileMap_.GetTileSize();
    // Return world-space coords; SDL_SetRenderScale applies zoom once.
    sx = static_cast<float>(tx * ts) - camX_;
    sy = static_cast<float>(ty * ts) - camY_;
}

bool Editor::TileVisible(int tx, int ty) const
{
    int ts = tileMap_.GetTileSize();
    float sx, sy;
    TileToScreen(tx, ty, sx, sy);
    float tsScaled = static_cast<float>(ts);
    // Compare against world-space view bounds (winW_/zoom_ etc.).
    float viewW = static_cast<float>(winW_) / zoom_;
    float viewH = static_cast<float>(winH_) / zoom_;
    return sx + tsScaled > 0.0f && sx < viewW &&
           sy + tsScaled > 0.0f && sy < viewH;
}

void Editor::SetTileCmd(int tx, int ty, int type, bool pushUndo)
{
    Tile& t = tileMap_.GetTileRef(tx, ty);
    int oldType = t.type;
    if (oldType == type) return;

    if (pushUndo)
    {
        Command cmd;
        cmd.type = Command::Type::SetTile;
        cmd.tx = tx;
        cmd.ty = ty;
        cmd.oldTileType = oldType;
        cmd.newTileType = type;
        PushUndo(cmd);
    }

    t.type = type;
    switch (type)
    {
        case 1: t.hp = 5; t.maxHp = 5; t.hardness = 255; break;
        case 2: t.hp = 3; t.maxHp = 3; t.hardness = 1; break;
        case 3: t.hp = 5; t.maxHp = 5; t.hardness = 2; break;
        case 4: t.hp = 5; t.maxHp = 5; t.hardness = 255; break;
        default: t.type = 0; t.hp = 0; t.maxHp = 0; t.hardness = 0; break;
    }

    // Rebuild terrain texture so painted tiles are immediately visible.
    // Collapse is skipped so intentionally placed floating terrain survives.
    terrain_.InitFromTileMap(tileMap_, renderer_, 2, false);
}

void Editor::SetEntityCmd(int tx, int ty, EntityType type, bool pushUndo)
{
    Tile& t = tileMap_.GetTileRef(tx, ty);
    EntityType oldEntity = t.entityType;
    if (oldEntity == type) return;

    // Force exactly one player: placing a player removes any existing one.
    if (type == EntityType::Player)
    {
        for (auto& e : tileMap_.GetEntitiesRef())
        {
            if (e.type == EntityType::Player)
            {
                e.type = EntityType::None;
                Tile& oldPlayerTile = tileMap_.GetTileRef(e.tx, e.ty);
                oldPlayerTile.entityType = EntityType::None;
                break;
            }
        }
    }

    if (pushUndo)
    {
        Command cmd;
        cmd.type = Command::Type::SetEntity;
        cmd.tx = tx;
        cmd.ty = ty;
        cmd.oldEntity = oldEntity;
        cmd.newEntity = type;
        PushUndo(cmd);
    }

    t.entityType = type;
    if (type != EntityType::None)
    {
        // Add to entities list if not already there
        bool found = false;
        for (auto& e : tileMap_.GetEntitiesRef())
        {
            if (e.tx == tx && e.ty == ty)
            {
                e.type = type;
                found = true;
                break;
            }
        }
        if (!found)
        {
            tileMap_.GetEntitiesRef().push_back({type, tx, ty});
        }
    }
    else
    {
        // Remove from entities list
        auto& ents = tileMap_.GetEntitiesRef();
    ents.erase(std::remove_if(ents.begin(), ents.end(),
        [tx, ty](const TileMap::EntitySpawn& e) { return e.tx == tx && e.ty == ty; }),
        ents.end());
    }
}

void Editor::SelectEntity(int tx, int ty)
{
    // Find entity at this tile
    for (const auto& e : tileMap_.GetEntities())
    {
        if (e.tx == tx && e.ty == ty)
        {
            selectedEntity_ = e.type;
            selectedTx_ = tx;
            selectedTy_ = ty;
            brushEntity_ = e.type;
            brushType_ = 0;
            isDragging_ = false;
            return;
        }
    }
    // No entity here — clear selection
    ClearSelection();
}

void Editor::MoveSelectedEntity(int tx, int ty)
{
    if (selectedEntity_ == EntityType::None || selectedTx_ < 0 || selectedTy_ < 0)
        return;

    // Clear old position
    Tile& oldTile = tileMap_.GetTileRef(selectedTx_, selectedTy_);
    oldTile.entityType = EntityType::None;

    // Remove old from entities list
    auto& ents = tileMap_.GetEntitiesRef();
    for (auto& e : ents)
    {
        if (e.tx == selectedTx_ && e.ty == selectedTy_)
        {
            e.tx = tx;
            e.ty = ty;
            break;
        }
    }

    // Set new position
    Tile& newTile = tileMap_.GetTileRef(tx, ty);
    newTile.entityType = selectedEntity_;
    newTile.entityX = tx * tileMap_.GetTileSize();
    newTile.entityY = ty * tileMap_.GetTileSize();

    selectedTx_ = tx;
    selectedTy_ = ty;
}

void Editor::ClearSelection()
{
    selectedEntity_ = EntityType::None;
    selectedTx_ = -1;
    selectedTy_ = -1;
    brushEntity_ = EntityType::None;
    brushType_ = 1;
    isDragging_ = false;
}

void Editor::PushUndo(const Command& cmd)
{
    redoStack_.clear();
    undoStack_.push_back(cmd);
    while (static_cast<int>(undoStack_.size()) > kMaxUndo)
        undoStack_.pop_front();
}

void Editor::Undo()
{
    if (undoStack_.empty()) return;
    Command cmd = undoStack_.back();
    undoStack_.pop_back();

    Command inverse;
    inverse.type = cmd.type;
    inverse.tx = cmd.tx;
    inverse.ty = cmd.ty;

    if (cmd.type == Command::Type::SetTile)
    {
        inverse.oldTileType = cmd.newTileType;
        inverse.newTileType = cmd.oldTileType;
        SetTileCmd(cmd.tx, cmd.ty, cmd.oldTileType, false);
    }
    else
    {
        inverse.oldEntity = cmd.newEntity;
        inverse.newEntity = cmd.oldEntity;
        SetEntityCmd(cmd.tx, cmd.ty, cmd.oldEntity, false);
    }

    redoStack_.push_back(inverse);
}

void Editor::Redo()
{
    if (redoStack_.empty()) return;
    Command cmd = redoStack_.back();
    redoStack_.pop_back();

    if (cmd.type == Command::Type::SetTile)
    {
        SetTileCmd(cmd.tx, cmd.ty, cmd.newTileType, false);
    }
    else
    {
        SetEntityCmd(cmd.tx, cmd.ty, cmd.newEntity, false);
    }

    undoStack_.push_back(cmd);
}

void Editor::SaveLevel(const std::string& path)
{
    tileMap_.SaveToFile(path);
}

bool Editor::LoadLevel(const std::string& path)
{
    if (!tileMap_.LoadFromFileSparse(path))
        return false;
    terrain_.InitFromTileMap(tileMap_, renderer_, 2, false);
    undoStack_.clear();
    redoStack_.clear();
    return true;
}

void Editor::NewLevel(int width, int height, int tileSize)
{
    tileMap_.SetDimensions(width, height, tileSize);
    terrain_.InitFromTileMap(tileMap_, renderer_, 2, false);
    undoStack_.clear();
    redoStack_.clear();
}

void Editor::Render(float cameraX, float cameraY)
{
    (void)cameraX; (void)cameraY;
    if (!editing_) return;

    // Clear the frame so zooming doesn't leave ghosted frames behind.
    SDL_SetRenderScale(renderer_, 1.0f, 1.0f);
    SDL_SetRenderDrawColor(renderer_, 18, 22, 30, 255);
    SDL_RenderClear(renderer_);

    // Save render scale
    float oldScaleX = 1.0f, oldScaleY = 1.0f;
    SDL_GetRenderScale(renderer_, &oldScaleX, &oldScaleY);

    // --- Render everything in world space under zoom scale ---
    SDL_SetRenderScale(renderer_, zoom_, zoom_);

    // Terrain — draw at world offset (no invZoom). SDL_SetRenderScale applies
    // zoom once, so terrain and grid/entity coordinates stay aligned at all
    // zoom levels.
    terrain_.Render(renderer_, camX_, camY_);

    // Grid overlay (subtle cyan, drawn in world space so it aligns with terrain)
    if (showGrid_)
    {
        int ts = tileMap_.GetTileSize();
        int tw = tileMap_.GetWidth();
        int th = tileMap_.GetHeight();
        int pw = tileMap_.GetPixelWidth();
        int ph = tileMap_.GetPixelHeight();

        SDL_SetRenderDrawColor(renderer_, 60, 120, 160, 200);
        for (int ty = 0; ty <= th; ++ty)
        {
            float sy = static_cast<float>(ty * ts) - camY_;
            SDL_RenderLine(renderer_, 0.0f, sy, static_cast<float>(pw), sy);
        }
        for (int tx = 0; tx <= tw; ++tx)
        {
            float sx = static_cast<float>(tx * ts) - camX_;
            SDL_RenderLine(renderer_, sx, 0.0f, sx, static_cast<float>(ph));
        }
    }

    // --- Render entities ---
    for (const auto& e : tileMap_.GetEntities())
    {
        float sx, sy;
        TileToScreen(e.tx, e.ty, sx, sy);
        int ts = tileMap_.GetTileSize();
        float tsScaled = static_cast<float>(ts) * zoom_;

        SDL_Color ec = {255, 255, 255, 255};
        switch (e.type)
        {
            case EntityType::Player: ec = {0, 255, 0, 255}; break;
            case EntityType::Soldier: ec = {255, 100, 60, 255}; break;
            case EntityType::Turret: ec = {180, 80, 80, 255}; break;
            case EntityType::Drone: ec = {200, 120, 200, 255}; break;
            case EntityType::Tank: ec = {120, 120, 140, 255}; break;
            case EntityType::Boss: ec = {200, 60, 220, 255}; break;
            case EntityType::Health: ec = {80, 220, 120, 255}; break;
            case EntityType::Ammo: ec = {80, 180, 255, 255}; break;
            case EntityType::Power: ec = {220, 100, 255, 255}; break;
            default: break;
        }

        bool isSelected = (selectedTx_ == e.tx && selectedTy_ == e.ty && selectedEntity_ == e.type);

        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer_, ec.r, ec.g, ec.b, isSelected ? 180 : 120);
        SDL_FRect er{sx, sy, tsScaled, tsScaled};
        SDL_RenderFillRect(renderer_, &er);
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE);

        SDL_SetRenderDrawColor(renderer_, ec.r, ec.g, ec.b, 255);
        float borderW = isSelected ? 3.0f : 2.0f;
        SDL_FRect eb{sx + borderW, sy + borderW, tsScaled - borderW * 2, tsScaled - borderW * 2};
        SDL_RenderRect(renderer_, &eb);

        // Player gets a thicker glow
        if (e.type == EntityType::Player)
        {
            SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer_, 0, 255, 0, 60);
            SDL_FRect glow{sx - 4.0f, sy - 4.0f, tsScaled + 8.0f, tsScaled + 8.0f};
            SDL_RenderFillRect(renderer_, &glow);
            SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE);
        }
    }

    // --- Render brush preview ---
    if (mouseInCanvas_ && hoverTx_ >= 0 && hoverTx_ < tileMap_.GetWidth() &&
        hoverTy_ >= 0 && hoverTy_ < tileMap_.GetHeight())
    {
        float sx, sy;
        TileToScreen(hoverTx_, hoverTy_, sx, sy);
        int ts = tileMap_.GetTileSize();
        float tsScaled = static_cast<float>(ts);  // world-space size; SDL_SetRenderScale applies zoom once

        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        if (brushEntity_ != EntityType::None)
        {
            SDL_SetRenderDrawColor(renderer_, 255, 255, 0, 80);
        }
        else if (brushType_ == 0)
        {
            SDL_SetRenderDrawColor(renderer_, 255, 255, 255, 40);
        }
        else
        {
            SDL_SetRenderDrawColor(renderer_, 255, 255, 255, 100);
        }
        SDL_FRect br{sx, sy, tsScaled, tsScaled};
        SDL_RenderFillRect(renderer_, &br);
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE);

        SDL_SetRenderDrawColor(renderer_, 255, 255, 255, 255);
        SDL_FRect bb{sx + 1, sy + 1, tsScaled - 2, tsScaled - 2};
        SDL_RenderRect(renderer_, &bb);
    }

    // Restore 1:1 scale for sidebar
    SDL_SetRenderScale(renderer_, oldScaleX, oldScaleY);

    // --- Render sidebar ---
    RenderSidebar();
}

void Editor::RenderSidebar()
{
    float sx = static_cast<float>(winW_) - 220.0f;
    SDL_SetRenderDrawColor(renderer_, 30, 30, 40, 255);
    SDL_FRect bg{sx, 0.0f, 220.0f, static_cast<float>(winH_)};
    SDL_RenderFillRect(renderer_, &bg);

    SDL_SetRenderDrawColor(renderer_, 80, 80, 100, 255);
    SDL_FRect border{sx, 0.0f, 2.0f, static_cast<float>(winH_)};
    SDL_RenderFillRect(renderer_, &border);

    float y = 8.0f;
    const float lineH = 16.0f;
    const float paletteH = 18.0f;
    const float bottomMargin = 24.0f;

    auto label = [&](const char* text)
    {
        if (y + lineH > static_cast<float>(winH_) - bottomMargin) return;
        RenderText(sx + 8.0f, y, text, {200, 200, 200, 255});
        y += lineH;
    };

    auto paletteSwatch = [&](const char* text, bool active, Uint8 r, Uint8 g, Uint8 b)
    {
        if (y + paletteH > static_cast<float>(winH_) - bottomMargin) return;
        SDL_SetRenderDrawColor(renderer_, r, g, b, 255);
        SDL_FRect sw{sx + 8.0f, y, 14.0f, 14.0f};
        SDL_RenderFillRect(renderer_, &sw);
        SDL_SetRenderDrawColor(renderer_, 255, 255, 255, 255);
        SDL_RenderRect(renderer_, &sw);
        if (active)
        {
            SDL_SetRenderDrawColor(renderer_, 255, 255, 255, 255);
            SDL_RenderRect(renderer_, &sw);
        }
        RenderText(sx + 26.0f, y - 1.0f, text, {255, 255, 255, 255});
        y += paletteH;
    };

    label("MAP EDITOR");
    y += 2.0f;
    label("Brush (0-4):");
    const char* typeNames[] = {"Empty", "Solid", "Destruct", "Reinforced", "Indestruct"};
    const Uint8 typeCol[5][3] = {
        {20, 20, 24}, {30, 48, 30}, {36, 40, 52}, {56, 84, 50}, {40, 60, 36}};
    for (int i = 0; i < 5; ++i)
    {
        bool active = (brushType_ == i && brushEntity_ == EntityType::None);
        paletteSwatch(typeNames[i], active, typeCol[i][0], typeCol[i][1], typeCol[i][2]);
    }
    y += 2.0f;

    label("Entities (Q-U):");
    const char* entNames[] = {"Player", "Soldier", "Turret", "Drone", "Tank", "Boss", "Health", "Ammo", "Power"};
    EntityType entTypes[] = {EntityType::Player, EntityType::Soldier, EntityType::Turret,
                             EntityType::Drone, EntityType::Tank, EntityType::Boss,
                             EntityType::Health, EntityType::Ammo, EntityType::Power};
    for (size_t i = 0; i < 9; ++i)
    {
        bool active = (brushEntity_ == entTypes[i]);
        paletteSwatch(entNames[i], active, 120, 120, 140);
    }
    y += 4.0f;

    label("Tool: TAB");
    const char* toolNames[] = {"Paint", "Erase", "Fill", "PlaceEnt", "RemoveEnt"};
    RenderText(sx + 8.0f, y, toolNames[static_cast<int>(tool_)], {255, 255, 255, 255});
    y += lineH + 2.0f;

    label("G: Grid toggle");
    label("S: Save level");
    label("L: Load level");
    label("Z/Y: Undo/Redo");
    y += 4.0f;

    label("Scroll: Zoom");
    label("R-Drag: Pan");
    y += 4.0f;

    char buf[64];
    std::snprintf(buf, sizeof(buf), "Level: %d x %d", tileMap_.GetWidth(), tileMap_.GetHeight());
    RenderText(sx + 8.0f, y, buf, {200, 200, 200, 255});
    y += lineH;
    std::snprintf(buf, sizeof(buf), "Undo: %zu / Redo: %zu", undoStack_.size(), redoStack_.size());
    RenderText(sx + 8.0f, y, buf, {200, 200, 200, 255});
}

void Editor::RenderText(float x, float y, const char* text, SDL_Color color)
{
#ifdef HAVE_SDL_TTF
    if (!font_) return;
    SDL_Surface* surface = TTF_RenderText_Blended(font_, text, 0, color);
    if (!surface) return;
    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer_, surface);
    if (!texture) { SDL_DestroySurface(surface); return; }
    SDL_FRect dst{x, y, static_cast<float>(surface->w), static_cast<float>(surface->h)};
    SDL_RenderTexture(renderer_, texture, nullptr, &dst);
    SDL_DestroyTexture(texture);
    SDL_DestroySurface(surface);
#else
    (void)x; (void)y; (void)text; (void)color;
#endif
}
