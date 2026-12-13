#ifndef GEN_H
#define GEN_H

#include <stdio.h>

#define COMMAND_LINE_SIZE 64

struct GameState;

unsigned hashWord(const char *word);

int isWall(int x, int y);

int shortestPath(int startX, int startY, int goalX, int goalY,
                 int *stepX, int *stepY);

char floorChar(int x, int y, int frame);

typedef enum InputResult {
    INPUT_END,
    INPUT_OK,
    INPUT_INVALID
} InputResult;

InputResult readInputLine(FILE *stream, char line[], size_t capacity);

void gameInit(struct GameState *game);
unsigned gameRandom(struct GameState *game);

#endif
