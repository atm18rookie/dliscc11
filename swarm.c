#include <stddef.h>

#include "swarm.h"
#include "gen.h"

#define TORCH_RANGE 3  // A torch scares bees up to 3 spaces away
#define CHASE_RANGE 5  // Bees are more likely to chase within 5 spaces
#define GUARD_RANGE 10 // Bees can guard up to 10 spaces from the player

// This starts a bee at (x, y) with full health and the given mood.
void npcInit(Npc *bee, int x, int y, int mood) {
    if (bee == NULL) {
        return;
    }

    bee->x = x;
    bee->y = y;
    bee->dx = 0;
    bee->dy = 0;
    bee->health = NPC_MAX_HEALTH;
    bee->mood = mood;
    bee->goal = GOAL_WANDER;
    bee->frame = 0;
    bee->alive = 1;
    bee->state = 0.0f;
    bee->target = 0.0f;
}

// This returns 1 if the bee is alive and has health left.
static int livingBee(const Npc *bee) {
    return bee != NULL && bee->alive && bee->health > 0;
}

// This works out the square of the distance from the bee to (x, y).
// Beyond guarding range, we only need to know the player is too far away.
static int distanceSquared(const Npc *bee, int x, int y) {
    // Use long long for the difference and check its size before squaring it.
    long long dx = (long long)x - bee->x;  // How many columns apart they are
    long long dy = (long long)y - bee->y;  // How many rows apart they are
    if (dx < -GUARD_RANGE || dx > GUARD_RANGE || dy < -GUARD_RANGE || dy > GUARD_RANGE) {
        return GUARD_RANGE * GUARD_RANGE + 1;
    }
    return (int)(dx * dx + dy * dy);
}

// This scores the bee's choices and returns the goal with the most points.
// If scores tie, try chase first, then flee, guard and wander.
int npcChooseGoal(const Npc *bee, int playerX, int playerY, int playerHasTorch) {
    if (!livingBee(bee)) {
        return GOAL_WANDER;
    }

    // Compare squared distances so we do not need to take a square root.
    int rangeSquared = distanceSquared(bee, playerX, playerY);
    int chase = 2;   // Angry bees get an extra point for chasing
    int flee = 0;    // A nearby torch or low health makes the bee flee
    int guard = 0;   // Bees guard when the player is just beyond chasing range
    int wander = 1;  // Lazy bees get extra points for wandering

    if (rangeSquared <= CHASE_RANGE * CHASE_RANGE) {
        chase += 2;
    } else if (rangeSquared <= GUARD_RANGE * GUARD_RANGE) {
        guard += 3;
    } else {
        wander++;
    }
    if (playerHasTorch && rangeSquared <= TORCH_RANGE * TORCH_RANGE) {
        flee += 6;
    }
    if (bee->health < NPC_MAX_HEALTH / 2) {
        flee += 6;
    }
    if (bee->mood == 0) {
        chase++;
    } else if (bee->mood == 1) {
        flee++;
    } else if (bee->mood == 2) {
        wander += 2;
    }

    if (chase >= flee && chase >= guard && chase >= wander) {
        return GOAL_CHASE;
    }
    if (flee >= guard && flee >= wander) {
        return GOAL_FLEE;
    }
    if (guard >= wander) {
        return GOAL_GUARD;
    }
    return GOAL_WANDER;
}

// This returns 1 or -1 for one step towards the target, or 0 if already there.
// Comparing the numbers avoids overflow when they are far apart.
static int stepTowards(int from, int target) {
    if (target > from) {
        return 1;
    }
    if (target < from) {
        return -1;
    }
    return 0;
}

