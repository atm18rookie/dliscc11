#include <ctype.h>
#include <string.h>

#include "actionAnimation.h"
#include "canvasCode.h"
#include "gen.h"
#include "objectGame.h"
#include "saveGame.h"

// This turns a word into a number that the game can use as a seed.
// Multiply by 31 and add each new byte. Keep the full result for the seed.
unsigned hashWord(const char *word) {
    unsigned hash = 0;    // The value so far

    if (word == NULL) {
        return 0;
    }
    while (*word != '\0') {
        hash = hash * 31u + (unsigned char)*word;
        word++;
    }
    return hash;
}

// This checks for a whole word, so "Bee!" matches "bee" but "beetle" does not.
int hasWord(const char *text, const char *word) {
    if (text == NULL || word == NULL || *word == '\0') {
        return 0;
    }

    // Skip a possible match if a letter or digit comes just before it.
    for (const char *start = text; *start != '\0'; start++) {
        if (start != text && isalnum((unsigned char)start[-1])) {
            continue;
        }

        size_t matched = 0;    // How many bytes match so far
        while (word[matched] != '\0' && start[matched] != '\0' &&
               tolower((unsigned char)start[matched]) ==
               tolower((unsigned char)word[matched])) {
            matched++;
        }
        if (word[matched] == '\0' && !isalnum((unsigned char)start[matched])) {
            return 1;
        }
    }
    return 0;
}

// This checks the map edges and the walls in every thirteenth column.
// We leave a gap in those walls every five rows so the player can get through.
int isWall(int x, int y) {
    if (x <= 0 || x >= COLS - 1 || y <= 0 || y >= ROWS - 1) {
        return 1;
    }
    return x % 13 == 0 && y % 5 != 0;
}

// This structure stores the position of one space on the map.
typedef struct Tile {
    int x;    // The column
    int y;    // The row
} Tile;

