// 3D Football (Penalty Game) - C++ / OpenGL (GLUT)
#include <GL/glut.h>
#include <cmath>
#include <cstdlib>
#include <string>

const float GOAL_Z = -20;      // Goal line position
const float GOAL_HALF = 5.5f;  // Half goal width after scaling
const float GOAL_H = 4.5f;     // Goal height after scaling
const float BALL_R = 0.35f;
const float GRAVITY = 0.008f;
const int SHOTS = 5;           // Number of shots
const int WALL_N = 4;          // Number of wall players
const float WALL_GAP = 0.75f;  // Distance between wall players
const float WALL_DIST = 6;     // Distance from the wall to the ball
const float WALL_H = 2.7f;     // Wall player height

// The five free-kick positions {x, z}
const float SPOTS[SHOTS][2] = {{0, -5}, {-4, -5.5f}, {4, -5}, {-2.5f, -3.5f}, {3, -4}};

enum State { MENU, CHOOSE, PLAYING, KICKING, FLYING, RESULT };
State state;
enum Mode { FREEKICK, PENALTY };
Mode mode = PENALTY;

float wallX, wallZ;            // Wall center
float dirX = 0, dirZ = -1;     // Direction from the ball to the wall
int winW = 900, winH = 600;
float mouseX = -1, mouseY = -1;

// Buttons (screen coordinates from 0 to 100)
struct Button { float x, y, w, h; const char* label; };
const Button BTN_START     = {38, 38, 24, 11, "START"};
const Button BTN_FREEKICK  = {35, 52, 30, 11, "1 - FREE KICKS"};
const Button BTN_PENALTY   = {35, 37, 30, 11, "2 - PENALTIES"};
const Button BTN_BACK      = {42, 22, 16,  8, "BACK"};
const Button BTN_MENU      = {86, 91, 12,  7, "MENU"};
const Button BTN_SHOOT     = {42, 10, 16,  8, "SHOOT"};
const Button BTN_LEFT      = {25, 20, 22,  9, "SHOOT LEFT"};
const Button BTN_RIGHT     = {53, 20, 22,  9, "SHOOT RIGHT"};

float px, pz;                  // Player position
float bx, by, bz;              // Ball position
float vx, vy, vz;              // Ball velocity
float aimX, aimY;              // Aiming position
float keeperX, keeperDir = 1;
float walk = 0, roll = 0;      // Animation angles
int kickFrame, waitFrame;
int wallJumpFrame = 0;
int goals, shots;
bool saved, scored;
bool keys[4];                  // Up, down, left, right
std::string message;

void resetBall() {
    by = BALL_R;
    if (mode == PENALTY) {
        // Penalty kick: the player stays behind the ball, and the ball is in front of him facing the goal.
        px = 0; pz = -7.5f;
        bx = 0; bz = -9;
    } else {
        int i = shots % SHOTS;                // Each free kick starts from a different position
        bx = SPOTS[i][0]; bz = SPOTS[i][1];
        px = bx - 0.9f;   pz = bz + 1.5f;
        // The wall stands on one side of the goal, and the default shot targets the opposite corner.
        float tx = (bx > 0 ? 1.6f : -1.6f) - bx, tz = GOAL_Z - bz;
        float len = std::sqrt(tx * tx + tz * tz);
        dirX = tx / len; dirZ = tz / len;
        wallX = bx + dirX * WALL_DIST;
        wallZ = bz + dirZ * WALL_DIST;
        // If the wall is on the right, aim the ball at the left corner, and vice versa.
        aimX = (tx > 0) ? -4.2f : 4.2f;
    }
    vx = vy = vz = 0;
    if (mode == PENALTY) aimX = 0;
    aimY = (mode == FREEKICK) ? 3.4f : 1.5f; // A free kick starts with a high shot over the wall
    kickFrame = waitFrame = 0;
    wallJumpFrame = 0;
    saved = scored = false;
    message = "";
    state = PLAYING;
}

void resetGame() {
    goals = shots = 0;
    keeperX = 0;
    for (bool& k : keys) k = false;
    resetBall();
}

void startMode(Mode m) {
    mode = m;
    resetGame();
}

void openScreen(State s) {      // Main menu or game mode selection
    mode = PENALTY;
    resetGame();
    state = s;
}

float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

void drawBox(float x, float y, float z, float sx, float sy, float sz) {
    glPushMatrix();
    glTranslatef(x, y, z);
    glScalef(sx, sy, sz);
    glutSolidCube(1);
    glPopMatrix();
}

void drawSphere(float x, float y, float z, float r) {
    glPushMatrix();
    glTranslatef(x, y, z);
    glutSolidSphere(r, 20, 20);
    glPopMatrix();
}

