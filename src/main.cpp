#include "raylib.h"
#include <stdlib.h>
#include <stdbool.h>
#include <math.h>

typedef enum { STATE_IDLE, STATE_RUN, STATE_RECHARGE, STATE_SHOT } PlayerState;
typedef enum { MENU_MAIN, MENU_SETTINGS, GAMEPLAY, GAME_OVER, GAME_EXIT } GameScreen;  // GAME_OVER нэмлээ
typedef enum { ZOMBIE_IDLE, ZOMBIE_RUN, ZOMBIE_BITE, ZOMBIE_HURT, ZOMBIE_DEAD } ZombieState;

typedef struct Zombie {
    Vector2 position;
    bool facingRight;
    bool active;
    int health;
    ZombieState state;
    
    Texture2D currentTexture;
    int maxFrames;
    int currentFrame;
    int framesCounter;
    int framesSpeed;
    Rectangle frameRec;
    
    float speed;
} Zombie;

#define MAX_ZOMBIES 10

int main() {
    const int screenWidth = 1000;
    const int screenHeight = 800;
    InitWindow(screenWidth, screenHeight, "Zombie Survival");
    SetTargetFPS(60);

    // ==== GAME MENU ====
    GameScreen screen = MENU_MAIN;
    int menuOption = 0;
    int settingsOption = 0;
    bool musicOn = true;
    bool sfxOn = true;

    // ==== PLAYER ====
    Vector2 player = {100, 400};
    float speed = 5.0f;
    bool facingRight = true;

    // ==== PLAYER HEALTH ====
    int playerHealth = 100;
    int playerMaxHealth = 100;
    float damageCooldown = 0.0f;        // секундын дараа дахиад damage авах боломжтой

    // ==== PLAYER ANIMATIONS ====
    Texture2D idleTexture     = LoadTexture("animation/Idle.png");
    Texture2D runTexture      = LoadTexture("animation/Run.png");
    Texture2D rechargeTexture = LoadTexture("animation/Recharge.png");
    Texture2D shotTexture     = LoadTexture("animation/Shot.png");

    int idleFrames = 6, runFrames = 10, rechargeFrames = 17, shotFrames = 4;
    Texture2D currentTexture = idleTexture;
    int maxFrames = idleFrames;
    int frameWidth = currentTexture.width / maxFrames;
    int frameHeight = currentTexture.height;
    int currentFrame = 0;
    int framesCounter = 0;
    int framesSpeed = 8;
    Rectangle frameRec = {0, 0, (float)frameWidth, (float)frameHeight};
    PlayerState playerState = STATE_IDLE;

    // ==== BULLET ====
    Vector2 bullet = {0, 0};
    bool bulletActive = false;
    float bulletSpeed = 10.0f;
    float bulletDir = 1.0f;
    int bulletAmmo = 5;
    bool shootReady = true;

    float playerScale = 2.5f;

    // ==== ZOMBIE ANIMATIONS ====
    Texture2D zIdleTexture   = LoadTexture("Zombie Man/Idle.png");
    Texture2D zRunTexture    = LoadTexture("Zombie Man/Run.png");
    Texture2D zBiteTexture   = LoadTexture("Zombie Man/Bite.png");
    Texture2D zHurtTexture   = LoadTexture("Zombie Man/Hurt.png");
    Texture2D zDeadTexture   = LoadTexture("Zombie Man/Dead.png");

    int zIdleFrames = 8, zRunFrames = 7, zBiteFrames = 11;
    int zHurtFrames = 3, zDeadFrames = 5;

    // ==== ZOMBIES ====
    Zombie zombies[MAX_ZOMBIES];
    for (int i = 0; i < MAX_ZOMBIES; i++) {
        zombies[i].active = false;
        zombies[i].health = 3;
        zombies[i].speed = 2.0f;
    }

    // Эхний zombie
    zombies[0].position = (Vector2){850, 380};
    zombies[0].facingRight = false;
    zombies[0].active = true;
    zombies[0].state = ZOMBIE_IDLE;
    zombies[0].currentTexture = zIdleTexture;
    zombies[0].maxFrames = zIdleFrames;
    zombies[0].currentFrame = 0;
    zombies[0].framesCounter = 0;
    zombies[0].framesSpeed = 8;
    zombies[0].frameRec = (Rectangle){0, 0, (float)zIdleTexture.width / zIdleFrames, (float)zIdleTexture.height};

    while (!WindowShouldClose()) {
        float deltaTime = GetFrameTime();   // damage cooldown-д хэрэгтэй

        BeginDrawing();
        ClearBackground(DARKGREEN);

        switch(screen) {

            case MENU_MAIN:
                // ... (өмнөх код хэвээр)
                DrawText("ZOMBIE SURVIVAL", screenWidth/2 - 200, 100, 40, GREEN);
                DrawText(menuOption == 0 ? "> Start Game" : "Start Game", screenWidth/2 - 100, 250, 30, WHITE);
                DrawText(menuOption == 1 ? "> Settings" : "Settings", screenWidth/2 - 100, 300, 30, WHITE);
                DrawText(menuOption == 2 ? "> Exit" : "Exit", screenWidth/2 - 100, 350, 30, WHITE);

                if (IsKeyPressed(KEY_DOWN)) menuOption = (menuOption + 1) % 3;
                if (IsKeyPressed(KEY_UP)) menuOption = (menuOption + 2) % 3;
                if (IsKeyPressed(KEY_ENTER)) {
                    if (menuOption == 0) { 
                        // Шинээр эхлэхэд health-ыг сэргээх
                        playerHealth = playerMaxHealth;
                        screen = GAMEPLAY; 
                    }
                    else if (menuOption == 1) screen = MENU_SETTINGS;
                    else if (menuOption == 2) screen = GAME_EXIT;
                }
                break;

            case MENU_SETTINGS:
                // ... (өмнөх код хэвээр)
                break;

            case GAMEPLAY: {
                bool moving = false;
                framesSpeed = (playerState == STATE_SHOT) ? 15 : (playerState == STATE_RECHARGE ? 10 : 8);

                // Damage cooldown бууруулах
                if (damageCooldown > 0) damageCooldown -= deltaTime;

                // Player Movement
                if (playerState != STATE_RECHARGE && playerState != STATE_SHOT) {
                    if (IsKeyDown(KEY_W)) { player.y -= speed; moving = true; }
                    if (IsKeyDown(KEY_S)) { player.y += speed; moving = true; }
                    if (IsKeyDown(KEY_A)) { player.x -= speed; moving = true; facingRight = false; }
                    if (IsKeyDown(KEY_D)) { player.x += speed; moving = true; facingRight = true; }
                }

                // Reload & Shoot (өмнөх код хэвээр)
                if (IsKeyPressed(KEY_R) && playerState != STATE_RECHARGE && playerState != STATE_SHOT) {
                    playerState = STATE_RECHARGE;
                    currentTexture = rechargeTexture;
                    maxFrames = rechargeFrames;
                    currentFrame = 0; framesCounter = 0;
                    shootReady = false;
                }

                if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && shootReady && !bulletActive && bulletAmmo > 0 && playerState != STATE_RECHARGE) {
                    playerState = STATE_SHOT;
                    currentTexture = shotTexture;
                    maxFrames = shotFrames;
                    currentFrame = 0; framesCounter = 0;
                    bullet.x = facingRight ? player.x + frameWidth*playerScale*0.65f : player.x + frameWidth*playerScale*0.5f;
                    bullet.y = player.y + frameHeight*playerScale*0.7f;
                    bulletDir = facingRight ? 1.0f : -1.0f;
                    bulletActive = true;
                    bulletAmmo--;
                    if (bulletAmmo <= 0) shootReady = false;
                }

                // Player State & Animation (өмнөх код хэвээр)
                if (playerState != STATE_RECHARGE && playerState != STATE_SHOT) {
                    if (moving) {
                        if (currentTexture.id != runTexture.id) {
                            currentTexture = runTexture;
                            maxFrames = runFrames;
                            currentFrame = 0; framesCounter = 0;
                        }
                        playerState = STATE_RUN;
                    } else {
                        if (currentTexture.id != idleTexture.id) {
                            currentTexture = idleTexture;
                            maxFrames = idleFrames;
                            currentFrame = 0; framesCounter = 0;
                        }
                        playerState = STATE_IDLE;
                    }
                }

                frameWidth  = currentTexture.width / maxFrames;
                frameHeight = currentTexture.height;
                frameRec.width  = (float)frameWidth;
                frameRec.height = (float)frameHeight;

                framesCounter++;
                if (framesCounter >= (60 / framesSpeed)) {
                    framesCounter = 0;
                    currentFrame = (currentFrame + 1) % maxFrames;
                    frameRec.x = (float)(currentFrame * frameWidth);
                }

                // Reload & Shot End (өмнөх код хэвээр)
                if (playerState == STATE_RECHARGE && currentFrame == maxFrames - 1) {
                    playerState = STATE_IDLE;
                    currentTexture = idleTexture;
                    maxFrames = idleFrames;
                    bulletAmmo = 5;
                    shootReady = true;
                    currentFrame = 0;
                }
                if (playerState == STATE_SHOT && currentFrame == maxFrames - 1) {
                    playerState = STATE_IDLE;
                    currentTexture = idleTexture;
                    maxFrames = idleFrames;
                    currentFrame = 0;
                }

                // Bullet Movement (өмнөх код хэвээр)
                if (bulletActive) {
                    bullet.x += bulletSpeed * bulletDir;
                    if (bullet.x > screenWidth || bullet.x < 0) bulletActive = false;
                }

                // ==== ZOMBIE UPDATE ====
                for (int i = 0; i < MAX_ZOMBIES; i++) {
                    if (!zombies[i].active) continue;
                    Zombie *z = &zombies[i];

                    float dx = player.x - z->position.x;
                    float dy = player.y - z->position.y;
                    float distance = sqrtf(dx*dx + dy*dy);

                    if (z->state != ZOMBIE_BITE && z->state != ZOMBIE_HURT && z->state != ZOMBIE_DEAD) {
                        if (distance > 80) {
                            z->position.x += (dx > 0 ? 1.0f : -1.0f) * z->speed * 0.95f;
                            z->position.y += (dy > 0 ? 1.15f : -0.85f) * z->speed * 0.75f;
                            z->facingRight = (dx > 0);

                            if (z->currentTexture.id != zRunTexture.id) {
                                z->currentTexture = zRunTexture;
                                z->maxFrames = zRunFrames;
                                z->currentFrame = 0;
                                z->framesCounter = 0;
                            }
                            z->state = ZOMBIE_RUN;
                        } 
                        else {
                            if (z->currentTexture.id != zBiteTexture.id) {
                                z->currentTexture = zBiteTexture;
                                z->maxFrames = zBiteFrames;
                                z->currentFrame = 0;
                                z->framesCounter = 0;
                            }
                            z->state = ZOMBIE_BITE;
                        }
                    }

                    // Zombie Animation (өмнөх код хэвээр)
                    z->framesCounter++;
                    int zAnimSpeed = (z->state == ZOMBIE_BITE) ? 10 : 8;
                    if (z->framesCounter >= (60 / zAnimSpeed)) {
                        z->framesCounter = 0;
                        z->currentFrame++;

                        if (z->currentFrame >= z->maxFrames) {
                            if (z->state == ZOMBIE_DEAD) {
                                z->active = false;
                                z->currentFrame = z->maxFrames - 1;
                            } 
                            else if (z->state == ZOMBIE_BITE) {
                                z->state = ZOMBIE_IDLE;
                                z->currentTexture = zIdleTexture;
                                z->maxFrames = zIdleFrames;
                                z->currentFrame = 0;
                            } 
                            else if (z->state == ZOMBIE_HURT) {
                                z->state = ZOMBIE_RUN;
                                z->currentTexture = zRunTexture;
                                z->maxFrames = zRunFrames;
                                z->currentFrame = 0;
                            }
                            else {
                                z->currentFrame = 0;
                            }
                        }
                        z->frameRec.x = (float)(z->currentFrame * (z->currentTexture.width / z->maxFrames));
                    }

                    // ==== PLAYER DAMAGE FROM ZOMBIE BITE ====
                    if (z->state == ZOMBIE_BITE && damageCooldown <= 0) {
                        float zFrameW = z->currentTexture.width / z->maxFrames;
                        Rectangle playerRect = {player.x, player.y, frameWidth * playerScale, frameHeight * playerScale};
                        Rectangle zRect = {z->position.x, z->position.y, zFrameW * 2.5f, z->currentTexture.height * 2.5f};

                        if (CheckCollisionRecs(playerRect, zRect)) {
                            playerHealth -= 10;           // нэг хазалтаар 10 оноо бууруулна
                            damageCooldown = 1.0f;        // 1 секундын дараа дахиад хазуулж болно

                            if (playerHealth <= 0) {
                                playerHealth = 0;
                                screen = GAME_OVER;
                            }
                        }
                    }

                    // Bullet Collision (өмнөх код хэвээр)
                    if (bulletActive) {
                        float zFrameW = z->currentTexture.width / z->maxFrames;
                        Rectangle zRect = {z->position.x, z->position.y, zFrameW * 2.5f, z->currentTexture.height * 2.5f};
                        if (CheckCollisionCircleRec(bullet, 6, zRect)) {
                            bulletActive = false;
                            z->health--;
                            if (z->health <= 0) {
                                z->state = ZOMBIE_DEAD;
                                z->currentTexture = zDeadTexture;
                                z->maxFrames = zDeadFrames;
                                z->currentFrame = 0;
                                z->framesCounter = 0;
                            } else {
                                z->state = ZOMBIE_HURT;
                                z->currentTexture = zHurtTexture;
                                z->maxFrames = zHurtFrames;
                                z->currentFrame = 0;
                                z->framesCounter = 0;
                            }
                        }
                    }
                }

                // ==== DRAWING ====
                DrawRectangle(0, 0, screenWidth, screenHeight, DARKGREEN);

                // Draw Player
                Rectangle destRec = {player.x, player.y, frameWidth * playerScale, frameHeight * playerScale};
                Rectangle source = frameRec;
                if (!facingRight) {
                    source.x = frameRec.x + frameRec.width;
                    source.width = -frameRec.width;
                }
                DrawTexturePro(currentTexture, source, destRec, (Vector2){0, 0}, 0, WHITE);

                // Draw Zombies (өмнөх код хэвээр)
                for (int i = 0; i < MAX_ZOMBIES; i++) {
                    if (!zombies[i].active) continue;
                    Zombie *z = &zombies[i];
                    float zFrameW = z->currentTexture.width / z->maxFrames;
                    Rectangle zDest = {z->position.x, z->position.y, zFrameW * 2.5f, z->currentTexture.height * 2.5f};
                    Rectangle zSource = z->frameRec;
                    if (!z->facingRight) {
                        zSource.x = z->frameRec.x + z->frameRec.width;
                        zSource.width = -z->frameRec.width;
                    }
                    DrawTexturePro(z->currentTexture, zSource, zDest, (Vector2){0, 0}, 0, WHITE);
                }

                // Draw Bullet
                if (bulletActive) DrawCircle((int)bullet.x, (int)bullet.y, 6, RED);

                // ==== UI ====
                DrawText(TextFormat("Ammo: %d", bulletAmmo), 20, 50, 20, WHITE);
                DrawText("WASD - Move | Left Click - Shoot | R - Reload | ESC - Menu", 20, 20, 20, WHITE);

                // Health Bar
                DrawRectangle(20, 80, 204, 24, BLACK);
                DrawRectangle(22, 82, (int)(200 * (playerHealth / (float)playerMaxHealth)), 20, RED);
                DrawText(TextFormat("Health: %d", playerHealth), 20, 110, 20, WHITE);

                if (IsKeyPressed(KEY_ESCAPE)) screen = MENU_MAIN;
            } break;

            case GAME_OVER:
                DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.7f));
                DrawText("GAME OVER", screenWidth/2 - 150, 200, 60, RED);
                DrawText(TextFormat("Your Health: %d", playerHealth), screenWidth/2 - 120, 300, 30, WHITE);
                DrawText("Press ENTER to go back to Menu", screenWidth/2 - 180, 400, 25, WHITE);

                if (IsKeyPressed(KEY_ENTER)) {
                    screen = MENU_MAIN;
                }
                break;

            case GAME_EXIT:
                CloseWindow();
                exit(0);
        }
        EndDrawing();
    }

    // Unload textures
    UnloadTexture(idleTexture); UnloadTexture(runTexture);
    UnloadTexture(rechargeTexture); UnloadTexture(shotTexture);
    UnloadTexture(zIdleTexture); UnloadTexture(zRunTexture);
    UnloadTexture(zBiteTexture); UnloadTexture(zHurtTexture);
    UnloadTexture(zDeadTexture);

    CloseWindow();
    return 0;
}