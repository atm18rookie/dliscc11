#include <ctype.h>
#include <string.h>
#include "swarm.h"
#include "gen.h"

// This sets up one bee at its starting position with full health.
void npcInit(Npc *n, int x, int y, int mood) {
    n->x = x; n->y = y;
    n->dx = 0; n->dy = 0;
    n->health = 30;
    n->mood = mood;
    n->goal = GOAL_WANDER;
    n->frame = 0;
    n->alive = 1;
    n->state = 0.0f;
    n->target = 0.0f;
}

// This measures squared distance so the game can compare ranges without a square root.
static int distanceSquared(int x, int y, int targetX, int targetY) {
    long long dx = (long long)targetX - x;
    long long dy = (long long)targetY - y;
    // An offset beyond ten tiles is outside every range used here.
    if (dx < -10 || dx > 10 || dy < -10 || dy > 10) return 101;
    return (int)(dx * dx + dy * dy);
}

// This scores four possible plans for one bee.
int npcChooseGoal(const Npc *n, int playerX, int playerY, int playerHasTorch) {
    int dist2 = distanceSquared(n->x, n->y, playerX, playerY);

    int chase = 2, flee = 0, guard = 0, wander = 1;

    // A player within five tiles adds chase points, and an angry bee gets one more.
    if (dist2 <= 25) chase += 2;
    if (n->mood == 0) chase += 1;
    // A torch within three tiles or health below 15 makes the bee more likely to flee.
    if (playerHasTorch && dist2 <= 9) flee += 6;
    if (n->health < 15) flee += 6;
    if (n->mood == 1) flee += 1;
    // Middle distances favor guarding, and long distances favor wandering.
    if (dist2 > 25 && dist2 <= 100) guard += 3;
    if (dist2 > 100) wander += 1;
    if (n->mood == 2) wander += 2;

    // Ties go to chase first, then flee, then guard, then wander.
    if (chase >= flee && chase >= guard && chase >= wander) return GOAL_CHASE;
    if (flee >= guard && flee >= wander)                    return GOAL_FLEE;
    if (guard >= wander)                                    return GOAL_GUARD;
    return GOAL_WANDER;
}

