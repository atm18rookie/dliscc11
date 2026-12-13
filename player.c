#include "canvasCode.h"
#include "player.h"
#include "gen.h"

// This is the most health the player can have.
enum { MAX_HEALTH = 100 };

// This keeps health between zero and the maximum.
static int boundedHealth(int health) {
    if (health < 0) return 0;
    if (health > MAX_HEALTH) return MAX_HEALTH;
    return health;
}

// This gives the player a starting position, health, and map symbol.
void playerInit(Player *p, int x, int y, int health) {
    p->x = x;
    p->y = y;
    p->health = boundedHealth(health);
    p->torch = 0;
    p->symbol = '@';
}

// This moves the player when the requested destination is open.
void playerMove(Player *p, int dx, int dy) {
    int nx, ny;
    // Reject invalid starting coordinates and very large offsets before adding them.
    if (p->x < 0 || p->x >= COLS || p->y < 0 || p->y >= ROWS ||
        dx <= -COLS || dx >= COLS || dy <= -ROWS || dy >= ROWS)
        return;

    nx = p->x + dx;
    ny = p->y + dy;
    if (!isWall(nx, ny)) {
        p->x = nx;
        p->y = ny;
    }

}

// This takes health away and stops at zero.
void damageHealth(int *health, int amount) {
    int current = boundedHealth(*health);
    if (amount > 0)
        current = amount >= current ? 0 : current - amount;
    *health = current;
}

// This adds health up to the maximum.
void healHealth(int *health, int amount) {
    int current = boundedHealth(*health);
    if (amount > 0)
        // Check the room left before adding the healing amount.
        current = amount >= MAX_HEALTH - current ? MAX_HEALTH : current + amount;
    *health = current;
}