void drawField() {
    // Grass stripes
    for (int i = 0; i < 12; i++) {
        if (i % 2 == 0) glColor3f(0.20f, 0.58f, 0.20f);
        else            glColor3f(0.16f, 0.50f, 0.17f);
        drawBox(0, -0.1f, -23.5f + i * 3, 30, 0.2f, 3);
    }
    // White lines
    glColor3f(1, 1, 1);
    drawBox(0, 0.02f, GOAL_Z, 30, 0.02f, 0.15f);      // Goal line
    drawBox(0, 0.02f, -13, 16, 0.02f, 0.15f);         // Penalty area
    drawBox(-8, 0.02f, -16.5f, 0.15f, 0.02f, 7);
    drawBox(8, 0.02f, -16.5f, 0.15f, 0.02f, 7);
    drawBox(0, 0.02f, -9, 0.35f, 0.02f, 0.35f);       // Penalty spot

    // Stands and crowd
    glColor3f(0.35f, 0.35f, 0.42f);
    drawBox(0, 1.5f, -26, 32, 3, 1);
    for (int i = 0; i < 60; i++) {
        glColor3f((i % 3) * 0.45f, ((i + 1) % 4) * 0.3f, ((i + 2) % 5) * 0.22f);
        float jump = scored ? 0.3f * std::fabs(sin(waitFrame * 0.2f + i)) : 0;  // The crowd jumps when a goal is scored
        drawSphere(-14.5f + (i % 30), 3.3f + (i / 30) * 0.8f + jump, -26 - (i / 30) * 0.5f, 0.35f);
    }
}

void drawGoal() {
    glColor3f(0.95f, 0.95f, 0.95f);
    drawBox(-GOAL_HALF, GOAL_H / 2, GOAL_Z, 0.2f, GOAL_H, 0.2f);   // Goalposts
    drawBox(GOAL_HALF, GOAL_H / 2, GOAL_Z, 0.2f, GOAL_H, 0.2f);
    drawBox(0, GOAL_H, GOAL_Z, 2 * GOAL_HALF + 0.2f, 0.2f, 0.2f);  // Crossbar
    // Net
    glColor3f(0.75f, 0.75f, 0.75f);
    for (float x = -GOAL_HALF; x <= GOAL_HALF; x += 0.5f)
        drawBox(x, GOAL_H / 2, GOAL_Z - 2, 0.03f, GOAL_H, 0.03f);
    for (float y = 0.5f; y <= GOAL_H; y += 0.5f)
        drawBox(0, y, GOAL_Z - 2, 2 * GOAL_HALF, 0.03f, 0.03f);
    for (float x = -GOAL_HALF; x <= GOAL_HALF; x += 1)
        drawBox(x, GOAL_H, GOAL_Z - 1, 0.03f, 0.03f, 2);
}

// Draw a player: leftLeg and rightLeg are the leg rotation angles
void drawHuman(float r, float g, float b, float leftLeg, float rightLeg, bool armsUp) {
    for (int side = -1; side <= 1; side += 2) {
        glPushMatrix();                       // The leg rotates from the hip
        glTranslatef(side * 0.2f, 1.0f, 0);
        glRotatef(side < 0 ? leftLeg : rightLeg, 1, 0, 0);
        glColor3f(0.1f, 0.1f, 0.1f);
        drawBox(0, -0.5f, 0, 0.25f, 1.0f, 0.25f);
        glPopMatrix();

        glColor3f(0.95f, 0.75f, 0.55f);       // Arms
        if (armsUp) drawBox(side * 0.75f, 1.85f, 0, 0.6f, 0.18f, 0.18f);
        else        drawBox(side * 0.5f, 1.45f, 0, 0.18f, 0.8f, 0.18f);
    }
    glColor3f(r, g, b);
    drawBox(0, 1.5f, 0, 0.75f, 1.0f, 0.4f);   // Body
    glColor3f(0.95f, 0.75f, 0.55f);
    drawSphere(0, 2.35f, 0, 0.33f);           // Head
}

void drawPlayer() {
    bool moving = state == PLAYING && (keys[0] || keys[1] || keys[2] || keys[3]);
    float swing = moving ? 35 * sin(walk) : 0;
    float left = swing, right = -swing;
    if (state == KICKING) {
        // The leg moves backward, then swings forward
        if (kickFrame < 15) right = -kickFrame * 4.0f;
        else                right = -60 + (kickFrame - 15) * 12.0f;
        if (right > 75) right = 75;
        left = 0;
    }
    glPushMatrix();
    glTranslatef(px, 0, pz);
    // The player faces the goal (negative z-axis)
    drawHuman(0.85f, 0.1f, 0.1f, left, right, false);
    glPopMatrix();
}

