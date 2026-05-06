#include "raylib.h"
#include <stdlib.h>
#include <stdbool.h>
#include <math.h>

typedef enum { STATE_IDLE, STATE_RUN, STATE_RECHARGE, STATE_SHOT } PlayerState;
typedef enum { MENU_MAIN, MENU_DIFFICULTY, MENU_SETTINGS, GAMEPLAY, GAME_OVER, GAME_EXIT } GameScreen;
typedef enum { ZOMBIE_IDLE, ZOMBIE_RUN, ZOMBIE_BITE, ZOMBIE_HURT, ZOMBIE_DEAD } ZombieState;
typedef enum { DIFF_EASY, DIFF_MEDIUM, DIFF_HARD } Difficulty;
typedef enum { ZOMBIE_FLANKER, ZOMBIE_RUNNER, ZOMBIE_TANK } ZombieRole;

typedef enum { BOOST_NONE, BOOST_FAST_RELOAD, BOOST_ONE_SHOT } BoostType;

typedef struct Boost {
    Vector2 position;
    bool active;
    BoostType type;
    float timer;
    Color color;
} Boost;

typedef struct Zombie {
    Vector2 position;
    bool facingRight;
    bool active;
    int health;
    ZombieRole role;
    float flankSide;
    ZombieState state;
    Texture2D currentTexture;
    int maxFrames;
    int currentFrame;
    int framesCounter;
    Rectangle frameRec;
    float speed;
    Color tint;
    int variant; // 0 = Zombie Man, 1 = Wild Zombie, 2 = Zombie Woman
} Zombie;

// Зомбины дээд хязгаарыг ихэсгэв
#define MAX_ZOMBIES 50 
#define MAX_BOOSTS 8
#define ZOMBIE_SPAWN_MARGIN 220

static ZombieRole GetRandomZombieRole(void) {
    int roll = GetRandomValue(0, 99);
    if (roll < 45) return ZOMBIE_FLANKER;
    if (roll < 80) return ZOMBIE_RUNNER;
    return ZOMBIE_TANK;
}

static Vector2 GetZombieSpawnPosition(int screenWidth, int screenHeight) {
    int spawnSide = GetRandomValue(0, 3);

    switch (spawnSide) {
        case 0: return (Vector2){(float)(-ZOMBIE_SPAWN_MARGIN), (float)GetRandomValue(60, screenHeight - 60)};
        case 1: return (Vector2){(float)(screenWidth + ZOMBIE_SPAWN_MARGIN), (float)GetRandomValue(60, screenHeight - 60)};
        case 2: return (Vector2){(float)GetRandomValue(60, screenWidth - 60), (float)(-ZOMBIE_SPAWN_MARGIN)};
        default: return (Vector2){(float)GetRandomValue(60, screenWidth - 60), (float)(screenHeight + ZOMBIE_SPAWN_MARGIN)};
    }
}

static Sound MakeToneSound(float frequency, float duration, float volume) {
    const int sampleRate = 44100;
    int sampleCount = (int)(sampleRate * duration);
    if (sampleCount < 1) sampleCount = 1;

    short *samples = (short *)MemAlloc((unsigned int)(sampleCount * sizeof(short)));
    for (int i = 0; i < sampleCount; i++) {
        float t = (float)i / (float)sampleRate;
        float envelope = 1.0f;
        float attack = 0.01f;
        float release = 0.08f;
        float attackSamples = attack * (float)sampleRate;
        float releaseSamples = release * (float)sampleRate;

        if (i < attackSamples) envelope = (float)i / attackSamples;
        if (i > sampleCount - releaseSamples) envelope = (float)(sampleCount - i) / releaseSamples;
        if (envelope < 0.0f) envelope = 0.0f;

        float sample = sinf(2.0f * 3.14159265f * frequency * t) * volume * envelope;
        samples[i] = (short)(sample * 32767.0f);
    }

    Wave wave = { 0 };
    wave.frameCount = (unsigned int)sampleCount;
    wave.sampleRate = sampleRate;
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = samples;

    Sound sound = LoadSoundFromWave(wave);
    UnloadWave(wave);
    return sound;
}

