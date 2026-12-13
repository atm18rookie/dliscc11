#include <ctype.h>
#include <errno.h>
#include <float.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Use the Windows file functions when building for Windows directly.
#if defined(_WIN32) && !defined(__CYGWIN__) && !defined(__MSYS__)
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#include <windows.h>
#define WINDOWS_SAVE
#endif

#include "gen.h"
#include "saveGame.h"

#define SAVE_PATH "save.txt"
#define GOBLIN_HEALTH_TAG "goblin-health"

// This tries numbered names until it opens a new temporary save file.
static FILE *openSave(char path[32]) {
    for (int i = 0; i < 64; i++) {
        snprintf(path, 32, SAVE_PATH ".tmp.%d", i);
#ifdef WINDOWS_SAVE
        int fd = _open(path, _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY, _S_IREAD | _S_IWRITE);
        FILE *fp = fd < 0 ? NULL : _fdopen(fd, "wb");
        if (fd >= 0 && fp == NULL) {
            _close(fd);
            remove(path);
            return NULL;
        }
#else
        FILE *fp = fopen(path, "wbx");
#endif
        if (fp != NULL || errno != EEXIST) return fp;
    }
    return NULL;
}

// This puts the completed temporary file in place of save.txt.
static int replaceSave(const char *path) {
#ifdef WINDOWS_SAVE
    return MoveFileExA(path, SAVE_PATH, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return rename(path, SAVE_PATH) == 0;
#endif
}

// This checks whether a byte is allowed in a saved line of text.
static int isTextByte(int ch) {
    return (ch >= ' ' || ch == '\t') && ch != 127;
}

// This checks that the text ends inside the space reserved for it.
static int validText(const char *text, size_t size) {
    for (size_t i = 0; i < size; i++) {
        unsigned char ch = (unsigned char)text[i];
        if (ch == '\0') return 1;
        if (!isTextByte(ch)) return 0;
    }
    return 0;
}

// This checks that the player, world, and saved records have usable values.
static int validState(const GameState *game) {
    const Player *p = &game->player;
    if (isWall(p->x, p->y) || p->health < 0 || p->health > 100 ||
        (unsigned)p->torch > 1 || game->objectCount != DICT_MAX ||
        game->history.count > HISTORY_CAPACITY || game->history.next >= HISTORY_CAPACITY ||
        (game->history.count < HISTORY_CAPACITY && game->history.next != game->history.count) ||
        game->chat.count > CHAT_RECENT_MAX || (unsigned)game->scenario.available > 1)
        return 0;

    for (int i = 0; i < NPC_COUNT; i++) {
        const Npc *n = &game->swarm[i];
        if (isWall(n->x, n->y) || n->health < 0 || n->health > 30 ||
            (unsigned)n->mood > 2 || (unsigned)n->alive > 1 ||
            n->dx < -1 || n->dx > 1 || n->dy < -1 || n->dy > 1 ||
            (unsigned)n->goal > GOAL_WANDER || (unsigned)n->frame > 1 ||
            !(n->state >= 0 && n->state <= 1 && n->target >= 0 && n->target <= 1))
            return 0;
    }
    for (int i = 0; i < DICT_MAX; i++) {
        const Dictionary3D *obj = &game->objects[i];
        int maxHealth = objectIsGoblin(obj) ? GOBLIN_MAX_HEALTH : 0;
        if (isWall(obj->x, obj->y) || (unsigned)obj->alive > 1 ||
            obj->width < 1 || obj->width > COLS - obj->x ||
            obj->height < 1 || obj->height > ROWS - obj->y ||
            obj->health < 0 || obj->health > maxHealth ||
            (obj->alive && obj->health != maxHealth))
            return 0;
    }
    for (int i = 0; i < STAR_COUNT; i++) {
        const Sprite *s = &game->stars[i];
        if (s->x < 1 || s->x >= COLS - 1 || s->y < 1 || s->y >= ROWS - 1 ||
            s->vy < -ROWS || s->vy > ROWS || (unsigned)s->frame > 2)
            return 0;
    }
    for (size_t i = 0; i < HISTORY_CAPACITY; i++)
        if (!validText(game->history.entries[i], HISTORY_ENTRY_SIZE)) return 0;
    for (size_t i = 0; i < CHAT_RECENT_MAX; i++)
        if (!validText(game->chat.who[i], CHAT_WHO_CAPACITY) ||
            !validText(game->chat.text[i], CHAT_TEXT_CAPACITY))
            return 0;
    if (game->scenario.available)
        for (int row = 0; row < SCEN_ROWS; row++)
            for (int col = 0; col < SCEN_COLS; col++) {
                char pixel = game->scenario.image[row][col];
                if (pixel == '\0' || strchr(" .:-=+*#%@", pixel) == NULL) return 0;
            }
    return 1;
}

// This writes all goblin health values when one of them has taken damage.
static void writeGoblinHealth(FILE *fp, const GameState *game) {
    int changed = 0;
    for (int i = 0; i < game->objectCount; i++) {
        const Dictionary3D *obj = &game->objects[i];
        if (objectIsGoblin(obj) && obj->health != GOBLIN_MAX_HEALTH) {
            changed = 1;
            break;
        }
    }
    if (!changed) return;

    fputs(GOBLIN_HEALTH_TAG, fp);
    for (int i = 0; i < game->objectCount; i++) {
        const Dictionary3D *obj = &game->objects[i];
        if (objectIsGoblin(obj)) fprintf(fp, " %d", obj->health);
    }
    fputc('\n', fp);
}

// This writes the player, world, and recent chat to the open save file.
static void writeGame(FILE *fp, const GameState *game) {
    int i, row, col;

    fprintf(fp, "player %d %d %d %d\n",
            game->player.x, game->player.y,
            game->player.health, game->player.torch);

    for (i = 0; i < NPC_COUNT; i++) {
        fprintf(fp, "npc %d %d %d %d %d %d %d %d %d %.*g %.*g\n",
                game->swarm[i].x, game->swarm[i].y,
                game->swarm[i].health, game->swarm[i].mood,
                game->swarm[i].alive, game->swarm[i].dx,
                game->swarm[i].dy, game->swarm[i].goal,
                game->swarm[i].frame, FLT_DECIMAL_DIG, (double)game->swarm[i].state,
                FLT_DECIMAL_DIG, (double)game->swarm[i].target);
    }

    for (i = 0; i < game->objectCount; i++) {
        fprintf(fp, "obj %d %d %d\n",
                game->objects[i].x, game->objects[i].y,
                game->objects[i].alive);
    }

    for (i = 0; i < STAR_COUNT; i++) {
        fprintf(fp, "star %d %d %d %d\n",
                game->stars[i].x, game->stars[i].y,
                game->stars[i].vy, game->stars[i].frame);
    }

    // Keep the turn and the current random number so combat can continue after a load.
    fprintf(fp, "world %u %" PRIu32 "\n", game->turn, game->randomState);

    fprintf(fp, "history %zu %zu\n", game->history.count, game->history.next);
    for (i = 0; i < (int)HISTORY_CAPACITY; i++) {
        fprintf(fp, "entry\n%s\n", game->history.entries[i]);
    }

    fprintf(fp, "chat %zu\n", game->chat.count);
    for (i = 0; i < (int)CHAT_RECENT_MAX; i++) {
        fprintf(fp, "message\n%s\n%s\n", game->chat.who[i], game->chat.text[i]);
    }

    fprintf(fp, "scenario %d\n", game->scenario.available);
    if (game->scenario.available) {
        for (row = 0; row < SCEN_ROWS; row++) {
            for (col = 0; col < SCEN_COLS; col++)
                fputc(game->scenario.image[row][col], fp);
            fputc('\n', fp);
        }
    }
    writeGoblinHealth(fp, game);
}

// This writes the new save to a temporary file and checks that it finished.
int saveGame(const GameState *game) {
    char path[32];
    if (game == NULL || !validState(game)) return 0;

    FILE *fp = openSave(path);
    if (fp == NULL) return 0;

    writeGame(fp, game);
    // Check that writing and closing worked before replacing the old save.
    int written = !ferror(fp);
    if (fclose(fp) == 0 && written && replaceSave(path)) return 1;

    remove(path);
    return 0;
}

// This accepts a newline on its own or after a carriage return.
static int isLineEnd(FILE *fp, int ch) {
    if (ch == '\r') ch = fgetc(fp);
    return ch == '\n';
}

// This reads a complete line that fits in the space given to it.
static int readLine(FILE *fp, char *buf, size_t size) {
    size_t len = 0;
    int ch;

    while ((ch = fgetc(fp)) != EOF && ch != '\n' && ch != '\r') {
        if (!isTextByte(ch) || len + 1 >= size) return 0;
        buf[len++] = (char)ch;
    }
    buf[len] = '\0';
    return isLineEnd(fp, ch);
}

// This skips whitespace and returns the next byte or the end of the file.
static int nextNonspace(FILE *fp) {
    int ch;
    do {
        ch = fgetc(fp);
    } while (isspace(ch));
    return ch;
}

// This reads the optional goblin health line at the end of the save.
static int readGoblinHealth(FILE *fp, GameState *game) {
    int ch = nextNonspace(fp);
    // A save that ends here uses the starting health for each goblin.
    if (ch == EOF) return !ferror(fp);

    char line[sizeof GOBLIN_HEALTH_TAG + DICT_MAX * 4];
    size_t tagLength = sizeof GOBLIN_HEALTH_TAG - 1;
    if (ungetc(ch, fp) == EOF || !readLine(fp, line, sizeof line) ||
        strncmp(line, GOBLIN_HEALTH_TAG, tagLength) != 0)
        return 0;

    const char *value = line + tagLength;
    for (int i = 0; i < game->objectCount; i++) {
        Dictionary3D *obj = &game->objects[i];
        if (!objectIsGoblin(obj)) continue;
        if (!isspace((unsigned char)*value)) return 0;

        char *end;
        errno = 0;
        long health = strtol(value, &end, 10);
        if (errno != 0 || end == value || health < 0 || health > GOBLIN_MAX_HEALTH)
            return 0;
        obj->health = (int)health;
        value = end;
    }
    while (isspace((unsigned char)*value)) value++;
    return *value == '\0' && nextNonspace(fp) == EOF && !ferror(fp);
}

// This reads one whole word of up to 31 bytes from the save.
static int readWord(FILE *fp, char word[32]) {
    int start, end;
    if (fscanf(fp, " %n%31s%n", &start, word, &end) != 1 ||
        strlen(word) != (size_t)(end - start))
        return 0;

    int ch = fgetc(fp);
    return isspace(ch) && ungetc(ch, fp) != EOF;
}

// This checks that the next word is the name of the expected record.
static int readTag(FILE *fp, const char *tag) {
    char word[32];
    return readWord(fp, word) && strcmp(word, tag) == 0;
}

// This reads the numbers for the fields listed by the caller.
static int readInts(FILE *fp, int *const fields[], size_t count) {
    for (size_t i = 0; i < count; i++) {
        char word[32], *end;
        if (!readWord(fp, word)) return 0;
        errno = 0;
        long value = strtol(word, &end, 10);
        if (errno != 0 || end == word || *end != '\0' || value < INT_MIN || value > INT_MAX)
            return 0;
        *fields[i] = (int)value;
    }
    return 1;
}

// This reads a whole number from zero up to the given limit.
static int readCounter(FILE *fp, uintmax_t *number, uintmax_t maximum) {
    char word[32], *end;
    if (!readWord(fp, word) || word[0] == '-') return 0;
    errno = 0;
    uintmax_t value = strtoumax(word, &end, 10);
    if (errno != 0 || end == word || *end != '\0' || value > maximum) return 0;
    *number = value;
    return 1;
}

// This reads one complete number for a bee's movement.
static int readFloat(FILE *fp, float *value) {
    char word[32], *end;
    if (!readWord(fp, word)) return 0;
    *value = strtof(word, &end);
    return end != word && *end == '\0';
}

// This reads the game records in the same order they were saved.
static int readGame(FILE *fp, GameState *game) {
    Player *p = &game->player;
    int *player[] = {&p->x, &p->y, &p->health, &p->torch};
    if (!readTag(fp, "player") || !readInts(fp, player, 4)) return 0;

    for (int i = 0; i < NPC_COUNT; i++) {
        Npc *n = &game->swarm[i];
        int *npc[] = {&n->x, &n->y, &n->health, &n->mood, &n->alive, &n->dx,
                      &n->dy, &n->goal, &n->frame};
        if (!readTag(fp, "npc") || !readInts(fp, npc, 9) ||
            !readFloat(fp, &n->state) || !readFloat(fp, &n->target))
            return 0;
    }
    for (int i = 0; i < game->objectCount; i++) {
        Dictionary3D *obj = &game->objects[i];
        int *fields[] = {&obj->x, &obj->y, &obj->alive};
        if (!readTag(fp, "obj") || !readInts(fp, fields, 3)) return 0;
    }
    for (int i = 0; i < STAR_COUNT; i++) {
        Sprite *s = &game->stars[i];
        int *star[] = {&s->x, &s->y, &s->vy, &s->frame};
        if (!readTag(fp, "star") || !readInts(fp, star, 4)) return 0;
    }

    uintmax_t turn, randomState, historyCount, next, chatCount;
    if (!readTag(fp, "world") || !readCounter(fp, &turn, UINT_MAX) ||
        !readCounter(fp, &randomState, UINT32_MAX))
        return 0;
    game->turn = (unsigned)turn;
    game->randomState = (uint32_t)randomState;

    if (!readTag(fp, "history") || !readCounter(fp, &historyCount, HISTORY_CAPACITY) ||
        !readCounter(fp, &next, HISTORY_CAPACITY - 1))
        return 0;
    game->history.count = (size_t)historyCount;
    game->history.next = (size_t)next;
    for (size_t i = 0; i < HISTORY_CAPACITY; i++)
        if (!readTag(fp, "entry") || !isLineEnd(fp, fgetc(fp)) ||
            !readLine(fp, game->history.entries[i], HISTORY_ENTRY_SIZE))
            return 0;

    if (!readTag(fp, "chat") || !readCounter(fp, &chatCount, CHAT_RECENT_MAX)) return 0;
    game->chat.count = (size_t)chatCount;
    for (size_t i = 0; i < CHAT_RECENT_MAX; i++)
        if (!readTag(fp, "message") || !isLineEnd(fp, fgetc(fp)) ||
            !readLine(fp, game->chat.who[i], CHAT_WHO_CAPACITY) ||
            !readLine(fp, game->chat.text[i], CHAT_TEXT_CAPACITY))
            return 0;

    int *scenario[] = {&game->scenario.available};
    if (!readTag(fp, "scenario") || !readInts(fp, scenario, 1) || !isLineEnd(fp, fgetc(fp)))
        return 0;
    if (game->scenario.available)
        for (int row = 0; row < SCEN_ROWS; row++) {
            char line[SCEN_COLS + 1];
            if (!readLine(fp, line, sizeof line) || strlen(line) != SCEN_COLS) return 0;
            memcpy(game->scenario.image[row], line, SCEN_COLS);
        }

    return readGoblinHealth(fp, game) && validState(game);
}

// This loads a saved game after checking that its data is usable.
int loadGame(GameState *game) {
    if (game == NULL) return 0;
    FILE *fp = fopen(SAVE_PATH, "rb");
    if (fp == NULL) return 0;

    // Read into a separate game first so a damaged file cannot replace the current one.
    GameState tmp;
    gameInit(&tmp);
    int loaded = readGame(fp, &tmp);
    if (fclose(fp) != 0 || !loaded) return 0;

    *game = tmp;
    return 1;
}

// This adds a command to history and keeps only the newest ten.
void addHistory(CommandHistory *history, const char *command) {
    if (*command == '\0') return;

    snprintf(history->entries[history->next], HISTORY_ENTRY_SIZE, "%s", command);
    history->next = (history->next + 1) % HISTORY_CAPACITY;
    if (history->count < HISTORY_CAPACITY)
        history->count++;
}

// This finds a saved command by counting from the oldest one.
const char *historyAt(const CommandHistory *history, size_t index) {
    if (index >= history->count) return NULL;
    return history->entries[(history->next + HISTORY_CAPACITY - history->count + index) %
                            HISTORY_CAPACITY];
}

// This prints the commands in the order the player entered them.
void printHistory(const CommandHistory *history) {
    size_t i;

    printf("--- last 10 commands ---\n");
    if (history->count == 0)
        printf("(no commands yet)\n");
    for (i = 0; i < history->count; i++)
        printf("%2zu: %s\n", i + 1, historyAt(history, i));
}