void drawKeeper() {
    glPushMatrix();
    glTranslatef(keeperX, 0, GOAL_Z + 0.5f);
    if (state == FLYING || state == RESULT)   // The goalkeeper dives toward the ball
        glRotatef(clampf((keeperX - bx) * 25, -45, 45), 0, 0, 1);
    drawHuman(1.0f, 0.8f, 0.0f, 0, 0, true);
    glPopMatrix();
}

void drawWall() {
    float angle = std::atan2(-dirX, -dirZ) * 180 / 3.14159f;   // So the players face the ball
    for (int i = 0; i < WALL_N; i++) {
        float off = (i - (WALL_N - 1) / 2.0f) * WALL_GAP;
        glPushMatrix();
        float jump = (wallJumpFrame > 0) ? 0.85f * std::sin((30 - wallJumpFrame) * 3.14159f / 30.0f) : 0.0f;
        glTranslatef(wallX - dirZ * off, jump, wallZ + dirX * off);
        glRotatef(angle, 0, 1, 0);
        drawHuman(0.1f, 0.2f, 0.85f, 0, 0, false);
        glPopMatrix();
    }
}

void drawBall() {
    glPushMatrix();
    glTranslatef(bx, by, bz);
    glRotatef(roll, 1, 0, 0);                 // The ball spins while moving
    glColor3f(1, 1, 1);
    glutSolidSphere(BALL_R, 24, 24);
    glColor3f(0.05f, 0.05f, 0.05f);           // Black spots
    float d = BALL_R * 0.85f;
    drawSphere(d, 0, 0, 0.11f);  drawSphere(-d, 0, 0, 0.11f);
    drawSphere(0, d, 0, 0.11f);  drawSphere(0, -d, 0, 0.11f);
    drawSphere(0, 0, d, 0.11f);  drawSphere(0, 0, -d, 0.11f);
    glPopMatrix();
}

void drawText(float x, float y, const std::string& s) {
    glRasterPos2f(x, y);
    for (char c : s) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, c);
}

float textWidth(const std::string& s) {       // Text width in screen units
    int w = 0;
    for (char c : s) w += glutBitmapWidth(GLUT_BITMAP_HELVETICA_18, c);
    return w * 100.0f / winW;
}

void drawCentered(float y, const std::string& s) {
    drawText(50 - textWidth(s) / 2, y, s);
}

bool inside(const Button& b, float x, float y) {
    return x >= b.x && x <= b.x + b.w && y >= b.y && y <= b.y + b.h;
}

void drawRect(float x, float y, float w, float h) {
    glBegin(GL_QUADS);
    glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}

void drawButton(const Button& b) {
    glColor3f(1, 1, 1);                                   // Border
    drawRect(b.x - 0.4f, b.y - 0.6f, b.w + 0.8f, b.h + 1.2f);
    if (inside(b, mouseX, mouseY)) glColor3f(0.95f, 0.55f, 0.05f);   // Mouse is hovering over the button
    else                           glColor3f(0.08f, 0.25f, 0.12f);
    drawRect(b.x, b.y, b.w, b.h);
    glColor3f(1, 1, 1);
    drawText(b.x + (b.w - textWidth(b.label)) / 2, b.y + b.h / 2 - 1.2f, b.label);
}

void drawHUD() {
    // Switch to 2D to draw text on the screen
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, 100, 0, 100);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    if (state == MENU || state == CHOOSE) {
        glColor3f(0.05f, 0.05f, 0.15f);
        drawRect(28, 15, 44, 70);                          // Menu background
        glColor3f(1, 0.85f, 0.1f);
        drawCentered(76, "3D FOOTBALL");
        if (state == MENU) {
            drawButton(BTN_START);
        } else {
            glColor3f(1, 1, 1);
            drawCentered(68, "Choose a game mode");
            drawButton(BTN_FREEKICK);
            drawButton(BTN_PENALTY);
            drawButton(BTN_BACK);
        }
    } else {
        glColor3f(0.05f, 0.05f, 0.15f);
        drawRect(0, 0, 100, 8);
        drawRect(0, 92, 48, 8);
        glColor3f(1, 1, 1);
        std::string name = mode == FREEKICK ? "FREE KICKS" : "PENALTIES";
        drawText(2, 95, name + "   Goals: " + std::to_string(goals) + "   Shots: " + std::to_string(shots) + "/" + std::to_string(SHOTS));
        if (mode == FREEKICK)
            drawText(2, 3, "Arrows: move   W/A/S/D: aim   Click SHOOT or SPACE   R: restart   M: menu");
        else
            drawText(2, 3, "Choose SHOOT LEFT or SHOOT RIGHT   R: restart   M: menu");
        drawButton(BTN_MENU);
        if (state == PLAYING) {
            if (mode == PENALTY) {
                drawCentered(31, "Choose a side to shoot:");
                drawButton(BTN_LEFT);
                drawButton(BTN_RIGHT);
            }
            if (mode == FREEKICK) drawButton(BTN_SHOOT);
        }
        glColor3f(1, 1, 1);
        drawCentered(85, message);
        if (mode == FREEKICK && state == PLAYING && message.empty())
            drawCentered(85, "Aim HIGH to beat the wall, or go around it");
        if (shots >= SHOTS && state == RESULT)
            drawCentered(79, "FINISHED! Press R to play again");
    }

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
}