int main() {
    const int screenWidth = 1000;
    const int screenHeight = 800;
    InitWindow(screenWidth, screenHeight, "Zombie Survival: Unlimited Mode");
    InitAudioDevice();
    SetTargetFPS(60);

    GameScreen screen = MENU_MAIN;
    Difficulty difficulty = DIFF_EASY;
    int menuOption = 0;

    // ==== PLAYER ====
    Vector2 player = {100, 400};
    float speed = 5.0f;
    bool facingRight = true;
    int playerHealth = 100;
    int playerMaxHealth = 100;
    float damageCooldown = 0.0f;

    Texture2D idleTexture = LoadTexture("animation/Idle.png");
    Texture2D runTexture = LoadTexture("animation/Run.png");
    Texture2D rechargeTexture = LoadTexture("animation/Recharge.png");
    Texture2D shotTexture = LoadTexture("animation/Shot.png");

    int idleFrames = 6, runFrames = 10, rechargeFrames = 17, shotFrames = 4;
    Texture2D currentTexture = idleTexture;
    int maxFrames = idleFrames;
    int frameWidth = 0;
    int frameHeight = 0;
    int currentFrame = 0;
    int framesCounter = 0;
    int framesSpeed = 8;
    Rectangle frameRec = {0, 0, 0, 0};
    PlayerState playerState = STATE_IDLE;

    // ==== BULLET ====
    Vector2 bullet = {0, 0};
    bool bulletActive = false;
    float bulletSpeed = 10.0f;
    float bulletDir = 1.0f;
    float playerScale = 2.5f;

    // ==== BOOST SYSTEM ====
    Boost boosts[MAX_BOOSTS] = {0};
    float fastReloadBoostTimer = 0.0f;
    float oneShotBoostTimer = 0.0f;
    bool oneShotActive = false;
    float shootCooldown = 0.0f;

    // ==== ZOMBIE ====
    Texture2D zIdleTexture = LoadTexture("Zombie Man/Idle.png");
    Texture2D zRunTexture = LoadTexture("Zombie Man/Run.png");
    Texture2D zBiteTexture = LoadTexture("Zombie Man/Bite.png");
    Texture2D zHurtTexture = LoadTexture("Zombie Man/Hurt.png");
    Texture2D zDeadTexture = LoadTexture("Zombie Man/Dead.png");

    // Wild Zombie textures
    Texture2D wzIdleTexture = LoadTexture("Wild Zombie/Idle.png");
    Texture2D wzRunTexture = LoadTexture("Wild Zombie/Run.png");
    Texture2D wzAttackTexture = LoadTexture("Wild Zombie/Attack.png");
    Texture2D wzHurtTexture = LoadTexture("Wild Zombie/Hurt.png");
    Texture2D wzDeadTexture = LoadTexture("Wild Zombie/Dead.png");

    // Zombie Woman textures
    Texture2D zwIdleTexture = LoadTexture("Zombie Woman/Idle.png");
    Texture2D zwRunTexture = LoadTexture("Zombie Woman/Run.png");
    Texture2D zwAttackTexture = LoadTexture("Zombie Woman/Attack.png");
    Texture2D zwHurtTexture = LoadTexture("Zombie Woman/Hurt.png");
    Texture2D zwDeadTexture = LoadTexture("Zombie Woman/Dead.png");

    // Background texture
    Texture2D backgroundTexture = LoadTexture("Background.jpg");

    Sound menuMoveSound = MakeToneSound(880.0f, 0.05f, 0.20f);
    Sound menuSelectSound = MakeToneSound(520.0f, 0.09f, 0.25f);
    Sound shootSound = MakeToneSound(1240.0f, 0.05f, 0.30f);
    Sound hitSound = MakeToneSound(220.0f, 0.08f, 0.35f);
    Sound hurtSound = MakeToneSound(140.0f, 0.10f, 0.28f);
    Sound powerupSound = MakeToneSound(740.0f, 0.08f, 0.25f);
    Sound waveSound = MakeToneSound(660.0f, 0.16f, 0.30f);

    int zIdleFrames = 8, zRunFrames = 7, zBiteFrames = 11;
    int zHurtFrames = 3, zDeadFrames = 5;

    int wzIdleFrames = 9, wzRunFrames = 8, wzAttackFrames = 4;
    int wzHurtFrames = 5, wzDeadFrames = 5;

    int zwIdleFrames = 5, zwRunFrames = 7, zwAttackFrames = 4;
    int zwHurtFrames = 3, zwDeadFrames = 5;

    Zombie zombies[MAX_ZOMBIES] = {0};

    // ==== WAVE SYSTEM ====
    int currentWave = 0;
    int zombiesRemainingToSpawn = 0;
    int zombiesAlive = 0;
    bool waveBreak = false;
    float waveBreakTimer = 0.0f;
    
    float spawnTimer = 0.0f;
    float boostSpawnTimer = 0.0f;
    int score = 0;
    int highScore = 0;

    bool flashlightOn = true;
    float flashlightRadius = 280.0f;

    while (!WindowShouldClose()) {
        float deltaTime = GetFrameTime();
        spawnTimer += deltaTime;
        boostSpawnTimer += deltaTime;

        if (fastReloadBoostTimer > 0) fastReloadBoostTimer -= deltaTime;
        if (oneShotBoostTimer > 0) oneShotBoostTimer -= deltaTime;
        if (oneShotBoostTimer <= 0) oneShotActive = false;

        BeginDrawing();
        ClearBackground(DARKGREEN);

        switch(screen) {
            case MENU_MAIN:
                DrawText("ZOMBIE SURVIVAL", screenWidth/2 - 220, 120, 50, GREEN);
                DrawText(menuOption == 0 ? "> Start Game" : "Start Game", screenWidth/2 - 120, 250, 30, WHITE);
                DrawText(menuOption == 1 ? "> Settings" : "Settings", screenWidth/2 - 120, 300, 30, WHITE);
                DrawText(menuOption == 2 ? "> Exit" : "Exit", screenWidth/2 - 120, 350, 30, WHITE);

                if (IsKeyPressed(KEY_DOWN)) { menuOption = (menuOption + 1) % 3; PlaySound(menuMoveSound); }
                if (IsKeyPressed(KEY_UP)) { menuOption = (menuOption + 2) % 3; PlaySound(menuMoveSound); }
                if (IsKeyPressed(KEY_ENTER)) {
                    PlaySound(menuSelectSound);
                    if (menuOption == 0) screen = MENU_DIFFICULTY;
                    else if (menuOption == 1) screen = MENU_SETTINGS;
                    else if (menuOption == 2) screen = GAME_EXIT;
                }
                break;

            case MENU_DIFFICULTY:
                DrawText("SELECT DIFFICULTY", screenWidth/2 - 200, 150, 40, YELLOW);
                DrawText(difficulty == DIFF_EASY ? "> Easy" : "Easy", screenWidth/2 - 80, 250, 30, WHITE);
                DrawText(difficulty == DIFF_MEDIUM ? "> Medium" : "Medium", screenWidth/2 - 80, 300, 30, WHITE);
                DrawText(difficulty == DIFF_HARD ? "> Hard" : "Hard", screenWidth/2 - 80, 350, 30, WHITE);

                if (IsKeyPressed(KEY_DOWN)) { difficulty = (Difficulty)((difficulty + 1) % 3); PlaySound(menuMoveSound); }
                if (IsKeyPressed(KEY_UP)) { difficulty = (Difficulty)((difficulty + 2) % 3); PlaySound(menuMoveSound); }
                if (IsKeyPressed(KEY_ENTER)) {
                    PlaySound(menuSelectSound);
                    playerHealth = playerMaxHealth;
                    score = 0;
                    fastReloadBoostTimer = 0;
                    oneShotBoostTimer = 0;
                    oneShotActive = false;
                    player.x = 100; player.y = 400;

                    currentWave = 0;
                    waveBreak = true;
                    waveBreakTimer = 3.0f;
                    zombiesRemainingToSpawn = 0;
                    zombiesAlive = 0;
                    
                    for (int i = 0; i < MAX_ZOMBIES; i++) zombies[i].active = false;
                    
                    screen = GAMEPLAY;
                }
                break;

            case MENU_SETTINGS:
                DrawText("SETTINGS", screenWidth/2 - 100, 200, 50, YELLOW);
                DrawText("Coming soon...", screenWidth/2 - 80, 300, 30, WHITE);
                DrawText("Press ESC to return", screenWidth/2 - 120, 400, 20, WHITE);
                if (IsKeyPressed(KEY_ESCAPE)) { screen = MENU_MAIN; PlaySound(menuSelectSound); }
                break;

            case GAMEPLAY: {
                bool moving = false;
                framesSpeed = (playerState == STATE_SHOT) ? 15 : 
                              (playerState == STATE_RECHARGE ? (fastReloadBoostTimer > 0 ? 30 : 10) : 8);

                if (damageCooldown > 0) damageCooldown -= deltaTime;
                if (shootCooldown > 0) shootCooldown -= deltaTime;

                // Player Movement (Хязгаарлалтыг устгасан тул дэлгэцнээс гарч болно)
                if (playerState != STATE_RECHARGE && playerState != STATE_SHOT) {
                    if (IsKeyDown(KEY_W)) { player.y -= speed; moving = true; }
                    if (IsKeyDown(KEY_S)) { player.y += speed; moving = true; }
                    if (IsKeyDown(KEY_A)) { player.x -= speed; moving = true; facingRight = false; }
                    if (IsKeyDown(KEY_D)) { player.x += speed; moving = true; facingRight = true; }
                }

                // Shoot (Сумны хязгаарлалтыг устгасан)
                bool canShoot = !bulletActive && playerState != STATE_RECHARGE && playerState != STATE_SHOT && shootCooldown <= 0;

                if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && canShoot) {
                    playerState = STATE_SHOT;
                    currentTexture = shotTexture;
                    maxFrames = shotFrames;
                    currentFrame = 0; framesCounter = 0;

                    bullet.x = facingRight ? player.x + frameWidth * playerScale * 0.65f : player.x + frameWidth * playerScale * 0.5f;
                    bullet.y = player.y + frameHeight * playerScale * 0.7f;
                    bulletDir = facingRight ? 1.0f : -1.0f;
                    bulletActive = true;

                    PlaySound(shootSound);
                    shootCooldown = 0.28f;
                }

                // State & Animation
                if (playerState != STATE_RECHARGE && playerState != STATE_SHOT) {
                    if (moving) {
                        if (currentTexture.id != runTexture.id) {
                            currentTexture = runTexture; maxFrames = runFrames;
                            currentFrame = 0; framesCounter = 0;
                        }
                        playerState = STATE_RUN;
                    } else {
                        if (currentTexture.id != idleTexture.id) {
                            currentTexture = idleTexture; maxFrames = idleFrames;
                            currentFrame = 0; framesCounter = 0;
                        }
                        playerState = STATE_IDLE;
                    }
                }

                frameWidth = currentTexture.width / maxFrames;
                frameHeight = currentTexture.height;
                frameRec.width = (float)frameWidth;
                frameRec.height = (float)frameHeight;

                framesCounter++;
                if (framesCounter >= (60 / framesSpeed)) {
                    framesCounter = 0;
                    currentFrame = (currentFrame + 1) % maxFrames;
                    frameRec.x = (float)(currentFrame * frameWidth);
                }

                if (playerState == STATE_RECHARGE && currentFrame >= maxFrames - 1) {
                    playerState = STATE_IDLE; currentTexture = idleTexture; maxFrames = idleFrames;
                    currentFrame = 0;
                }
                if (playerState == STATE_SHOT && currentFrame >= maxFrames - 1) {
                    playerState = STATE_IDLE; currentTexture = idleTexture; maxFrames = idleFrames;
                    currentFrame = 0;
                }

                if (bulletActive) {
                    bullet.x += bulletSpeed * bulletDir;
                    // Clear bullet if it goes off-screen (not relative to player)
                    if (bullet.x > screenWidth + 50 || bullet.x < -50) bulletActive = false;
                }

                // ==================== WAVE СИСТЕМ ====================
                if (waveBreak) {
                    waveBreakTimer -= deltaTime;
                    if (waveBreakTimer <= 0) {
                        waveBreak = false;
                        currentWave++;
                        bulletActive = false; // Clear any stray bullets before new wave
                        PlaySound(waveSound);
                        
                        int baseZombies = (difficulty == DIFF_EASY) ? 3 : (difficulty == DIFF_MEDIUM ? 5 : 8);
                        zombiesRemainingToSpawn = baseZombies + (currentWave * 2);
                        bulletActive = false; // Clear any stray bullets between waves 
                    }
                } else {
                    if (spawnTimer >= 0.8f && zombiesRemainingToSpawn > 0 && zombiesAlive < MAX_ZOMBIES) { // Гарах хурдыг нэмсэн
                        for (int i = 0; i < MAX_ZOMBIES; i++) {
                            if (!zombies[i].active) {
                                zombies[i].role = GetRandomZombieRole();
                                zombies[i].flankSide = (GetRandomValue(0, 1) == 0) ? -1.0f : 1.0f;
                                zombies[i].position = GetZombieSpawnPosition(screenWidth, screenHeight);
                                zombies[i].active = true;
                                
                                if (zombies[i].role == ZOMBIE_RUNNER) {
                                    zombies[i].health = 2 + (currentWave / 5);
                                    zombies[i].speed = 2.8f + ((int)difficulty * 0.55f) + (currentWave * 0.18f);
                                    zombies[i].tint = ORANGE;
                                } else if (zombies[i].role == ZOMBIE_TANK) {
                                    zombies[i].health = 3;
                                    zombies[i].speed = 1.05f + ((int)difficulty * 0.25f) + (currentWave * 0.10f);
                                    zombies[i].tint = SKYBLUE;
                                } else {
                                    zombies[i].health = 3 + (currentWave / 4);
                                    zombies[i].speed = 1.7f + ((int)difficulty * 0.45f) + (currentWave * 0.14f);
                                    zombies[i].tint = WHITE;
                                }
                                
                                zombies[i].state = ZOMBIE_IDLE;
                                zombies[i].variant = GetRandomValue(0, 2); // 0=Zombie Man, 1=Wild Zombie, 2=Zombie Woman
                                if (zombies[i].variant == 1) {
                                    zombies[i].currentTexture = wzIdleTexture;
                                    zombies[i].maxFrames = wzIdleFrames;
                                    zombies[i].frameRec = (Rectangle){0, 0, (float)(wzIdleTexture.width / wzIdleFrames), (float)wzIdleTexture.height};
                                } else if (zombies[i].variant == 2) {
                                    zombies[i].currentTexture = zwIdleTexture;
                                    zombies[i].maxFrames = zwIdleFrames;
                                    zombies[i].frameRec = (Rectangle){0, 0, (float)(zwIdleTexture.width / zwIdleFrames), (float)zwIdleTexture.height};
                                } else {
                                    zombies[i].currentTexture = zIdleTexture;
                                    zombies[i].maxFrames = zIdleFrames;
                                    zombies[i].frameRec = (Rectangle){0, 0, (float)(zIdleTexture.width / zIdleFrames), (float)zIdleTexture.height};
                                }
                                zombies[i].currentFrame = 0;
                                zombies[i].framesCounter = 0;
                                zombies[i].facingRight = false;
                                
                                zombiesAlive++;
                                zombiesRemainingToSpawn--;
                                break;
                            }
                        }
                        spawnTimer = 0.0f;
                    }
                    
                    if (zombiesRemainingToSpawn <= 0 && zombiesAlive <= 0) {
                        waveBreak = true;
                        waveBreakTimer = 5.0f; 
                        
                        playerHealth += 20; 
                        if (playerHealth > playerMaxHealth) playerHealth = playerMaxHealth;
                    }
                }

                // === BOOST RANDOM SPAWN ===
                if (boostSpawnTimer > 8.0f + GetRandomValue(0, 400)/100.0f) {
                    for (int i = 0; i < MAX_BOOSTS; i++) {
                        if (!boosts[i].active) {
                            boosts[i].position.x = (float)GetRandomValue(80, screenWidth - 80);
                            boosts[i].position.y = (float)GetRandomValue(150, screenHeight - 120);
                            boosts[i].active = true;
                            boosts[i].timer = 10.0f;
                            boosts[i].type = BOOST_ONE_SHOT; // Сум хязгааргүй тул зөвхөн One Shot унана
                            boosts[i].color = RED;
                            break;
                        }
                    }
                    boostSpawnTimer = 0.0f;
                }

                // Boost update & pickup
                for (int i = 0; i < MAX_BOOSTS; i++) {
                    if (!boosts[i].active) continue;
                    boosts[i].timer -= deltaTime;
                    if (boosts[i].timer <= 0) {
                        boosts[i].active = false;
                        continue;
                    }

                    Rectangle pRect = {player.x - 20, player.y - 20, frameWidth * playerScale + 40, frameHeight * playerScale + 40};
                    Rectangle bRect = {boosts[i].position.x - 20, boosts[i].position.y - 20, 40, 40};

                    if (CheckCollisionRecs(pRect, bRect)) {
                        oneShotBoostTimer = 7.5f; oneShotActive = true;
                        boosts[i].active = false;
                        PlaySound(powerupSound);
                    }
                }

                // Zombie Update
                for (int i = 0; i < MAX_ZOMBIES; i++) {
                    if (!zombies[i].active) continue;
                    Zombie *z = &zombies[i];

                    float dx = player.x - z->position.x;
                    float dy = player.y - z->position.y;
                    float dist = sqrtf(dx*dx + dy*dy);
                    float targetX = player.x;
                    float targetY = player.y;
                    float attackRange = 75.0f;

                    if (z->role == ZOMBIE_FLANKER) {
                        float flankX = player.x + (z->flankSide * 180.0f);
                        float flankY = player.y + 20.0f;
                        float flankDx = flankX - z->position.x;
                        float flankDy = flankY - z->position.y;
                        float flankDist = sqrtf(flankDx * flankDx + flankDy * flankDy);

                        attackRange = 90.0f;
                        if (flankDist > 80.0f) {
                            targetX = flankX;
                            targetY = flankY;
                        }
                    } else if (z->role == ZOMBIE_RUNNER) {
                        attackRange = 95.0f;
                    } else if (z->role == ZOMBIE_TANK) {
                        attackRange = 100.0f;
                    }

                    if (z->state != ZOMBIE_BITE && z->state != ZOMBIE_HURT && z->state != ZOMBIE_DEAD) {
                        float moveX = targetX - z->position.x;
                        float moveY = targetY - z->position.y;
                        float moveDist = sqrtf(moveX * moveX + moveY * moveY);

                        if (dist > attackRange || (z->role == ZOMBIE_FLANKER && moveDist > 80.0f)) {
                            if (moveDist > 0.001f) {
                                moveX /= moveDist;
                                moveY /= moveDist;
                            }

                            z->position.x += moveX * z->speed;
                            z->position.y += moveY * z->speed;
                            z->facingRight = (moveX >= 0);

                            {
                                Texture2D runTex = (z->variant == 1) ? wzRunTexture : (z->variant == 2 ? zwRunTexture : zRunTexture);
                                int runFramesLocal = (z->variant == 1) ? wzRunFrames : (z->variant == 2 ? zwRunFrames : zRunFrames);
                                if (z->currentTexture.id != runTex.id) {
                                    z->currentTexture = runTex; z->maxFrames = runFramesLocal;
                                    z->currentFrame = 0; z->framesCounter = 0;
                                }
                            }
                            z->state = ZOMBIE_RUN;
                        } else {
                            {
                                Texture2D biteTex = (z->variant == 1) ? wzAttackTexture : (z->variant == 2 ? zwAttackTexture : zBiteTexture);
                                int biteFramesLocal = (z->variant == 1) ? wzAttackFrames : (z->variant == 2 ? zwAttackFrames : zBiteFrames);
                                if (z->currentTexture.id != biteTex.id) {
                                    z->currentTexture = biteTex; z->maxFrames = biteFramesLocal;
                                    z->currentFrame = 0; z->framesCounter = 0;
                                }
                            }
                            z->state = ZOMBIE_BITE;
                        }
                    }

                    // Zombie Animation
                    z->framesCounter++;
                    int zSpeed = (z->state == ZOMBIE_BITE) ? 9 : 8;
                    if (z->framesCounter >= (60 / zSpeed)) {
                        z->framesCounter = 0;
                        z->currentFrame++;
                        if (z->currentFrame >= z->maxFrames) {
                            if (z->state == ZOMBIE_DEAD) {
                                z->active = false;
                                zombiesAlive--;
                                continue;
                            }
                            else if (z->state == ZOMBIE_BITE) {
                                z->state = ZOMBIE_IDLE;
                                if (z->variant == 1) { z->currentTexture = wzIdleTexture; z->maxFrames = wzIdleFrames; }
                                else if (z->variant == 2) { z->currentTexture = zwIdleTexture; z->maxFrames = zwIdleFrames; }
                                else { z->currentTexture = zIdleTexture; z->maxFrames = zIdleFrames; }
                            }
                            else if (z->state == ZOMBIE_HURT) {
                                z->state = ZOMBIE_RUN;
                                if (z->variant == 1) { z->currentTexture = wzRunTexture; z->maxFrames = wzRunFrames; }
                                else if (z->variant == 2) { z->currentTexture = zwRunTexture; z->maxFrames = zwRunFrames; }
                                else { z->currentTexture = zRunTexture; z->maxFrames = zRunFrames; }
                            }
                            z->currentFrame = 0;
                        }
                        z->frameRec.width = (float)(z->currentTexture.width / z->maxFrames);
                        z->frameRec.height = (float)z->currentTexture.height;
                        z->frameRec.x = (float)(z->currentFrame * z->frameRec.width);
                    }

                    // Bite damage
                    if (z->state == ZOMBIE_BITE && damageCooldown <= 0) {
                        Rectangle pRect = {player.x, player.y, frameWidth*playerScale, frameHeight*playerScale};
                        float zfw = z->currentTexture.width / z->maxFrames;
                        Rectangle zRect = {z->position.x, z->position.y, zfw*2.5f, z->currentTexture.height*2.5f};
                        if (CheckCollisionRecs(pRect, zRect)) {
                            playerHealth -= 15;
                            damageCooldown = 1.0f;
                            PlaySound(hurtSound);
                            if (playerHealth <= 0) {
                                playerHealth = 0;
                                if (score > highScore) highScore = score;
                                screen = GAME_OVER;
                            }
                        }
                    }

                    // Bullet hit
                    if (bulletActive) {
                        float zfw = z->currentTexture.width / z->maxFrames;
                        Rectangle zRect = {z->position.x - 10, z->position.y - 10, zfw*2.5f + 20, z->currentTexture.height*2.5f + 20};
                        if (CheckCollisionCircleRec(bullet, 6, zRect)) {
                            bulletActive = false;
                            if (oneShotActive && z->role != ZOMBIE_TANK) z->health = 0;
                            else z->health--;

                                if (z->health <= 0) {
                                    z->state = ZOMBIE_DEAD;
                                    if (z->variant == 1) { z->currentTexture = wzDeadTexture; z->maxFrames = wzDeadFrames; }
                                    else if (z->variant == 2) { z->currentTexture = zwDeadTexture; z->maxFrames = zwDeadFrames; }
                                    else { z->currentTexture = zDeadTexture; z->maxFrames = zDeadFrames; }
                                    z->currentFrame = 0; z->framesCounter = 0;
                                    score += (z->role == ZOMBIE_TANK) ? 200 : (z->role == ZOMBIE_RUNNER ? 120 : 100);
                                    PlaySound(hitSound);
                                } else {
                                    z->state = ZOMBIE_HURT;
                                    if (z->variant == 1) { z->currentTexture = wzHurtTexture; z->maxFrames = wzHurtFrames; }
                                    else if (z->variant == 2) { z->currentTexture = zwHurtTexture; z->maxFrames = zwHurtFrames; }
                                    else { z->currentTexture = zHurtTexture; z->maxFrames = zHurtFrames; }
                                    z->currentFrame = 0; z->framesCounter = 0;
                                    PlaySound(hitSound);
                                }
                        }
                    }
                }

                // ==================== DRAWING ====================
                DrawRectangle(0, 0, screenWidth, screenHeight, DARKGREEN);
                // Draw background
                DrawTexture(backgroundTexture, 0, 0, WHITE);

                float healthPercent = (float)playerHealth / playerMaxHealth;

                // Player
                Rectangle destRec = {player.x, player.y, frameWidth * playerScale, frameHeight * playerScale};
                Rectangle source = frameRec;
                if (!facingRight) { source.width = -source.width; source.x += frameRec.width; }

                if (healthPercent <= 0.3f) {
                    float pulse = 0.5f + 0.5f * sinf(GetTime() * 12.0f);
                    Vector2 playerCenter = {
                        destRec.x + destRec.width * 0.5f,
                        destRec.y + destRec.height * 0.5f
                    };
                    float glowRadius = 90.0f + pulse * 25.0f;
                    DrawCircleGradient((int)playerCenter.x, (int)playerCenter.y, glowRadius, Fade(RED, 0.55f), Fade(RED, 0.0f));
                }

                DrawTexturePro(currentTexture, source, destRec, (Vector2){0,0}, 0, YELLOW);

                // Zombies
                for (int i = 0; i < MAX_ZOMBIES; i++) {
                    if (!zombies[i].active) continue;
                    Zombie *z = &zombies[i];
                    float zfw = z->currentTexture.width / z->maxFrames;
                    Rectangle zDest = {z->position.x, z->position.y, zfw * 2.5f, z->currentTexture.height * 2.5f};
                    Rectangle zSrc = z->frameRec;
                    if (!z->facingRight) { zSrc.width = -zSrc.width; zSrc.x += z->frameRec.width; }
                    DrawTexturePro(z->currentTexture, zSrc, zDest, (Vector2){0,0}, 0, z->tint);
                }

                if (bulletActive) DrawCircleV(bullet, 6, RED);

                // Boosts
                for (int i = 0; i < MAX_BOOSTS; i++) {
                    if (!boosts[i].active) continue;
                    DrawCircleV(boosts[i].position, 18, boosts[i].color);
                    DrawCircleV(boosts[i].position, 13, WHITE);
                    DrawText("1", (int)boosts[i].position.x - 6, (int)boosts[i].position.y - 9, 22, BLACK);
                }

                // Flashlight (Hard mode)
                if (difficulty == DIFF_HARD) {
                    DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.85f));
                    if (flashlightOn) {
                        DrawCircleGradient((int)player.x + 140, (int)player.y + 140, flashlightRadius, Fade(YELLOW, 0.55f), Fade(BLACK, 0.6f));
                    }
                }

                // ==================== UI ====================
                int barWidth = 300;
                Color barColor = (healthPercent > 0.6f) ? GREEN : (healthPercent > 0.3f) ? YELLOW : RED;

                DrawRectangle(20, 20, barWidth, 25, DARKGRAY);
                DrawRectangle(20, 20, (int)(barWidth * healthPercent), 25, barColor);
                DrawRectangleLines(20, 20, barWidth, 25, WHITE);
                DrawText(TextFormat("Health: %d", playerHealth), 340, 22, 20, WHITE);

                // Wave мэдээлэл
                DrawText(TextFormat("WAVE: %d", currentWave), screenWidth/2 - 50, 20, 30, RED);
                if (waveBreak) {
                    DrawText(TextFormat("WAVE %d INCOMING IN: %.1f", currentWave + 1, waveBreakTimer), screenWidth/2 - 180, 80, 30, YELLOW);
                } else {
                    DrawText(TextFormat("Zombies Left: %d", zombiesRemainingToSpawn + zombiesAlive), screenWidth/2 - 80, 60, 20, WHITE);
                }

                // Ammo (Хязгааргүй болсон)
                DrawText("Ammo: INFINITE", 20, 60, 20, GREEN);

                DrawText(TextFormat("Score: %d", score), screenWidth - 230, 20, 25, YELLOW);
                DrawText(TextFormat("High Score: %d", highScore), screenWidth - 230, 50, 20, ORANGE);

                if (oneShotBoostTimer > 0) DrawText(TextFormat("ONE SHOT: %.1fs", oneShotBoostTimer), 20, 120, 20, RED);

                DrawText("WASD - Move | LMB - Shoot | ESC - Menu", 20, screenHeight - 35, 18, WHITE);

                if (IsKeyPressed(KEY_ESCAPE)) { screen = MENU_MAIN; PlaySound(menuSelectSound); }
            } break;

            case GAME_OVER:
                DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.85f));
                DrawText("GAME OVER", screenWidth/2 - 160, 180, 60, RED);
                DrawText(TextFormat("Waves Survived: %d", currentWave - 1), screenWidth/2 - 140, 280, 30, WHITE);
                DrawText(TextFormat("Final Score: %d", score), screenWidth/2 - 120, 320, 35, YELLOW);
                DrawText(TextFormat("High Score: %d", highScore), screenWidth/2 - 110, 370, 30, ORANGE);
                DrawText("Press ENTER to return to menu", screenWidth/2 - 220, 450, 25, WHITE);
                if (IsKeyPressed(KEY_ENTER)) screen = MENU_MAIN;
                break;

            case GAME_EXIT:
                CloseWindow();
                return 0;
        }

        EndDrawing();
    }

    UnloadTexture(idleTexture); UnloadTexture(runTexture);
    UnloadTexture(rechargeTexture); UnloadTexture(shotTexture);
    UnloadTexture(zIdleTexture); UnloadTexture(zRunTexture);
    UnloadTexture(zBiteTexture); UnloadTexture(zHurtTexture);
    UnloadTexture(zDeadTexture);
    // Unload Wild Zombie textures
    UnloadTexture(wzIdleTexture); UnloadTexture(wzRunTexture);
    UnloadTexture(wzAttackTexture); UnloadTexture(wzHurtTexture);
    UnloadTexture(wzDeadTexture);
    // Unload Zombie Woman textures
    UnloadTexture(zwIdleTexture); UnloadTexture(zwRunTexture);
    UnloadTexture(zwAttackTexture); UnloadTexture(zwHurtTexture);
    UnloadTexture(zwDeadTexture);
    // Unload background texture
    UnloadTexture(backgroundTexture);

    UnloadSound(menuMoveSound);
    UnloadSound(menuSelectSound);
    UnloadSound(shootSound);
    UnloadSound(hitSound);
    UnloadSound(hurtSound);
    UnloadSound(powerupSound);
    UnloadSound(waveSound);
    CloseAudioDevice();

    CloseWindow();
    return 0;
}