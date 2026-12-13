#ifndef OBJECTGAME_H
#define OBJECTGAME_H
#include "canvasCode.h"

#define DICT_MAX 12
#define GOBLIN_MAX_HEALTH 30

typedef struct Dictionary3D {
    char        word[32];
    const char *stamp[3];
    int         width, height;
    int         layer;
    int         x, y;
    char        relation[32];
    int         effect;
    int         alive;
    int         health;
} Dictionary3D;

void initDictionary(Dictionary3D dict[], int *count);
int objectIsGoblin(const Dictionary3D *obj);
const char *goblinReply(const Dictionary3D *goblin, const char *message, int hasTorch);
int goblinInReach(const Dictionary3D dict[], int count, int x, int y);
void stampObject(char grid[ROWS][COLS], const Dictionary3D *obj);
Dictionary3D *lookupObject(Dictionary3D dict[], int count, int x, int y);

#endif