void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();
    gluLookAt(px * 0.4f, 7, pz + 11,   px * 0.4f, 1, -15,   0, 1, 0);  // Camera behind the player
    GLfloat lightPos[] = {5, 15, 5, 1};
    glLightfv(GL_LIGHT0, GL_POSITION, lightPos);

    drawField();
    drawGoal();
    drawKeeper();
    if (mode == FREEKICK) drawWall();
    drawPlayer();
    drawBall();
    if (state == PLAYING) {                   // Aiming marker
        glColor3f(1.0f, 0.2f, 0.9f);
        drawSphere(aimX, aimY, GOAL_Z, 0.18f);
    }
    drawHUD();
    glutSwapBuffers();
}

void movePlayer() {
    // In penalty mode, the player does not move and the ball stays in place
    if (mode == PENALTY) return;

    float dx = (keys[3] - keys[2]) * 0.1f;
    float dz = (keys[1] - keys[0]) * 0.1f;
    if (dx == 0 && dz == 0) return;
    px = clampf(px + dx, -12, 12);
    pz = clampf(pz + dz, -11, 5);
    walk += 0.3f;
}

void shoot() {
    if (state != PLAYING) return;
    // For a free kick, the player must move closer to the ball; in penalty mode, the player stays behind it
    if (mode == FREEKICK && std::hypot(bx - px, bz - pz) > 1.9f) {
        message = "Move closer to the ball!";
        return;
    }
    if (mode == FREEKICK) {
        px = bx; pz = bz + 1.0f;
    }
    kickFrame = 0;
    message = "";
    state = KICKING;
}

void launchBall() {
    float t = 45;                             // Time for the ball to reach the goal (frames)
    vx = (aimX - bx) / t;
    vz = (GOAL_Z - bz) / t;
    vy = (aimY - by) / t + GRAVITY * (t + 1) / 2;
    shots++;
    state = FLYING;
}

void finishShot(const std::string& text) {
    message = text;
    waitFrame = 0;
    state = RESULT;
}

void moveBall() {
    vy -= GRAVITY;
    bx += vx; by += vy; bz += vz;
    roll += vz * 160;
    if (by < BALL_R) {                        // The ball bounces on the ground
        by = BALL_R;
        vy = -vy * 0.5f;
        vx *= 0.97f; vz *= 0.97f;
    }
    if (scored && bz < GOAL_Z - 1.6f) {       // The net stops the ball
        bz = GOAL_Z - 1.6f;
        vx = vz = 0;
    }
}

// Detect when the ball crosses the wall line to trigger the players' jumping animation
bool crossedWall(float oldX, float oldZ) {
    float before = (oldX - wallX) * dirX + (oldZ - wallZ) * dirZ;
    float after  = (bx - wallX) * dirX + (bz - wallZ) * dirZ;
    if (before < 0 && after >= 0) {
        float side = -(bx - wallX) * dirZ + (bz - wallZ) * dirX;
        return std::fabs(side) < WALL_N * WALL_GAP / 2 + BALL_R;
    }
    return false;
}

