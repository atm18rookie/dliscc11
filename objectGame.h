#ifndef OBJECTGAME_H
#define OBJECTGAME_H
#include "canvasCode.h"

// These are the number of object slots and the starting health of a goblin.
#define DICT_MAX 12
#define GOBLIN_MAX_HEALTH 30

// This holds one map object, its picture, and what happens when you reach it.
typedef struct Dictionary3D {
    char        word[32];
    // These pointers hold up to three rows of map art.
    const char *stamp[3];
    int         width, height;
    int         layer;
    // This is the column and row of the picture corner.
    int         x, y;
    char        relation[32];
    // This is an amount for a tile effect or the ID of an animation.
    int         effect;
    // This flag is 1 until the one-time tile event has been used.
    int         alive;
    // This is the goblin health, stored separately from the tile event.
    int         health;
} Dictionary3D;

// This fills the object list and reports how many slots it used.
void initDictionary(Dictionary3D dict[], int *count);
// This checks whether the object is a goblin.
int objectIsGoblin(const Dictionary3D *obj);
// This gives the reply for a goblin and the current situation.
const char *goblinReply(const Dictionary3D *goblin, const char *message, int hasTorch);
// This gives a living goblin index or -1 if none is in reach.
int goblinInReach(const Dictionary3D dict[], int count, int x, int y);
// This draws one object on the map canvas.
void stampObject(char grid[ROWS][COLS], const Dictionary3D *obj);
// This finds an active object on a map tile or returns NULL.
Dictionary3D *lookupObject(Dictionary3D dict[], int count, int x, int y);

#endif