// This finds the fewest steps to a goal using breadth-first search.
// Search back from the goal. The space beside the start gives the first move.
int shortestPath(int startX, int startY, int goalX, int goalY,
                 int *stepX, int *stepY) {
    // Try right, left, down and up in that order to break ties.
    static const Tile moves[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    Tile frontier[ROWS * COLS];           // Spaces in the order we find them
    unsigned char seen[ROWS][COLS] = {0}; // 1 means the space is already on the list
    int discovered = 1;                   // The goal is the first space on the list
    int distance = 0;                     // Steps from the goal

    if (isWall(startX, startY) || isWall(goalX, goalY)) {
        return -1;
    }
    if (startX == goalX && startY == goalY) {
        if (stepX != NULL) *stepX = startX;
        if (stepY != NULL) *stepY = startY;
        return 0;
    }
    frontier[0] = (Tile){goalX, goalY};
    seen[goalY][goalX] = 1;

    // Check all spaces one step from the goal, then two steps, and so on.
    for (int visited = 0; visited < discovered; distance++) {
        const int layerEnd = discovered;    // Where the next group of spaces starts
        while (visited < layerEnd) {
            const Tile tile = frontier[visited++];    // The space to check
            // Check for a wall first so we never look beyond the edges of the array.
            for (size_t i = 0; i < sizeof moves / sizeof moves[0]; i++) {
                const int x = tile.x + moves[i].x;    // The next column
                const int y = tile.y + moves[i].y;    // The next row
                if (isWall(x, y) || seen[y][x]) {
                    continue;
                }
                if (x == startX && y == startY) {
                    if (stepX != NULL) *stepX = tile.x;
                    if (stepY != NULL) *stepY = tile.y;
                    return distance + 1;
                }
                seen[y][x] = 1;
                frontier[discovered++] = (Tile){x, y};
            }
        }
    }
    return -1;
}

// This picks the floor symbol for one map space in the current frame.
char floorChar(int x, int y, int frame) {
    const int column = x % 10;    // The column in the pattern
    const int row = y % 10;       // The row in the pattern
    // Use small numbers before squaring so large coordinates cannot overflow.
    int shade = (column * column + row * row + (frame % 10) * 37) % 10;
    if (shade < 0) shade += 10;   // Keep the shade between 0 and 9
    return intensityToChar(180 + shade * 7);
}

// This starts a new game with full health, an empty history and a fresh map.
void gameInit(GameState *game) {
    if (game == NULL) {
        return;
    }
    *game = (GameState){0};
    game->randomState = (uint32_t)hashWord("bitscene");
    playerInit(&game->player, 2, 2, PLAYER_MAX_HEALTH);
    initDictionary(game->objects, &game->objectCount);

    // Start the bees four columns apart and give them one of three moods.
    for (int i = 0; i < NPC_COUNT; i++) {
        npcInit(&game->swarm[i], 8 + i * 4, 5 + i % 3, i % 3);
    }

    // Give each star its own starting column and seed.
    for (int i = 0; i < STAR_COUNT; i++) {
        spriteInit(&game->stars[i], hashWord("star") + (unsigned)i * 13u,
                   8 + i * 11);
    }
}

// This gives the game its next random number.
// Save the 32-bit value for the next roll and use bits 16 to 30 for this one.
unsigned gameRandom(GameState *game) {
    if (game == NULL) {
        return 0;
    }
    game->randomState = game->randomState * UINT32_C(1103515245) + UINT32_C(12345);
    return (unsigned)((game->randomState >> 16) & UINT32_C(32767));
}

// This keeps greetings, pictures and offers separate from actions that cost health.
int combatAction(int action) {
    return action == ACTION_ATTACK || action == ACTION_SLASH || action == ACTION_STAB ||
           action == ACTION_CHARM || action == ACTION_SPELL || action == ACTION_LUMA;
}

// This rolls for a normal hit or a critical hit. Magic leaves the next roll alone.
static int attackDamage(GameState *game, int action) {
    if (action == ACTION_CHARM) return CHARM_DAMAGE;
    if (action == ACTION_SPELL) return SPELL_DAMAGE;
    if (action == ACTION_LUMA) return LUNA_DAMAGE;
    return gameRandom(game) % 5u == 0u ? CRITICAL_DAMAGE : NORMAL_DAMAGE;
}

// This gives back only the health that still fits on the player's bar.
static int recoverHealth(Player *player, int amount) {
    int before = player->health;  // Health before picking up the bar or using a charm
    healHealth(&player->health, amount);
    return player->health - before;
}

// This uses the same health and drop rules for map attacks and live chat.
// The caller checks reach first and moves the world once after the whole action.
CombatResult combatHit(GameState *game, ChatKind kind, int index, int action) {
    CombatResult hit = {0};  // No damage means there was no valid hit
    int *health;             // The real health field in the bee or goblin record

    if (game == NULL || game->player.health <= 0 || index < 0 || !combatAction(action)) {
        return hit;
    }
    if (kind == BEE_DIALOGUE) {
        if (index >= NPC_COUNT || !game->swarm[index].alive) return hit;
        health = &game->swarm[index].health;
    } else if (kind == GOBLIN_DIALOGUE) {
        if (index >= game->objectCount || index >= DICT_MAX ||
            !objectIsGoblin(&game->objects[index])) return hit;
        health = &game->objects[index].health;
    } else {
        return hit;
    }

    // A defeated character cannot give us a second drop or use up another roll.
    int before = *health;  // Health left before the attack
    if (before <= 0) return hit;
    damageHealth(health, attackDamage(game, action));
    hit.remaining = *health;
    hit.damage = before - hit.remaining;

    if (kind == BEE_DIALOGUE) {
        game->swarm[index].alive = hit.remaining > 0;
    } else {
        // A goblin's flag is for the first bite. Its health decides if it can fight.
        game->objects[index].alive = 0;
    }
    if (action == ACTION_CHARM) hit.drained = recoverHealth(&game->player, hit.damage);
    if (hit.remaining == 0) hit.recovered = recoverHealth(&game->player, DROP_HEALTH);
    return hit;
}

// The caller picks who gets a turn. A defeated opponent cannot attack or take another turn.
int enemyAttack(GameState *game, ChatKind kind, int index) {
    if (game == NULL || game->player.health <= 0 || index < 0) return 0;

    int damage;  // A sting has a fixed cost and the torch weakens a bite
    if (kind == BEE_DIALOGUE) {
        if (index >= NPC_COUNT || !game->swarm[index].alive ||
            game->swarm[index].health <= 0) return 0;
        damage = STING_DAMAGE;
    } else if (kind == GOBLIN_DIALOGUE) {
        if (index >= DICT_MAX || index >= game->objectCount) return 0;
        Dictionary3D *goblin = &game->objects[index];  // The goblin taking this turn
        if (!objectIsGoblin(goblin) || goblin->health <= 0) return 0;
        goblin->alive = 0;  // This bite also counts as meeting the goblin for the first time
        damage = game->player.torch ? goblin->effect / 2 : goblin->effect;
    } else {
        return 0;
    }

    int before = game->player.health;  // A final hit can only take the health left
    damageHealth(&game->player.health, damage);
    return before - game->player.health;
}

// This reads one line and trims spaces and tabs from both ends.
// Finish reading a bad line so the rest cannot become another command.
InputResult readInputLine(FILE *stream, char line[], size_t capacity) {
    size_t length = 0;       // Bytes kept before trimming
    size_t start = 0;        // Where the text starts
    int invalid = 0;         // 1 means discard this line
    int pendingCR = 0;       // 1 means the last byte was a carriage return
    int ch;                  // An int can hold any input byte or EOF

    if (capacity == 0 || line == NULL || stream == NULL) {
        return INPUT_INVALID;
    }

    while ((ch = fgetc(stream)) != EOF && ch != '\n') {
        if (invalid || pendingCR) {
            invalid = 1;
        } else if (ch == '\r') {
            pendingCR = 1;
        } else if ((ch < ' ' && ch != '\t') || ch > '~' || length == capacity - 1) {
            invalid = 1;
        } else {
            line[length++] = (char)ch;
        }
    }
    line[length] = '\0';
    if (ferror(stream)) {
        line[0] = '\0';
        return INPUT_END;
    }
    if (invalid || (pendingCR && ch == EOF)) {
        line[0] = '\0';
        return INPUT_INVALID;
    }
    if (ch == EOF && length == 0) {
        return INPUT_END;
    }

    // Use memmove because the text can overlap as it shifts to the left.
    while (start < length && isspace((unsigned char)line[start])) start++;
    while (length > start && isspace((unsigned char)line[length - 1])) length--;
    memmove(line, line + start, length - start);
    line[length - start] = '\0';
    return INPUT_OK;
}

// This keeps health between zero and the maximum.
static int boundedHealth(int health) {
    if (health < 0) {
        return 0;
    }
    if (health > PLAYER_MAX_HEALTH) {
        return PLAYER_MAX_HEALTH;
    }
    return health;
}

// This puts the player at (x, y) with the starting health and no torch.
void playerInit(Player *player, int x, int y, int health) {
    if (player == NULL) {
        return;
    }

    player->x = x;
    player->y = y;
    player->health = boundedHealth(health);
    player->torch = 0;
    player->symbol = '@';
}

// This moves the player one space if the way is clear.
void playerMove(Player *player, int dx, int dy) {
    if (player == NULL || isWall(player->x, player->y)) {
        return;
    }

    // Check the step before adding it so the player cannot jump over a wall.
    int horizontal = (dx == -1 || dx == 1) && dy == 0;  // 1 means one space left or right
    int vertical = (dy == -1 || dy == 1) && dx == 0;    // 1 means one space up or down
    if (!horizontal && !vertical) {
        return;
    }

    int nextX = player->x + dx;  // The column the player wants to enter
    int nextY = player->y + dy;  // The row the player wants to enter
    if (!isWall(nextX, nextY)) {
        player->x = nextX;
        player->y = nextY;
    }
}

// This takes away health after a hit and stops at zero.
void damageHealth(int *health, int amount) {
    if (health == NULL) {
        return;
    }

    int current = boundedHealth(*health);  // Health before the hit
    if (amount > 0) {
        if (amount > current) {
            amount = current;
        }
        current -= amount;
    }
    *health = current;
}

// This restores health and stops when the player reaches full health.
void healHealth(int *health, int amount) {
    if (health == NULL) {
        return;
    }

    int current = boundedHealth(*health);        // Health before healing
    int missing = PLAYER_MAX_HEALTH - current;   // How much health the player can get back
    if (amount > 0) {
        if (amount > missing) {
            amount = missing;
        }
        current += amount;
    }
    *health = current;
}

