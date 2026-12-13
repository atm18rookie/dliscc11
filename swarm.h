#ifndef SWARM_H
#define SWARM_H

#define GOAL_CHASE  0
#define GOAL_FLEE   1
#define GOAL_GUARD  2
#define GOAL_WANDER 3

typedef struct Npc {
    int   x, y;
    int   dx, dy;
    int   health;
    int   mood;
    int   goal;
    int   frame;
    int   alive;
    float state;
    float target;
} Npc;

void npcInit(Npc *n, int x, int y, int mood);
int  npcChooseGoal(const Npc *n, int playerX, int playerY, int playerHasTorch);

void npcThink(Npc *n, int playerX, int playerY, int playerHasTorch);

void npcMove(Npc *n);
int  npcCountAdjacent(const Npc swarm[], int count, int x, int y);

char npcSymbol(const Npc *n, int playerX, int playerY);

const char *npcGoalName(int goal);
const char *npcMoodName(int mood);
const char *npcTalk(const Npc *n, unsigned turn);
const char *npcReply(const Npc *n, const char *sentence, unsigned turn);

#endif
