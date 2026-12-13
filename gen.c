#include <ctype.h>
#include <string.h>

#include "canvasCode.h"
#include "gen.h"
#include "saveGame.h"

unsigned hashWord(const char *word) {
    unsigned h;
    for (h = 0; *word != '\0'; word++)
        h = (unsigned char)*word + 31 * h;
    return h;
}

int isWall(int x, int y) {
    if (x <= 0 || x >= COLS - 1 || y <= 0 || y >= ROWS - 1)
        return 1;
    return (x * y) % 13 == 0 && (y % 5) != 0;
}

int shortestPath(int startX, int startY, int goalX, int goalY,
                 int *stepX, int *stepY) {
    typedef struct {
        int x, y, distance;
    } RouteTile;
    const int directions[][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    int visited[ROWS][COLS] = {{0}};
    RouteTile queue[ROWS * COLS];
    int head = 0, tail = 0;

    if (isWall(startX, startY) || isWall(goalX, goalY))
        return -1;
    if (startX == goalX && startY == goalY) {
        if (stepX) *stepX = startX;
        if (stepY) *stepY = startY;
        return 0;
    }

    queue[tail++] = (RouteTile){goalX, goalY, 0};
    visited[goalY][goalX] = 1;
    while (head < tail) {
        RouteTile tile = queue[head++];
        int i;
        for (i = 0; i < 4; i++) {
            int x = tile.x + directions[i][0];
            int y = tile.y + directions[i][1];

            if (isWall(x, y) || visited[y][x])
                continue;
            if (x == startX && y == startY) {
                if (stepX) *stepX = tile.x;
                if (stepY) *stepY = tile.y;
                return tile.distance + 1;
            }
            visited[y][x] = 1;
            queue[tail++] = (RouteTile){x, y, tile.distance + 1};
        }
    }
    return -1;
}

char floorChar(int x, int y, int frame) {
    int v = (x * x + y * y + frame * 37) % 10;
    return intensityToChar(180 + v * 7);
}

void gameInit(GameState *game) {
    int index;

    *game = (GameState){0};
    game->randomState = (uint32_t)hashWord("bitscene");
    playerInit(&game->player, 2, 2, 100);
    initDictionary(game->objects, &game->objectCount);
    for (index = 0; index < NPC_COUNT; index++) {
        npcInit(&game->swarm[index], 8 + index * 4, 5 + index % 3, index % 3);
    }
    for (index = 0; index < STAR_COUNT; index++) {
        spriteInit(&game->stars[index], hashWord("star") + (unsigned)index * 13u,
                   8 + index * 11);
    }
}

unsigned gameRandom(GameState *game) {
    game->randomState = game->randomState * UINT32_C(1103515245) + UINT32_C(12345);
    return (unsigned)((game->randomState / UINT32_C(65536)) % UINT32_C(32768));
}

InputResult readInputLine(FILE *stream, char line[], size_t capacity) {
    size_t length = 0;
    size_t start = 0;
    int invalid = 0;
    int carriageReturn = 0;
    int character;

    if (capacity == 0) {
        return INPUT_INVALID;
    }

    while ((character = fgetc(stream)) != EOF && character != '\n') {
        if (invalid || carriageReturn) {
            invalid = 1;
        } else if (character == '\r') {
            carriageReturn = 1;
        } else if ((character < ' ' && character != '\t') || character == 127 ||
                   length == capacity - 1) {
            invalid = 1;
        } else {
            line[length++] = (char)character;
        }
    }
    line[length] = '\0';

    if (ferror(stream)) {
        return INPUT_END;
    }
    if (invalid) {
        return INPUT_INVALID;
    }
    if (character == EOF && length == 0) {
        return INPUT_END;
    }

    while (start < length && isspace((unsigned char)line[start])) {
        start++;
    }
    while (length > start && isspace((unsigned char)line[length - 1])) {
        length--;
    }
    memmove(line, line + start, length - start);
    line[length - start] = '\0';
    return INPUT_OK;
}
