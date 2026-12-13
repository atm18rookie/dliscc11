#ifndef SWARM_H
#define SWARM_H  // Only include this header once

#define NPC_COUNT 6        // The game has 6 bees
#define NPC_MAX_HEALTH 30  // How much health each bee starts with

// The game uses these numbers when it saves and displays each bee's goal.
#define GOAL_CHASE  0  // Fly towards the player
#define GOAL_FLEE   1  // Fly away from the player
#define GOAL_GUARD  2  // Stay in the same space
#define GOAL_WANDER 3  // Move from side to side

// This structure stores one bee's position, health, mood and next move.
typedef struct Npc {
    int x;        // The bee's column
    int y;        // The bee's row
    int dx;       // How many columns to move, from -1 to 1
    int dy;       // How many rows to move, from -1 to 1
    int health;   // How much health the bee has left
    int mood;     // 0 means angry, 1 means coward and 2 means lazy
    int goal;     // What the bee plans to do this turn
    int frame;    // Which symbol to show when the player is close
    int alive;    // 1 means alive, 0 means defeated
    float state;  // How much of a move the bee has saved
    float target; // How much of a move to add this turn
} Npc;

// Start a bee at (x, y) with full health and the given mood.
void npcInit(Npc *bee, int x, int y, int mood);

// Choose a goal based on the bee, the player's position and the torch.
int npcChooseGoal(const Npc *bee, int playerX, int playerY, int playerHasTorch);

// Plan which way the bee will move and how fast it will fly.
void npcThink(Npc *bee, int playerX, int playerY, int playerHasTorch);

// Move the bee one space if it has saved up a full move.
void npcMove(Npc *bee);

// Return 1 if the bee can sting a player at (x, y).
int npcInReach(const Npc *bee, int x, int y);

// Count how many bees can sting the player at (x, y).
int npcCountAdjacent(const Npc swarm[], int count, int x, int y);

// Choose the bee's map symbol, or return a space for a missing or defeated bee.
char npcSymbol(const Npc *bee, int playerX, int playerY);

// Return the name of the goal, or wander if the goal is unknown.
const char *npcGoalName(int goal);

// Return the name of the mood, or lazy if the mood is unknown.
const char *npcMoodName(int mood);

// Choose what the bee says this turn based on its goal and health.
const char *npcTalk(const Npc *bee, unsigned turn);

// Choose the bee's reply to the player's message for this turn.
const char *npcReply(const Npc *bee, const char *sentence, unsigned turn);

#endif

