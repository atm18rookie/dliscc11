#include <stddef.h>

#include "player.h"
#include "gen.h"

// This keeps health between zero and the maximum.
static int boundedHealth(int health) {
    if (health < 0) {
        return 0;
    }
    if (health > PLAYER_MAX_HEALTH) {
        return PLAYER_MAX_HEALTH;
    }
    return health;
}

// This puts the player at (x, y) with the starting health and no torch.
void playerInit(Player *player, int x, int y, int health) {
    if (player == NULL) {
        return;
    }

    player->x = x;
    player->y = y;
    player->health = boundedHealth(health);
    player->torch = 0;
    player->symbol = '@';
}

// This moves the player one space if the way is clear.
void playerMove(Player *player, int dx, int dy) {
    if (player == NULL || isWall(player->x, player->y)) {
        return;
    }

    // Check the step before adding it so the player cannot jump over a wall.
    int horizontal = (dx == -1 || dx == 1) && dy == 0;  // 1 means one space left or right
    int vertical = (dy == -1 || dy == 1) && dx == 0;    // 1 means one space up or down
    if (!horizontal && !vertical) {
        return;
    }

    int nextX = player->x + dx;  // The column the player wants to enter
    int nextY = player->y + dy;  // The row the player wants to enter
    if (!isWall(nextX, nextY)) {
        player->x = nextX;
        player->y = nextY;
    }
}

// This takes away health after a hit and stops at zero.
void damageHealth(int *health, int amount) {
    if (health == NULL) {
        return;
    }

    int current = boundedHealth(*health);  // Health before the hit
    if (amount > 0) {
        if (amount > current) {
            amount = current;
        }
        current -= amount;
    }
    *health = current;
}

// This restores health and stops when the player reaches full health.
void healHealth(int *health, int amount) {
    if (health == NULL) {
        return;
    }

    int current = boundedHealth(*health);        // Health before healing
    int missing = PLAYER_MAX_HEALTH - current;   // How much health the player can get back
    if (amount > 0) {
        if (amount > missing) {
            amount = missing;
        }
        current += amount;
    }
    *health = current;
}

