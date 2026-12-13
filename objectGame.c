#include <string.h>

#include "objectGame.h"
#include "actionAnimation.h"
#include "gen.h"

// Keep the objects in this order because saved games use their positions in the list.
// Each row stores one object's picture, location and effect on the player.
static const Dictionary3D startingObjects[] = {
    {"chest",      {"##", "##"}, 2, 2,  6, 3, "heal",   20,           1, 0},
    {"goblin",     {"gg", "gg"}, 2, 2, 20, 6, "bite",   10,           1, GOBLIN_MAX_HEALTH},
    {"torch",      {"t"},        1, 1, 30, 8, "torch",   0,            1, 0},
    {"goblin",     {"gg", "gg"}, 2, 2, 12, 9, "bite",   10,           1, GOBLIN_MAX_HEALTH},

    // These spaces play an animation once. Only the small t gives the player a torch.
    {"slash-mold", {"/>", "//"}, 2, 2,  3, 8, "action", ACTION_SLASH, 1, 0},
    {"stab-mold",  {"->", "--"}, 2, 2, 34, 9, "action", ACTION_STAB,  1, 0},
    {"sting-mold", {"~*", "*~"}, 2, 2, 24, 3, "action", ACTION_STING, 1, 0},
    {"bite-mold",  {"vv", "vv"}, 2, 2, 14, 4, "action", ACTION_BITE,  1, 0},
    {"heal-mold",  {"++", "++"}, 2, 2, 34, 4, "action", ACTION_HEAL,  1, 0},
    {"guard-mold", {"[]", "[]"}, 2, 2,  9, 8, "action", ACTION_GUARD, 1, 0},
    {"flee-mold",  {"<-", "<-"}, 2, 2, 27, 9, "action", ACTION_FLEE,  1, 0},
    {"torch-mold", {"^*", "**"}, 2, 2, 15, 3, "action", ACTION_TORCH, 1, 0}
};

// Check that the dictionary has room for exactly this many objects.
_Static_assert(sizeof startingObjects / sizeof startingObjects[0] == DICT_MAX,
               "Update DICT_MAX when changing the object catalog");

// This copies the starting objects into the new game's dictionary.
// If there is no dictionary to fill, the number copied is zero.
void initDictionary(Dictionary3D dict[], int *count) {
    if (dict != NULL) {
        memcpy(dict, startingObjects, sizeof startingObjects);
    }
    if (count != NULL) {
        *count = dict == NULL ? 0 : DICT_MAX;
    }
}

// This returns 1 for a goblin. The bite animation has its own entry.
int objectIsGoblin(const Dictionary3D *object) {
    return object != NULL && strcmp(object->relation, "bite") == 0;
}

// This chooses a reply using the message, the goblin's health and the player's torch.
// The goblin greets the player before the player types a message.
const char *goblinReply(const Dictionary3D *goblin, const char *message, int hasTorch) {
    if (!objectIsGoblin(goblin) || goblin->health <= 0) {
        return "There's no reply.";
    }

    int wounded = goblin->health < GOBLIN_MAX_HEALTH;  // 1 means this goblin has lost health
    const char *greeting = "Hello. Mind my corner.";   // What a healthy goblin says at first
    if (hasTorch) {
        greeting = wounded ? "I'm hurt. Keep that flame back." : "Keep that flame back.";
    } else if (wounded) {
        greeting = "Easy. My wounds still sting.";
    }
    if (message == NULL) {
        return greeting;
    }

    // Check whole words so the "hi" in "this" does not count as a greeting.
    if (hasWord(message, "torch") || hasWord(message, "fire")) {
        return hasTorch ? "Lower the torch, please." : "A torch can soften my bite.";
    }
    if (hasWord(message, "attack") || hasWord(message, "fight")) {
        return wounded ? "I'd rather skip another fight." : "I'd rather talk than fight.";
    }
    if (hasWord(message, "truce") || hasWord(message, "peace")) {
        return "Fine. Words before teeth.";
    }
    if (hasWord(message, "chest")) {
        return "The chest can mend your wounds.";
    }
    if (hasWord(message, "hello") || hasWord(message, "hi") || hasTorch || wounded) {
        return greeting;
    }
    return "What do you want to know?";
}

// This checks whether the object's picture covers the space at (x, y).
// The map, pickups and fights all use this check so blank spaces never count.
static int objectCovers(const Dictionary3D *object, int x, int y) {
    // Check both positions before working out how far apart they are.
    if (isWall(x, y) || isWall(object->x, object->y)) {
        return 0;
    }

    int row = y - object->y;  // How far down the picture we are
    int col = x - object->x;  // How far across the picture we are
    if (row < 0 || row >= object->height || col < 0 || col >= object->width ||
        (size_t)row >= sizeof object->stamp / sizeof object->stamp[0]) {
        return 0;
    }

    const char *line = object->stamp[row];  // The row to check, which may be shorter than the others
    return line != NULL && (size_t)col < strlen(line) && line[col] != ' ';
}

// This finds the first living goblin the player can reach, or returns -1.
// A goblin can still fight after it has used its first bite.
int goblinInReach(const Dictionary3D dict[], int count, int x, int y) {
    // Check the player's space and the four spaces above, below and to either side.
    static const int neighbours[][2] = {{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    if (dict == NULL || count < 1 || count > DICT_MAX || isWall(x, y)) {
        return -1;
    }

    // The player can talk to or fight the goblin at this index.
    for (int index = 0; index < count; index++) {
        const Dictionary3D *object = &dict[index];  // The object we are checking
        if (!objectIsGoblin(object) || object->health <= 0) {
            continue;
        }

        // Try each space in turn because a goblin covers several spaces.
        for (size_t step = 0; step < sizeof neighbours / sizeof neighbours[0]; step++) {
            if (objectCovers(object, x + neighbours[step][0], y + neighbours[step][1])) {
                return index;
            }
        }
    }
    return -1;
}

// This draws an object on the map and skips any animation the player has used.
void stampObject(char grid[ROWS][COLS], const Dictionary3D *object) {
    if (grid == NULL || object == NULL || isWall(object->x, object->y)) {
        return;
    }
    if (!object->alive && strcmp(object->relation, "action") == 0) {
        return;
    }

    // An open chest looks like parentheses. A defeated goblin appears as a capital G.
    int openChest = !object->alive && strcmp(object->word, "chest") == 0;
    int goblin = objectIsGoblin(object);

    // Stop at the edge of the map even if the picture would go past it.
    for (int row = 0; row < object->height && row < ROWS - object->y; row++) {
        for (int col = 0; col < object->width && col < COLS - object->x; col++) {
            int x = object->x + col;  // The map column to draw in
            int y = object->y + row;  // The map row to draw in
            if (!objectCovers(object, x, y)) {
                continue;
            }

            char symbol = object->stamp[row][col];  // The character in the original picture
            if (openChest) {
                symbol = col == 0 ? '(' : ')';
            } else if (goblin) {
                symbol = object->health > 0 ? 'g' : 'G';
            }
            stampChar(grid, y, x, symbol);
        }
    }
}

// This finds the top unused object at (x, y), or returns NULL if none is there.
Dictionary3D *lookupObject(Dictionary3D dict[], int count, int x, int y) {
    if (dict == NULL || count < 1 || count > DICT_MAX || isWall(x, y)) {
        return NULL;
    }

    // Check the last picture first because it covers the one underneath at (15, 4).
    for (int index = count - 1; index >= 0; index--) {
        Dictionary3D *object = &dict[index];  // The next object to check
        if (object->alive && objectCovers(object, x, y)) {
            return object;
        }
    }
    return NULL;
}

