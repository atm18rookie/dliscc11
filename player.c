#include "canvasCode.h"
#include "player.h"
#include "gen.h"

enum { MAX_HEALTH = 100 };

static int boundedHealth(int health) {
    if (health < 0) return 0;
    if (health > MAX_HEALTH) return MAX_HEALTH;
    return health;
}

void playerInit(Player *p, int x, int y, int health) {
    p->x = x;
    p->y = y;
    p->health = boundedHealth(health);
    p->torch = 0;
    p->symbol = '@';
}

void playerMove(Player *p, int dx, int dy) {
    int nx, ny;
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

void damageHealth(int *health, int amount) {
    int current = boundedHealth(*health);
    if (amount > 0)
        current = amount >= current ? 0 : current - amount;
    *health = current;
}

void healHealth(int *health, int amount) {
    int current = boundedHealth(*health);
    if (amount > 0)
        current = amount >= MAX_HEALTH - current ? MAX_HEALTH : current + amount;
    *health = current;
}
