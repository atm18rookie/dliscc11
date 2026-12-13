#include <ctype.h>
#include <string.h>
#include "objectGame.h"
#include "actionAnimation.h"
#include "gen.h"

// This sets up the chest, torch, goblins, and decorative action molds.
void initDictionary(Dictionary3D dict[], int *count) {
    int i = 0;
    int index;

    // The chest heals the player, and the goblins each get their own record.
    strcpy(dict[i].word, "chest");
    dict[i].stamp[0] = "##"; dict[i].stamp[1] = "##"; dict[i].stamp[2] = "";

    dict[i].width = 2; dict[i].height = 2;
    dict[i].layer = 0; dict[i].x = 6; dict[i].y = 3;
    strcpy(dict[i].relation, "heal");
    dict[i].effect = 20; dict[i].alive = 1; i++;

    strcpy(dict[i].word, "goblin");
    dict[i].stamp[0] = "gg"; dict[i].stamp[1] = "gg"; dict[i].stamp[2] = "";
    dict[i].width = 2; dict[i].height = 2;
    dict[i].layer = 0; dict[i].x = 20; dict[i].y = 6;
    strcpy(dict[i].relation, "bite");
    dict[i].effect = 10; dict[i].alive = 1; i++;

    // The collectible torch takes up a single tile.
    strcpy(dict[i].word, "torch");
    dict[i].stamp[0] = "t"; dict[i].stamp[1] = ""; dict[i].stamp[2] = "";
    dict[i].width = 1; dict[i].height = 1;
    dict[i].layer = 0; dict[i].x = 30; dict[i].y = 8;
    strcpy(dict[i].relation, "torch");
    dict[i].effect = 0; dict[i].alive = 1; i++;

    strcpy(dict[i].word, "goblin");
    dict[i].stamp[0] = "gg"; dict[i].stamp[1] = "gg"; dict[i].stamp[2] = "";
    dict[i].width = 2; dict[i].height = 2;
    dict[i].layer = 1; dict[i].x = 12; dict[i].y = 9;
    strcpy(dict[i].relation, "bite");
    dict[i].effect = 10; dict[i].alive = 1; i++;

    // These eight molds use their effects to store animation IDs.
    strcpy(dict[i].word, "slash-mold");
    dict[i].stamp[0] = "/>"; dict[i].stamp[1] = "//"; dict[i].stamp[2] = "";
    dict[i].width = 2; dict[i].height = 2; dict[i].layer = 1;
    dict[i].x = 3; dict[i].y = 8; strcpy(dict[i].relation, "action");
    dict[i].effect = ACTION_SLASH; dict[i].alive = 1; i++;

    strcpy(dict[i].word, "stab-mold");
    dict[i].stamp[0] = "->"; dict[i].stamp[1] = "--"; dict[i].stamp[2] = "";
    dict[i].width = 2; dict[i].height = 2; dict[i].layer = 1;
    dict[i].x = 34; dict[i].y = 9; strcpy(dict[i].relation, "action");
    dict[i].effect = ACTION_STAB; dict[i].alive = 1; i++;

    strcpy(dict[i].word, "sting-mold");
    dict[i].stamp[0] = "~*"; dict[i].stamp[1] = "*~"; dict[i].stamp[2] = "";
    dict[i].width = 2; dict[i].height = 2; dict[i].layer = 1;
    dict[i].x = 24; dict[i].y = 3; strcpy(dict[i].relation, "action");
    dict[i].effect = ACTION_STING; dict[i].alive = 1; i++;

    strcpy(dict[i].word, "bite-mold");
    dict[i].stamp[0] = "vv"; dict[i].stamp[1] = "vv"; dict[i].stamp[2] = "";
    dict[i].width = 2; dict[i].height = 2; dict[i].layer = 1;
    dict[i].x = 14; dict[i].y = 4; strcpy(dict[i].relation, "action");
    dict[i].effect = ACTION_BITE; dict[i].alive = 1; i++;

    strcpy(dict[i].word, "heal-mold");
    dict[i].stamp[0] = "++"; dict[i].stamp[1] = "++"; dict[i].stamp[2] = "";
    dict[i].width = 2; dict[i].height = 2; dict[i].layer = 1;
    dict[i].x = 34; dict[i].y = 4; strcpy(dict[i].relation, "action");
    dict[i].effect = ACTION_HEAL; dict[i].alive = 1; i++;

    strcpy(dict[i].word, "guard-mold");
    dict[i].stamp[0] = "[]"; dict[i].stamp[1] = "[]"; dict[i].stamp[2] = "";
    dict[i].width = 2; dict[i].height = 2; dict[i].layer = 1;
    dict[i].x = 9; dict[i].y = 8; strcpy(dict[i].relation, "action");
    dict[i].effect = ACTION_GUARD; dict[i].alive = 1; i++;

    strcpy(dict[i].word, "flee-mold");
    dict[i].stamp[0] = "<-"; dict[i].stamp[1] = "<-"; dict[i].stamp[2] = "";
    dict[i].width = 2; dict[i].height = 2; dict[i].layer = 1;
    dict[i].x = 27; dict[i].y = 9; strcpy(dict[i].relation, "action");
    dict[i].effect = ACTION_FLEE; dict[i].alive = 1; i++;

    strcpy(dict[i].word, "torch-mold");
    dict[i].stamp[0] = "^*"; dict[i].stamp[1] = "**"; dict[i].stamp[2] = "";
    dict[i].width = 2; dict[i].height = 2; dict[i].layer = 1;
    dict[i].x = 15; dict[i].y = 3; strcpy(dict[i].relation, "action");
    dict[i].effect = ACTION_TORCH; dict[i].alive = 1; i++;

    // Only the goblins start with health, even though all objects have an encounter flag.
    for (index = 0; index < i; index++)
        dict[index].health = objectIsGoblin(&dict[index]) ? GOBLIN_MAX_HEALTH : 0;
    *count = i;
}