void update() {
    if (state == MENU || state == CHOOSE) return;
    if (wallJumpFrame > 0) --wallJumpFrame;
    if (state == PLAYING || state == KICKING) {
        keeperX += keeperDir * 0.05f;         // The goalkeeper moves back and forth
        if (keeperX > 2.2f) keeperDir = -1;
        if (keeperX < -2.2f) keeperDir = 1;
    }
    if (state == PLAYING) {
        movePlayer();
    } else if (state == KICKING) {
        kickFrame++;
        if (kickFrame == 22) launchBall();    // The moment the foot touches the ball
    } else if (state == FLYING) {
        keeperX += clampf(aimX - keeperX, -0.055f, 0.055f);
        float oldX = bx, oldZ = bz;
        moveBall();
        if (mode == FREEKICK && crossedWall(oldX, oldZ)) wallJumpFrame = 30;
        // There is no collision with the wall; the players jump while the ball continues toward the goal.
        if (!saved && bz <= GOAL_Z + 0.8f && std::fabs(bx - keeperX) < 1.1f && by < 2.6f) {
            saved = true;
            vz = -vz * 0.4f;
            vx = -vx;
            finishShot("SAVED!");
        } else if (bz <= GOAL_Z) {
            if (std::fabs(bx) < GOAL_HALF - BALL_R && by < GOAL_H - BALL_R) {
                scored = true;
                goals++;
                finishShot("GOOOAL!");
            } else {
                finishShot("MISSED!");
            }
        }
    } else {
        waitFrame++;
        moveBall();
        if (waitFrame > 120 && shots < SHOTS) resetBall();
    }
}

void timer(int) {
    update();
    glutPostRedisplay();
    glutTimerFunc(16, timer, 0);
}

void setKey(int key, bool down) {
    if (key == GLUT_KEY_UP) keys[0] = down;
    if (key == GLUT_KEY_DOWN) keys[1] = down;
    if (key == GLUT_KEY_LEFT) keys[2] = down;
    if (key == GLUT_KEY_RIGHT) keys[3] = down;
}
void keyPressed(int key, int, int) { setKey(key, true); }
void keyReleased(int key, int, int) { setKey(key, false); }

void keyboard(unsigned char key, int, int) {
    if (state == MENU) {
        if (key == 13 || key == ' ') openScreen(CHOOSE);      // Enter
        if (key == 27) exit(0);
        return;
    }
    if (state == CHOOSE) {
        if (key == '1') startMode(FREEKICK);
        if (key == '2') startMode(PENALTY);
        if (key == 27) openScreen(MENU);
        return;
    }
    if (state == PLAYING) {
        if (key == 'a' || key == 'A') aimX = clampf(aimX - 0.4f, -4.8f, 4.8f);
        if (key == 'd' || key == 'D') aimX = clampf(aimX + 0.4f, -4.8f, 4.8f);
        if (key == 'w' || key == 'W') aimY = clampf(aimY + 0.3f, 0.4f, 3.9f);
        if (key == 's' || key == 'S') aimY = clampf(aimY - 0.3f, 0.4f, 3.9f);
        if (key == ' ' && mode == FREEKICK) shoot();
    }
    if (key == 'r' || key == 'R') resetGame();
    if (key == 'm' || key == 'M' || key == 27) openScreen(MENU);
}

void mouseMove(int x, int y) {
    mouseX = x * 100.0f / winW;
    mouseY = 100 - y * 100.0f / winH;
}

void mouseClick(int button, int action, int x, int y) {
    if (button != GLUT_LEFT_BUTTON || action != GLUT_DOWN) return;
    mouseMove(x, y);
    if (state == MENU) {
        if (inside(BTN_START, mouseX, mouseY)) openScreen(CHOOSE);
    } else if (state == CHOOSE) {
        if (inside(BTN_FREEKICK, mouseX, mouseY))     startMode(FREEKICK);
        else if (inside(BTN_PENALTY, mouseX, mouseY)) startMode(PENALTY);
        else if (inside(BTN_BACK, mouseX, mouseY))    openScreen(MENU);
    } else if (state == PLAYING && mode == PENALTY && inside(BTN_LEFT, mouseX, mouseY)) {
        aimX = -3.8f;
        shoot();
    } else if (state == PLAYING && mode == PENALTY && inside(BTN_RIGHT, mouseX, mouseY)) {
        aimX = 3.8f;
        shoot();
    } else if (state == PLAYING && inside(BTN_SHOOT, mouseX, mouseY)) {
        shoot();
    } else if (inside(BTN_MENU, mouseX, mouseY)) {
        openScreen(MENU);
    }
}

void reshape(int w, int h) {
    if (h == 0) h = 1;
    winW = w; winH = h;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(50, (float)w / h, 0.1, 100);
    glMatrixMode(GL_MODELVIEW);
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(900, 600);
    glutCreateWindow("3D Football");

    glClearColor(0.45f, 0.70f, 0.95f, 1);     // Sky color
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    glEnable(GL_NORMALIZE);

    openScreen(MENU);
    glutMouseFunc(mouseClick);
    glutPassiveMotionFunc(mouseMove);
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutSpecialFunc(keyPressed);
    glutSpecialUpFunc(keyReleased);
    glutKeyboardFunc(keyboard);
    glutTimerFunc(16, timer, 0);
    glutMainLoop();
    return 0;
}