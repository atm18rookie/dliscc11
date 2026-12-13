#ifndef SWARM_H
#define SWARM_H

// These numbers name the four plans a bee can choose.
#define GOAL_CHASE  0
#define GOAL_FLEE   1
#define GOAL_GUARD  2
#define GOAL_WANDER 3

// This keeps one bee's position, condition, and movement plan together.
typedef struct Npc {
    // Store the column and row on the map.
    int   x, y;
    // Store the planned step along each axis.
    int   dx, dy;
    int   health;
    // Mood 0 is angry, 1 is coward, and 2 is lazy.
    int   mood;
    // Keep the current plan and drawing frame.
    int   goal;
    int   frame;
    // A zero flag means the defeated bee stops acting.
    int   alive;
    // Store the movement saved so far and the share to add this turn.
    float state;
    float target;
} Npc;

// This sets up a new bee at its starting position.
void npcInit(Npc *n, int x, int y, int mood);
// This picks a plan from the bee's scores.
int  npcChooseGoal(const Npc *n, int playerX, int playerY, int playerHasTorch);

// This updates the bee's plan, direction, and pace.
void npcThink(Npc *n, int playerX, int playerY, int playerHasTorch);

// This tries the planned move when enough movement has built up.
void npcMove(Npc *n);
// This counts living bees on the tile and the eight neighboring tiles.
int  npcCountAdjacent(const Npc swarm[], int count, int x, int y);

// This picks the bee's visible map character.
char npcSymbol(const Npc *n, int playerX, int playerY);

// This gives the word for the bee's current plan.
const char *npcGoalName(int goal);
// This gives the word for the bee's mood.
const char *npcMoodName(int mood);
// This gets a normal dialogue line for the bee's plan.
const char *npcTalk(const Npc *n, unsigned turn);
// This gets the bee's response to the supplied words.
const char *npcReply(const Npc *n, const char *sentence, unsigned turn);

#endif
