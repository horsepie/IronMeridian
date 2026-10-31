#pragma once

struct PlayerInput
{
    float moveX = 0.0f;
    float moveY = 0.0f;
    float aimX = 0.0f;
    float aimY = 0.0f;
    bool firePrimary = false;
    bool fireSecondary = false;
    bool jump = false;
    bool dash = false;
    bool shield = false;
    int weaponSelect = 0; // 0 none, 1-3
    bool pause = false;
    bool hoover = false;  // held state: true while middle mouse is down
};
