#ifndef OBJECTGAME_H
#define OBJECTGAME_H  // Only include this header once

#include "canvasCode.h"

#define DICT_MAX 12            // The chest, two goblins, the torch and eight animations
#define GOBLIN_MAX_HEALTH 30   // How much health each goblin starts with

// This structure stores one object's picture and what happens when the player finds it.
typedef struct Dictionary3D {
    char word[32];        // The name of the object
    const char *stamp[3]; // The picture to draw, one row at a time
    int width;            // How many columns the picture covers
    int height;           // How many rows the picture covers
    int x;                // The picture's leftmost column
    int y;                // The picture's top row
    char relation[32];    // What the object does when the player reaches it
    int effect;           // The amount of health lost or gained, or the animation number
    int alive;            // 1 means the player can still trigger this event
    int health;           // The goblin's health, or 0 for other objects
} Dictionary3D;

// Set up the starting objects and record how many were copied if count is given.
void initDictionary(Dictionary3D dict[], int *count);

// Return 1 for a goblin, even after the player defeats it.
int objectIsGoblin(const Dictionary3D *object);

// Choose a reply using the message, the goblin's health and the player's torch.
const char *goblinReply(const Dictionary3D *goblin, const char *message, int hasTorch);

// Find a living goblin on the player's space or one step up, down, left or right.
// Return its index, or -1 if none is in reach.
int goblinInReach(const Dictionary3D dict[], int count, int x, int y);

// Draw the object on the map without covering walls.
void stampObject(char grid[ROWS][COLS], const Dictionary3D *object);

// Find the top unused object at (x, y), or return NULL if there is none.
Dictionary3D *lookupObject(Dictionary3D dict[], int count, int x, int y);

#endif