// This looks for an open step when the bee cannot retreat directly.
static void chooseOpenRetreat(const Npc *n, int playerX, int playerY, int *dx, int *dy) {
    const int directions[][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    int awayX = (n->x > playerX) - (n->x < playerX);
    int awayY = (n->y > playerY) - (n->y < playerY);
    size_t index;

    // Keep the bee in place if none of the four choices works.
    *dx = 0;
    *dy = 0;
    for (index = 0; index < sizeof directions / sizeof directions[0]; index++) {
        int x = n->x + directions[index][0];
        int y = n->y + directions[index][1];
        // A positive result points away from the player, and zero allows a sideways step.
        int facing = awayX * directions[index][0] + awayY * directions[index][1];

        if (facing >= 0 && !isWall(x, y)) {
            *dx = directions[index][0];
            *dy = directions[index][1];
            return;
        }
    }
}

// This picks a plan, direction, and pace for one living bee.
void npcThink(Npc *n, int playerX, int playerY, int playerHasTorch) {
    int dx = 0, dy = 0;
    int nextX, nextY;
    if (!n->alive || isWall(n->x, n->y)) return;

    n->goal = npcChooseGoal(n, playerX, playerY, playerHasTorch);

    // Work out which way to step toward the player in each direction.
    if (playerX > n->x) dx = 1;
    else if (playerX < n->x) dx = -1;
    if (playerY > n->y) dy = 1;
    else if (playerY < n->y) dy = -1;

    // If a wall blocks the direct chase, try the first step of a shortest path.
    if (n->goal == GOAL_CHASE && isWall(n->x + dx, n->y + dy) &&
        shortestPath(n->x, n->y, playerX, playerY, &nextX, &nextY) > 0) {
        dx = nextX - n->x;
        dy = nextY - n->y;
    } else if (n->goal == GOAL_FLEE) {
        // Reverse the direction to retreat, or find an open side step when needed.
        dx = -dx;
        dy = -dy;
        if ((dx == 0 && dy == 0) || isWall(n->x + dx, n->y + dy)) {
            chooseOpenRetreat(n, playerX, playerY, &dx, &dy);
        }
    } else if (n->goal == GOAL_WANDER) {
        dx = n->frame ? 1 : -1;
        dy = 0;
    } else if (n->goal == GOAL_GUARD) {
        dx = 0;
        dy = 0;
    }

    n->dx = dx;
    n->dy = dy;

    // Chase adds a whole move each turn, while fleeing and wandering add fractions.
    if (n->goal == GOAL_CHASE)       n->target = 1.0f;
    else if (n->goal == GOAL_FLEE)   n->target = 0.5f;
    else if (n->goal == GOAL_WANDER) n->target = 0.34f;
    else                             n->target = 0.0f;
}

// This applies the planned move once the bee has saved enough movement.
void npcMove(Npc *n) {
    int nx, ny;
    if (!n->alive || isWall(n->x, n->y) || n->dx < -1 || n->dx > 1 ||
        n->dy < -1 || n->dy > 1) return;
    // Add this turn's share and wait until the total reaches one move.
    n->state += n->target;
    if (n->state >= 1.0f) {
        nx = n->x + n->dx;
        ny = n->y + n->dy;
        if (!isWall(nx, ny)) {
            n->x = nx;
            n->y = ny;
        }
        // Spend the move and switch the drawing frame even if a wall stopped the bee.
        n->state -= 1.0f;
        n->frame = !n->frame;
    }
}

// This counts the living bees close enough to sting.
int npcCountAdjacent(const Npc swarm[], int count, int x, int y) {
    int i, n = 0;
    for (i = 0; i < count; i++) {
        if (swarm[i].alive) {
            // The same tile and all eight surrounding tiles count.
            long long ddx = (long long)swarm[i].x - x;
            long long ddy = (long long)swarm[i].y - y;
            if (ddx >= -1 && ddx <= 1 && ddy >= -1 && ddy <= 1)
                n++;
        }
    }
    return n;
}

// This picks the map character for a bee based on its range and frame.
char npcSymbol(const Npc *n, int playerX, int playerY) {
    int dist2 = distanceSquared(n->x, n->y, playerX, playerY);
    if (dist2 > 100) return ':';
    if (dist2 > 40)  return '+';
    return n->frame ? '+' : '*';
}

// This turns the bee's plan number into a word for the status line.
const char *npcGoalName(int goal) {
    if (goal == GOAL_CHASE)  return "chase";
    if (goal == GOAL_FLEE)   return "flee";
    if (goal == GOAL_GUARD)  return "guard";
    return "wander";
}

// This turns the bee's mood number into a word for the encounter.
const char *npcMoodName(int mood) {
    if (mood == 0) return "angry";
    if (mood == 1) return "coward";
    return "lazy";
}

// This uses the turn and position to pick one of three lines.
static int dialogueIndex(unsigned turn, int x, int y) {
    int index = (int)(turn % 3u) + x % 3 + y % 3;
    return (index % 3 + 3) % 3;
}

// This picks a special reply to fire or torch and uses the usual line otherwise.
const char *npcReply(const Npc *n, const char *sentence, unsigned turn) {
    static const char *torchScare[3] = { "eep! keep the fire away!",
                                         "not the torch, not the torch!",
                                         "fire bad! fire bad!" };
    char lower[64];
    size_t i;
    if (sentence == NULL) return npcTalk(n, turn);
    // Make a lowercase copy before looking for the words.
    for (i = 0; i + 1 < sizeof lower && sentence[i] != '\0'; i++)
        lower[i] = (char)tolower((unsigned char)sentence[i]);
    lower[i] = '\0';

    if (strstr(lower, "torch") != NULL || strstr(lower, "fire") != NULL)
        return torchScare[dialogueIndex(turn, n->x, 0)];
    return npcTalk(n, turn);
}

// This picks one of the standard lines for the bee's current plan.
const char *npcTalk(const Npc *n, unsigned turn) {

    static const char *chaseLines[3]  = { "bzzz! we smell fear!",
                                          "the swarm hungers!",
                                          "get the shiny one!" };
    static const char *fleeLines[3]   = { "the fire! keep it back!",
                                          "retreat! retreat!",
                                          "too bright, too bright!" };
    static const char *guardLines[3]  = { "this patch is ours.",
                                          "nothing gets past us.",
                                          "we watch. we wait." };
    static const char *wanderLines[3] = { "hmm, nice floor today.",
                                          "just drifting...",
                                          "where was i going?" };
    int pick = dialogueIndex(turn, n->x, n->y);

    if (n->goal == GOAL_CHASE)  return chaseLines[pick];
    if (n->goal == GOAL_FLEE)   return fleeLines[pick];
    if (n->goal == GOAL_GUARD)  return guardLines[pick];
    return wanderLines[pick];
}
