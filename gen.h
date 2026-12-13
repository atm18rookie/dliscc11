#ifndef GEN_H
#define GEN_H

#include <stdio.h>

// This is the space for a command and its ending zero byte.
#define COMMAND_LINE_SIZE 64

struct GameState;

// This turns text into a repeatable number.
unsigned hashWord(const char *word);

// This checks whether a tile is blocked or outside the map.
int isWall(int x, int y);

// This gives the shortest route length and its first step if requested.
int shortestPath(int startX, int startY, int goalX, int goalY,
                 int *stepX, int *stepY);

// This returns the floor shade for a tile and frame.
char floorChar(int x, int y, int frame);

// These are the possible results of reading a command line.
typedef enum InputResult {
    INPUT_END,
    INPUT_OK,
    INPUT_INVALID
} InputResult;

// This reads one line from the supplied input stream.
InputResult readInputLine(FILE *stream, char line[], size_t capacity);

// This fills a game record with its starting values.
void gameInit(struct GameState *game);
// This advances the saved random state and returns the next number.
unsigned gameRandom(struct GameState *game);

#endif