// This checks whether the object has the goblin bite relation.
int objectIsGoblin(const Dictionary3D *obj) {
    return obj != NULL && strcmp(obj->relation, "bite") == 0;
}

// This finds a complete reply word with no letter or digit next to it.
static int hasReplyWord(const char *text, const char *word) {
    size_t length = strlen(word);
    const char *match = strstr(text, word);

    while (match != NULL) {
        if ((match == text || !isalnum((unsigned char)match[-1])) &&
            !isalnum((unsigned char)match[length]))
            return 1;
        match = strstr(match + 1, word);
    }
    return 0;
}

// This chooses a goblin reply using the message, wounds, and torch flag.
const char *goblinReply(const Dictionary3D *goblin, const char *message, int hasTorch) {
    char lower[COMMAND_LINE_SIZE];
    const char *greeting = "Hello. Mind my corner.";
    size_t i;
    int wounded;

    if (!objectIsGoblin(goblin) || goblin->health <= 0)
        return "There's no reply.";
    wounded = goblin->health < GOBLIN_MAX_HEALTH;
    // A carried torch changes the greeting, with a different line if the goblin is wounded.
    if (hasTorch)
        greeting = wounded ? "I'm hurt. Keep that flame back." : "Keep that flame back.";
    else if (wounded)
        greeting = "Easy. My wounds still sting.";
    if (message == NULL) return greeting;

    // Make a lowercase copy before checking the reply words in order.
    for (i = 0; i + 1 < sizeof lower && message[i] != '\0'; i++)
        lower[i] = (char)tolower((unsigned char)message[i]);
    lower[i] = '\0';

    if (hasReplyWord(lower, "torch") || hasReplyWord(lower, "fire"))
        return hasTorch ? "Lower the torch, please." : "A torch can soften my bite.";
    if (hasReplyWord(lower, "attack") || hasReplyWord(lower, "fight"))
        return wounded ? "I'd rather skip another fight." : "I'd rather talk than fight.";
    if (hasReplyWord(lower, "truce") || hasReplyWord(lower, "peace"))
        return "Fine. Words before teeth.";
    if (hasReplyWord(lower, "chest"))
        return "The chest can mend your wounds.";
    if (hasReplyWord(lower, "hello") || hasReplyWord(lower, "hi") || hasTorch || wounded)
        return greeting;
    return "What do you want to know?";
}

// This checks whether a picture cell contains a visible character.
static int hasObjectInk(const Dictionary3D *obj, int row, int col) {
    const char *line = obj->stamp[row];
    return line != NULL && (size_t)col < strlen(line) && line[col] != ' ';
}

// This checks whether an object covers a walkable map tile.
static int objectCovers(const Dictionary3D *obj, int x, int y) {
    long long row = (long long)y - obj->y;
    long long col = (long long)x - obj->x;
    return !isWall(x, y) && row >= 0 && row < obj->height &&
           row < (long long)(sizeof obj->stamp / sizeof obj->stamp[0]) &&
           col >= 0 && col < obj->width && hasObjectInk(obj, (int)row, (int)col);
}

// This finds the first living goblin on the player tile or one of its four sides.
int goblinInReach(const Dictionary3D dict[], int count, int x, int y) {
    const int neighbors[][2] = {{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    int i;
    size_t step;
    if (isWall(x, y)) return -1;

    for (i = 0; i < count; i++) {
        const Dictionary3D *obj = &dict[i];
        if (!objectIsGoblin(obj) || obj->health <= 0) continue;
        for (step = 0; step < sizeof neighbors / sizeof neighbors[0]; step++)
            if (objectCovers(obj, x + neighbors[step][0], y + neighbors[step][1]))
                return i;
    }
    return -1;
}

// This draws an object using its current state.
void stampObject(char grid[ROWS][COLS], const Dictionary3D *obj) {
    int r, c;
    int openChest = !obj->alive && strcmp(obj->word, "chest") == 0;
    int collectedTorch = !obj->alive && strcmp(obj->word, "torch") == 0;
    int goblin = objectIsGoblin(obj);

    // Keep the used chest and torch visible, as well as living and defeated goblins.
    if (!obj->alive && !openChest && !collectedTorch && !goblin) return;
    for (r = 0; r < obj->height; r++) {
        for (c = 0; c < obj->width; c++) {
            int x = obj->x + c;
            int y = obj->y + r;
            if (objectCovers(obj, x, y)) {
                char symbol = obj->stamp[r][c];
                if (openChest)
                    symbol = c == 0 ? '(' : ')';
                else if (goblin)
                    symbol = obj->health > 0 ? 'g' : 'G';
                stampChar(grid, y, x, symbol);
            }
        }
    }
}

// This finds the first object with an unused encounter on the given tile.
Dictionary3D *lookupObject(Dictionary3D dict[], int count, int x, int y) {
    int i;
    if (isWall(x, y)) return NULL;

    for (i = 0; i < count; i++) {
        Dictionary3D *obj = &dict[i];
        if (obj->alive && objectCovers(obj, x, y))
            return obj;
    }
    return NULL;
}