// This looks for another way out if the bee cannot fly straight back.
// The bee takes the first open step that keeps it from getting closer.
static void chooseOpenRetreat(Npc *bee, int playerX, int playerY) {
    // Try right, left, down and up in that order.
    static const int directions[][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    int awayX = stepTowards(playerX, bee->x);  // Left or right, away from the player
    int awayY = stepTowards(playerY, bee->y);  // Up or down, away from the player

    // Leave both changes at zero if the bee has no safe way out.
    bee->dx = 0;
    bee->dy = 0;
    for (size_t step = 0; step < sizeof directions / sizeof directions[0]; step++) {
        int dx = directions[step][0];  // The change in column to try
        int dy = directions[step][1];  // The change in row to try
        // A negative result means this step would take the bee towards the player.
        int facing = awayX * dx + awayY * dy;
        if (facing >= 0 && !isWall(bee->x + dx, bee->y + dy)) {
            bee->dx = dx;
            bee->dy = dy;
            return;
        }
    }
}

// This chooses where the bee will go and how fast it will move this turn.
void npcThink(Npc *bee, int playerX, int playerY, int playerHasTorch) {
    if (!livingBee(bee) || isWall(bee->x, bee->y) || isWall(playerX, playerY)) {
        return;
    }

    bee->goal = npcChooseGoal(bee, playerX, playerY, playerHasTorch);
    // Changing both the row and the column lets the bee fly diagonally.
    bee->dx = stepTowards(bee->x, playerX);
    bee->dy = stepTowards(bee->y, playerY);

    if (bee->goal == GOAL_CHASE) {
        bee->target = 1.0f;
        // Look for a way around the wall only if it blocks the direct route.
        if (isWall(bee->x + bee->dx, bee->y + bee->dy)) {
            int nextX, nextY;  // The next space on one of the shortest routes
            if (shortestPath(bee->x, bee->y, playerX, playerY, &nextX, &nextY) > 0) {
                bee->dx = nextX - bee->x;
                bee->dy = nextY - bee->y;
            }
        }
    } else if (bee->goal == GOAL_FLEE) {
        // Fly the other way at half speed, one space every two turns.
        bee->target = 0.5f;
        bee->dx = -bee->dx;
        bee->dy = -bee->dy;
        if ((bee->dx == 0 && bee->dy == 0) || isWall(bee->x + bee->dx, bee->y + bee->dy)) {
            chooseOpenRetreat(bee, playerX, playerY);
        }
    } else if (bee->goal == GOAL_WANDER) {
        // The bee changes direction with each frame and moves about every third turn.
        bee->target = 0.34f;
        bee->dx = bee->frame ? 1 : -1;
        bee->dy = 0;
    } else {
        // A guarding bee stays where it is and keeps any part of a move it has saved.
        bee->target = 0.0f;
        bee->dx = 0;
        bee->dy = 0;
    }
}

// This lets the bee try one step when it has saved up a full move.
void npcMove(Npc *bee) {
    if (!livingBee(bee) || isWall(bee->x, bee->y)) {
        return;
    }
    if (bee->dx < -1 || bee->dx > 1 || bee->dy < -1 || bee->dy > 1) {
        return;
    }
    // Checking both limits this way also rejects NaN, which fails both comparisons.
    if (!(bee->state >= 0.0f && bee->state <= 1.0f &&
          bee->target >= 0.0f && bee->target <= 1.0f)) {
        return;
    }

    bee->state += bee->target;
    if (bee->state < 1.0f) {
        return;
    }

    int nextX = bee->x + bee->dx;  // The column the bee is trying to reach
    int nextY = bee->y + bee->dy;  // The row the bee is trying to reach
    if (!isWall(nextX, nextY)) {
        bee->x = nextX;
        bee->y = nextY;
    }

    // Change the frame even at a wall so a wandering bee turns around.
    bee->state -= 1.0f;
    bee->frame = !bee->frame;
}

// This checks whether a living bee is close enough to sting at (x, y).
int npcInReach(const Npc *bee, int x, int y) {
    if (!livingBee(bee) || isWall(bee->x, bee->y) || isWall(x, y)) {
        return 0;
    }
    // A diagonal step counts too. Its squared distance is 1 + 1.
    return distanceSquared(bee, x, y) <= 2;
}

// This counts how many bees can sting the player at (x, y).
// Return zero if the list is missing or the number of bees is out of range.
int npcCountAdjacent(const Npc swarm[], int count, int x, int y) {
    if (swarm == NULL || count < 1 || count > NPC_COUNT) {
        return 0;
    }

    int nearby = 0;  // How many bees can sting so far
    // Count each bee because several bees can share one space.
    for (int index = 0; index < count; index++) {
        if (npcInReach(&swarm[index], x, y)) {
            nearby++;
        }
    }
    return nearby;
}

// This chooses the bee's map symbol based on how far away the player is.
char npcSymbol(const Npc *bee, int playerX, int playerY) {
    if (!livingBee(bee)) {
        return ' ';
    }

    int rangeSquared = distanceSquared(bee, playerX, playerY);  // The square of the distance to the player
    if (rangeSquared > GUARD_RANGE * GUARD_RANGE) {
        return ':';
    }
    if (rangeSquared > 40) {
        return '+';
    }
    return bee->frame ? '+' : '*';
}

// This returns the name of the bee's goal for the status line.
const char *npcGoalName(int goal) {
    if (goal == GOAL_CHASE) {
        return "chase";
    }
    if (goal == GOAL_FLEE) {
        return "flee";
    }
    if (goal == GOAL_GUARD) {
        return "guard";
    }
    return "wander";
}

// This names the bee's mood when it meets the player.
const char *npcMoodName(int mood) {
    if (mood == 0) {
        return "angry";
    }
    if (mood == 1) {
        return "coward";
    }
    return "lazy";
}

// This uses the turn and the bee's position to pick line 0, 1 or 2.
static int dialogueIndex(unsigned turn, int x, int y) {
    // Take the remainder first so the sum stays small even after many turns.
    int index = (int)(turn % 3u) + x % 3 + y % 3;
    return (index % 3 + 3) % 3;
}

// This gives a special reply if the player mentions a torch or fire.
const char *npcReply(const Npc *bee, const char *sentence, unsigned turn) {
    // These are the three things a bee can say about fire.
    static const char *const torchScare[] = {
        "eep! keep the fire away!", "not the torch, not the torch!", "fire bad! fire bad!"
    };
    if (!livingBee(bee)) {
        return "There's no reply.";
    }
    if (sentence != NULL && (hasWord(sentence, "torch") || hasWord(sentence, "fire"))) {
        return torchScare[dialogueIndex(turn, bee->x, 0)];
    }
    return npcTalk(bee, turn);
}

// This chooses what the bee says based on its goal, health and the turn.
const char *npcTalk(const Npc *bee, unsigned turn) {
    // Each row has three lines for one goal. The turn and position decide which to use.
    static const char *const lines[][3] = {
        [GOAL_CHASE] = {"bzzz! we smell fear!", "the swarm hungers!", "get the shiny one!"},
        [GOAL_FLEE] = {"the fire! keep it back!", "retreat! retreat!", "too bright, too bright!"},
        [GOAL_GUARD] = {"this patch is ours.", "nothing gets past us.", "we watch. we wait."},
        [GOAL_WANDER] = {"hmm, nice floor today.", "just drifting...", "where was i going?"}
    };
    // A wounded bee can flee before the player finds the torch.
    static const char *const wounded[] = {
        "ouch! my wings hurt!", "retreat! retreat!", "let me get away!"
    };
    if (!livingBee(bee)) {
        return "There's no reply.";
    }

    int pick = dialogueIndex(turn, bee->x, bee->y);  // Which of the three lines the bee says
    int goal = bee->goal;                          // Which row of replies to use
    if (goal == GOAL_FLEE && bee->health < NPC_MAX_HEALTH / 2) {
        return wounded[pick];
    }
    if (goal < GOAL_CHASE || goal > GOAL_WANDER) {
        goal = GOAL_WANDER;
    }
    return lines[goal][pick];
}

