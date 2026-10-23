#pragma once

#include <SDL3/SDL.h>

#ifdef HAVE_SDL_TTF
#include <SDL3_ttf/SDL_ttf.h>
#endif

#include "tilemap.h"
#include "pixelterrain.h"
#include "entity.h"

#include <vector>
#include <string>
#include <deque>

class Editor
{
public:
    Editor(TileMap& tileMap, PixelTerrain& terrain);

    void SetEditing(bool editing);
    bool IsEditing() const { return editing_; }

    void SetRenderContext(SDL_Renderer* renderer, TTF_Font* font);
    void SetWindowSize(int w, int h);

    // Handle an SDL event. Returns true if the event was consumed by the editor.
    bool HandleEvent(const SDL_Event& event);

    void Update(float deltaTime);
    void Render(float cameraX, float cameraY);

    void SaveLevel(const std::string& path);
    bool LoadLevel(const std::string& path);

    // Create a blank level of the given size (in tiles).
    void NewLevel(int width, int height, int tileSize);

    int GetWidth() const { return tileMap_.GetWidth(); }
    int GetHeight() const { return tileMap_.GetHeight(); }

private:
    TileMap& tileMap_;
    PixelTerrain& terrain_;
    SDL_Renderer* renderer_;
    TTF_Font* font_;

    int winW_ = 640;
    int winH_ = 360;

    bool editing_ = false;

    // Brush / tool state
    int brushType_ = 1;          // 0=empty, 1=solid, 2=destructible, 3=reinforced, 4=indestructible
    EntityType brushEntity_ = EntityType::None;

    // Entity selection / drag state
    EntityType selectedEntity_ = EntityType::None;
    int selectedTx_ = -1;
    int selectedTy_ = -1;
    bool isDragging_ = false;

    enum class Tool
    {
        Paint,
        Erase,
        Fill,
        PlaceEntity,
        RemoveEntity
    };
    Tool tool_ = Tool::Paint;

    // Camera
    float camX_ = 0.0f;
    float camY_ = 0.0f;
    float zoom_ = 1.0f;

    bool showGrid_ = true;
    bool mouseInCanvas_ = false;
    int hoverTx_ = 0;
    int hoverTy_ = 0;
    float lastMouseX_ = 0.0f;
    float lastMouseY_ = 0.0f;

    // Undo/redo
    struct Command
    {
        enum class Type { SetTile, SetEntity };
        Type type;
        int tx = 0;
        int ty = 0;
        int oldTileType = 0;
        int newTileType = 0;
        EntityType oldEntity = EntityType::None;
        EntityType newEntity = EntityType::None;
    };
    std::deque<Command> undoStack_;
    std::deque<Command> redoStack_;
    static constexpr int kMaxUndo = 500;

    // Helpers
    void MouseToTile(float mx, float my, int& tx, int& ty) const;
    void TileToScreen(int tx, int ty, float& sx, float& sy) const;
    bool TileVisible(int tx, int ty) const;

    void SetTileCmd(int tx, int ty, int type, bool pushUndo = true);
    void SetEntityCmd(int tx, int ty, EntityType type, bool pushUndo = true);
    void SelectEntity(int tx, int ty);
    void MoveSelectedEntity(int tx, int ty);
    void ClearSelection();
    void PushUndo(const Command& cmd);
    void Undo();
    void Redo();

    void RenderTerrain();
    void RenderGrid();
    void RenderEntities();
    void RenderBrushPreview();
    void RenderSidebar();
    void RenderText(float x, float y, const char* text, SDL_Color color = {255, 255, 255, 255});
};
