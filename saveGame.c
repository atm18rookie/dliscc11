// The game writes the new save to a temporary file first.
#include <errno.h>
#include <fcntl.h>
#include <float.h>
#include <inttypes.h>
#include <io.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "saveGame.h"

#define SAVE_PATH "save.txt"               // The name of the save file
#define GOBLIN_HEALTH_TAG "goblin-health"   // The label before the goblins' health values
#define MAX_SAVE_SIZE (16 * 1024)          // A save file can be up to 16,384 bytes
#define TEMP_PATH_SIZE 32                  // Space for the temporary file name and number
#define TEMP_ATTEMPTS 64                   // How many names to try for a temporary file
#define WORD_SIZE 32                       // Space for one word or number and its ending zero

// Count how many numbers readInts needs to read for this array.
#define FIELD_COUNT(fields) (sizeof(fields) / sizeof((fields)[0]))

// This lets the C file functions use a file that Windows has already opened.
// If either step fails, close the file and return NULL.
static FILE *openStream(HANDLE file, int writing) {
    int flags = _O_BINARY | (writing ? _O_WRONLY : _O_RDONLY);  // Keep the original line endings
    int fd = _open_osfhandle((intptr_t)file, flags);  // The file number used by C
    if (fd < 0) {
        CloseHandle(file);
        return NULL;
    }

    FILE *stream = _fdopen(fd, writing ? "wb" : "rb");  // The stream that fclose will close
    if (stream == NULL) {
        _close(fd);
    }
    return stream;
}

// This creates a temporary save file and stores its name in path.
static FILE *openSave(char path[TEMP_PATH_SIZE]) {
    // Try another number if an old temporary file is still there.
    for (int suffix = 0; suffix < TEMP_ATTEMPTS; suffix++) {
        // Make sure the whole name fits before creating the file.
        int length = snprintf(path, TEMP_PATH_SIZE, SAVE_PATH ".tmp.%d", suffix);
        if (length < 0 || length >= TEMP_PATH_SIZE) {
            return NULL;
        }

        // CREATE_NEW only creates the file if this name is free.
        HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                                  FILE_ATTRIBUTE_NORMAL, NULL);
        if (file == INVALID_HANDLE_VALUE) {
            if (GetLastError() == ERROR_FILE_EXISTS) {
                continue;
            }
            return NULL;
        }

        FILE *stream = openStream(file, 1);  // The file for the new save
        if (stream == NULL) {
            DeleteFileA(path);
        }
        return stream;
    }
    return NULL;
}

// This moves the completed file to save.txt unless a folder or link is in the way.
static int replaceSave(const char *path) {
    DWORD flags = GetFileAttributesA(SAVE_PATH);  // The type of file already at save.txt
    if (flags == INVALID_FILE_ATTRIBUTES) {
        if (GetLastError() != ERROR_FILE_NOT_FOUND) {
            return 0;
        }
    } else if (flags & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) {
        return 0;
    }
    return MoveFileExA(path, SAVE_PATH, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

// This opens save.txt for reading and checks its type and size.
static FILE *openSnapshot(void) {
    // Open a link itself so the game can reject it without following it.
    HANDLE file = CreateFileA(SAVE_PATH, GENERIC_READ, FILE_SHARE_READ, NULL,
                              OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return NULL;
    }

    // Check the size and type of the open file before reading any saved data.
    BY_HANDLE_FILE_INFORMATION info;
    if (GetFileType(file) != FILE_TYPE_DISK || !GetFileInformationByHandle(file, &info) ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
        info.nFileSizeHigh != 0 || info.nFileSizeLow > MAX_SAVE_SIZE) {
        CloseHandle(file);
        return NULL;
    }
    return openStream(file, 0);
}

// This checks whether a character is printable ASCII or a tab.
static int isTextByte(int ch) {
    return (ch >= ' ' && ch <= '~') || ch == '\t';
}

// This checks the characters in a string and looks for its ending zero.
static int validText(const char *text, size_t size) {
    // Stop at the end of the array even if the zero is missing.
    for (size_t i = 0; i < size; i++) {
        unsigned char ch = (unsigned char)text[i];  // The next byte to check
        if (ch == '\0') {
            return 1;
        }
        if (!isTextByte(ch)) {
            return 0;
        }
    }
    return 0;
}

// This checks that a used slot contains valid text and an unused slot is empty.
static int validSlot(const char *text, size_t size, int occupied) {
    return validText(text, size) && (*text != '\0') == occupied;
}

// This checks how many commands are stored and where the next one will go.
static int validHistory(const CommandHistory *history) {
    return history != NULL && history->count <= HISTORY_CAPACITY &&
           history->next < HISTORY_CAPACITY &&
           (history->count == HISTORY_CAPACITY || history->next == history->count);
}

// This checks the saved objects against the starting map.
static int validObjects(const GameState *game) {
    Dictionary3D map[DICT_MAX];  // The objects at the start of a new game
    int count;                   // How many objects are on the map
    initDictionary(map, &count);
    if (game->objectCount != count) {
        return 0;
    }

    // Compare each saved object with the one at the same position in the list.
    for (int i = 0; i < count; i++) {
        const Dictionary3D *obj = &game->objects[i];  // The saved object to check
        if (obj->x != map[i].x || obj->y != map[i].y ||
            strncmp(obj->relation, map[i].relation, sizeof obj->relation) != 0 ||
            (unsigned)obj->alive > 1 || obj->health < 0 || obj->health > map[i].health ||
            (obj->alive && obj->health != map[i].health)) {
            return 0;
        }
        // Once the player has the torch, picking it up again should be impossible.
        if (strcmp(map[i].relation, "torch") == 0 && obj->alive == game->player.torch) {
            return 0;
        }
        map[i].alive = obj->alive;
    }

    // Stepping on a chest, goblin or torch uses its event before the player can save.
    // Two action pictures can share a square, so one can still be left there.
    const Dictionary3D *pending = lookupObject(map, count, game->player.x, game->player.y);
    return pending == NULL || strcmp(pending->relation, "action") == 0;
}

// This checks each bee's health and the positions and movement of the bees and stars.
static int validActors(const GameState *game) {
    // Check every bee, including the ones the player has defeated.
    for (int i = 0; i < NPC_COUNT; i++) {
        const Npc *bee = &game->swarm[i];  // The bee being checked
        if (isWall(bee->x, bee->y) || bee->health < 0 || bee->health > NPC_MAX_HEALTH ||
            (unsigned)bee->mood > 2 || bee->alive != (bee->health > 0) ||
            bee->dx < -1 || bee->dx > 1 || bee->dy < -1 || bee->dy > 1 ||
            (unsigned)bee->goal > GOAL_WANDER || (unsigned)bee->frame > 1 ||
            !(bee->state >= 0 && bee->state <= 1 && bee->target >= 0 && bee->target <= 1)) {
            return 0;
        }
    }
    // Stars can pass over pillars but must stay inside the outer walls.
    for (int i = 0; i < STAR_COUNT; i++) {
        const Sprite *star = &game->stars[i];  // The star being checked
        if (star->x < 1 || star->x >= COLS - 1 || star->y < 1 || star->y >= ROWS - 1 ||
            star->vy < -ROWS || star->vy > ROWS || (unsigned)star->frame > 2) {
            return 0;
        }
    }
    return 1;
}

// This checks that the right number of commands and chat messages are stored.
static int validMessages(const GameState *game) {
    const CommandHistory *history = &game->history;  // The player's recent commands
    const ChatState *chat = &game->chat;              // The speakers and their messages
    if (!validHistory(history) || chat->count > CHAT_RECENT_MAX) {
        return 0;
    }

    // Check the empty slots too because the game saves every slot.
    for (size_t i = 0; i < HISTORY_CAPACITY; i++) {
        if (!validSlot(history->entries[i], HISTORY_ENTRY_SIZE, i < history->count)) {
            return 0;
        }
    }
    for (size_t i = 0; i < CHAT_RECENT_MAX; i++) {
        int occupied = i < chat->count;  // 1 if this slot needs a speaker and a message
        if (!validSlot(chat->who[i], CHAT_WHO_CAPACITY, occupied) ||
            !validSlot(chat->text[i], CHAT_TEXT_CAPACITY, occupied)) {
            return 0;
        }
    }
    return 1;
}

// This checks that a saved picture uses only the characters the game can draw.
static int validScene(const ScenarioMemory *scene) {
    if (!scene->available) {
        return 1;
    }
    if (scene->available != 1) {
        return 0;
    }

    // Check every character, including spaces at the end of a row.
    for (int row = 0; row < SCEN_ROWS; row++) {
        for (int col = 0; col < SCEN_COLS; col++) {
            char pixel = scene->image[row][col];  // One character in the picture
            if (pixel == '\0' || strchr(" .:-=+*#%@", pixel) == NULL) {
                return 0;
            }
        }
    }
    return 1;
}

// This checks that the player is alive and the game can continue.
static int validState(const GameState *game) {
    const Player *player = &game->player;  // The player whose position and health we check
    return !isWall(player->x, player->y) && player->health > 0 &&
           player->health <= PLAYER_MAX_HEALTH && (unsigned)player->torch <= 1 &&
           validObjects(game) && validActors(game) && validMessages(game) &&
           validScene(&game->scenario);
}

// This writes the player, bees, map objects and stars to the save file.
// Save the turn and random number state so the next damage roll stays the same.
static int writeWorld(FILE *file, const GameState *game) {
    const Player *player = &game->player;  // The player's position, health and torch
    if (fprintf(file, "player %d %d %d %d\n",
                player->x, player->y, player->health, player->torch) < 0) {
        return 0;
    }

    // Save each list in the same order the game reads it back.
    for (int i = 0; i < NPC_COUNT; i++) {
        const Npc *bee = &game->swarm[i];  // Keep enough digits to restore this bee's movement
        if (fprintf(file, "npc %d %d %d %d %d %d %d %d %d %.*g %.*g\n",
                    bee->x, bee->y, bee->health, bee->mood, bee->alive,
                    bee->dx, bee->dy, bee->goal, bee->frame,
                    FLT_DECIMAL_DIG, (double)bee->state,
                    FLT_DECIMAL_DIG, (double)bee->target) < 0) {
            return 0;
        }
    }
    for (int i = 0; i < game->objectCount; i++) {
        const Dictionary3D *obj = &game->objects[i];  // The object and its one-time event
        if (fprintf(file, "obj %d %d %d\n", obj->x, obj->y, obj->alive) < 0) {
            return 0;
        }
    }
    for (int i = 0; i < STAR_COUNT; i++) {
        const Sprite *star = &game->stars[i];  // The star and its current picture
        if (fprintf(file, "star %d %d %d %d\n", star->x, star->y, star->vy, star->frame) < 0) {
            return 0;
        }
    }
    return fprintf(file, "world %u %" PRIu32 "\n", game->turn, game->randomState) >= 0;
}

// This saves the command history and recent chat messages.
static int writeMessages(FILE *file, const GameState *game) {
    const CommandHistory *history = &game->history;  // The commands and the next slot to use
    const ChatState *chat = &game->chat;             // The messages kept for replay
    if (fprintf(file, "history %zu %zu\n", history->count, history->next) < 0) {
        return 0;
    }
    // Write empty slots too so the commands stay in their original places.
    for (size_t i = 0; i < HISTORY_CAPACITY; i++) {
        if (fprintf(file, "entry\n%s\n", history->entries[i]) < 0) {
            return 0;
        }
    }
    if (fprintf(file, "chat %zu\n", chat->count) < 0) {
        return 0;
    }
    for (size_t i = 0; i < CHAT_RECENT_MAX; i++) {
        if (fprintf(file, "message\n%s\n%s\n", chat->who[i], chat->text[i]) < 0) {
            return 0;
        }
    }
    return 1;
}

// This writes each goblin's health and the last scene to the file.
static int writeScene(FILE *file, const GameState *game) {
    if (fputs(GOBLIN_HEALTH_TAG, file) == EOF) {
        return 0;
    }

    // Save the goblins in the order they appear in the object list.
    for (int i = 0; i < game->objectCount; i++) {
        const Dictionary3D *obj = &game->objects[i];  // Only goblins have health in this list
        if (objectIsGoblin(obj) && fprintf(file, " %d", obj->health) < 0) {
            return 0;
        }
    }
    if (fprintf(file, "\nscenario %d\n", game->scenario.available) < 0) {
        return 0;
    }
    if (game->scenario.available) {
        // Spaces at the end of a row are part of the picture.
        for (int row = 0; row < SCEN_ROWS; row++) {
            if (fwrite(game->scenario.image[row], 1, SCEN_COLS, file) != SCEN_COLS ||
                fputc('\n', file) == EOF) {
                return 0;
            }
        }
    }
    return 1;
}

// This saves the game and replaces the old file only after the new one is complete.
int saveGame(const GameState *game) {
    if (game == NULL || !validState(game)) {
        return 0;
    }

    char path[TEMP_PATH_SIZE];    // The temporary file name
    FILE *file = openSave(path);  // The file for this save
    if (file == NULL) {
        return 0;
    }

    // Send any remaining data to Windows and ask it to write the data to disk.
    int written = writeWorld(file, game) && writeMessages(file, game) &&
                  writeScene(file, game) && !ferror(file) &&
                  fflush(file) == 0 && _commit(_fileno(file)) == 0;
    int closed = fclose(file) == 0;  // 1 if the file closed successfully
    if (written && closed && replaceSave(path)) {
        return 1;
    }
    DeleteFileA(path);
    return 0;
}

// This checks for a line ending with or without a carriage return.
static int endRecord(FILE *file) {
    int ch = fgetc(file);  // The first character of the line ending or EOF
    if (ch == '\r') {
        ch = fgetc(file);
    }
    return ch == '\n';
}

// This reads a complete line and leaves room for the zero at the end.
static int readLine(FILE *file, char *line, size_t size) {
    size_t length = 0;  // How many characters have been copied
    int ch;             // The next character or EOF if the file ends
    while ((ch = fgetc(file)) != EOF && ch != '\n' && ch != '\r') {
        if (!isTextByte(ch) || length + 1 >= size) {
            return 0;
        }
        line[length++] = (char)ch;
    }
    line[length] = '\0';
    return ch != EOF && ungetc(ch, file) != EOF && endRecord(file);
}

// This reads one label or number from the save file.
// Put the separator back so the caller can check where the line ends.
static int readWord(FILE *file, char word[WORD_SIZE]) {
    size_t length = 0;     // How many characters are in the word
    int ch = fgetc(file);  // The first character to check
    while (ch == ' ' || ch == '\t') {
        ch = fgetc(file);
    }
    while (ch >= '!' && ch <= '~') {
        if (length == WORD_SIZE - 1) {
            return 0;
        }
        word[length++] = (char)ch;
        ch = fgetc(file);
    }
    word[length] = '\0';
    return length != 0 && ch != EOF && ungetc(ch, file) != EOF;
}

// This checks that the next word is the label we expect.
static int readTag(FILE *file, const char *tag) {
    char word[WORD_SIZE];  // The label read from the file
    return readWord(file, word) && strcmp(word, tag) == 0;
}

// This reads whole numbers into the fields in the order they were saved.
static int readInts(FILE *file, int *const fields[], size_t count) {
    // Use each pointer in fields to store one number.
    for (size_t i = 0; i < count; i++) {
        char word[WORD_SIZE];  // The number as text
        char *end;             // Where the number ends in the text
        if (!readWord(file, word)) {
            return 0;
        }
        errno = 0;
        long value = strtol(word, &end, 10);  // The number to check before storing it as an int
        if (errno != 0 || end == word || *end != '\0' || value < INT_MIN || value > INT_MAX) {
            return 0;
        }
        *fields[i] = (int)value;
    }
    return 1;
}

// This reads a counter and checks that it is between zero and the allowed maximum.
static int readCounter(FILE *file, uintmax_t *number, uintmax_t maximum) {
    char word[WORD_SIZE];  // The text must start with a digit
    char *end;             // Where the digits end
    if (!readWord(file, word) || word[0] < '0' || word[0] > '9') {
        return 0;
    }

    errno = 0;
    uintmax_t value = strtoumax(word, &end, 10);  // The number before checking its size
    if (errno != 0 || *end != '\0' || value > maximum) {
        return 0;
    }
    *number = value;
    return 1;
}

// This reads a bee's movement as a number between zero and one.
static int readFloat(FILE *file, float *value) {
    char word[WORD_SIZE];  // The number as written in the save file
    char *end;             // Where the number ends
    if (!readWord(file, word)) {
        return 0;
    }

    errno = 0;
    *value = strtof(word, &end);
    // Some libraries report ERANGE even when a tiny value still fits in a float.
    return end != word && *end == '\0' && *value >= 0 && *value <= 1 &&
           (errno == 0 || (errno == ERANGE && *value > 0 && *value < FLT_MIN));
}

// This reads the player, bees, objects, stars and turn information from the file.
// Return 0 if any part is missing or in the wrong format.
static int readWorld(FILE *file, GameState *game) {
    Player *player = &game->player;  // The player in the game being loaded
    // List the player's fields in the order writeWorld saved them.
    int *stats[] = {&player->x, &player->y, &player->health, &player->torch};
    if (!readTag(file, "player") || !readInts(file, stats, FIELD_COUNT(stats)) ||
        !endRecord(file)) {
        return 0;
    }

    // Read each list in the same order it was written.
    for (int i = 0; i < NPC_COUNT; i++) {
        Npc *bee = &game->swarm[i];  // The bee being loaded
        // Read the whole numbers first, then the two fractions for movement.
        int *fields[] = {&bee->x, &bee->y, &bee->health, &bee->mood, &bee->alive,
                         &bee->dx, &bee->dy, &bee->goal, &bee->frame};
        if (!readTag(file, "npc") || !readInts(file, fields, FIELD_COUNT(fields)) ||
            !readFloat(file, &bee->state) || !readFloat(file, &bee->target) ||
            !endRecord(file)) {
            return 0;
        }
    }
    for (int i = 0; i < game->objectCount; i++) {
        Dictionary3D *obj = &game->objects[i];  // The object whose name and effect are already set
        int *fields[] = {&obj->x, &obj->y, &obj->alive};  // Its position and event flag
        if (!readTag(file, "obj") || !readInts(file, fields, FIELD_COUNT(fields)) ||
            !endRecord(file)) {
            return 0;
        }
    }
    for (int i = 0; i < STAR_COUNT; i++) {
        Sprite *star = &game->stars[i];  // The star with its picture already set
        int *fields[] = {&star->x, &star->y, &star->vy, &star->frame};  // Its movement and frame
        if (!readTag(file, "star") || !readInts(file, fields, FIELD_COUNT(fields)) ||
            !endRecord(file)) {
            return 0;
        }
    }

    uintmax_t turn, randomState;  // The saved turn and the state for the next random number
    if (!readTag(file, "world") || !readCounter(file, &turn, UINT_MAX) ||
        !readCounter(file, &randomState, UINT32_MAX) || !endRecord(file)) {
        return 0;
    }
    game->turn = (unsigned)turn;
    game->randomState = (uint32_t)randomState;
    return 1;
}

// This reads the command history and recent chat messages.
static int readMessages(FILE *file, GameState *game) {
    CommandHistory *history = &game->history;  // The commands and the next slot to use
    ChatState *chat = &game->chat;             // The messages for replay
    uintmax_t count, next;                     // How many entries are used and where to write next
    if (!readTag(file, "history") || !readCounter(file, &count, HISTORY_CAPACITY) ||
        !readCounter(file, &next, HISTORY_CAPACITY - 1) || !endRecord(file)) {
        return 0;
    }
    history->count = (size_t)count;
    history->next = (size_t)next;

    // Read the empty slots too so the next part of the file starts in the right place.
    for (size_t i = 0; i < HISTORY_CAPACITY; i++) {
        if (!readTag(file, "entry") || !endRecord(file) ||
            !readLine(file, history->entries[i], HISTORY_ENTRY_SIZE)) {
            return 0;
        }
    }

    if (!readTag(file, "chat") || !readCounter(file, &count, CHAT_RECENT_MAX) ||
        !endRecord(file)) {
        return 0;
    }
    chat->count = (size_t)count;
    // Read each speaker's name and message into the same slot.
    for (size_t i = 0; i < CHAT_RECENT_MAX; i++) {
        if (!readTag(file, "message") || !endRecord(file) ||
            !readLine(file, chat->who[i], CHAT_WHO_CAPACITY) ||
            !readLine(file, chat->text[i], CHAT_TEXT_CAPACITY)) {
            return 0;
        }
    }
    return 1;
}

// This reads one health value for each goblin on the map.
static int readGoblinHealth(FILE *file, GameState *game) {
    // Use the same order as the goblins in the object list.
    for (int i = 0; i < game->objectCount; i++) {
        Dictionary3D *obj = &game->objects[i];  // The next object to check
        if (objectIsGoblin(obj)) {
            int *field[] = {&obj->health};  // Where to store this goblin's health
            if (!readInts(file, field, FIELD_COUNT(field))) {
                return 0;
            }
        }
    }
    return endRecord(file);
}

// This reads the last scene and checks where the goblins' health was saved.
// Older saves can put the health values after the picture or leave them out.
static int readScene(FILE *file, GameState *game) {
    char tag[WORD_SIZE];  // The next label in the file
    if (!readWord(file, tag)) {
        return 0;
    }
    int hasHealth = strcmp(tag, GOBLIN_HEALTH_TAG) == 0;  // 1 if the health values come first
    if (hasHealth && (!readGoblinHealth(file, game) || !readWord(file, tag))) {
        return 0;
    }

    int *flag[] = {&game->scenario.available};  // 1 means a picture follows
    if (strcmp(tag, "scenario") != 0 || !readInts(file, flag, FIELD_COUNT(flag)) ||
        !endRecord(file) || (unsigned)game->scenario.available > 1) {
        return 0;
    }
    if (game->scenario.available) {
        // Check the width of each row before copying it into the picture.
        for (int row = 0; row < SCEN_ROWS; row++) {
            char line[SCEN_COLS + 1];  // One row and its ending zero
            if (!readLine(file, line, sizeof line) || strlen(line) != SCEN_COLS) {
                return 0;
            }
            memcpy(game->scenario.image[row], line, SCEN_COLS);
        }
    }

    int ch = fgetc(file);  // The next character or EOF if there is no more data
    if (ch == EOF) {
        return !ferror(file);
    }
    return !hasHealth && ungetc(ch, file) != EOF && readTag(file, GOBLIN_HEALTH_TAG) &&
           readGoblinHealth(file, game) && fgetc(file) == EOF && !ferror(file);
}

// This loads a saved game and checks it before changing the current game.
int loadGame(GameState *game) {
    if (game == NULL) {
        return 0;
    }
    FILE *file = openSnapshot();  // The save file opened for reading
    if (file == NULL) {
        return 0;
    }

    GameState candidate;  // A separate copy for checking the saved game
    gameInit(&candidate);
    // Copy the saved game only if every part was read and checked successfully.
    int loaded = readWorld(file, &candidate) && readMessages(file, &candidate) &&
                 readScene(file, &candidate) && validState(&candidate);
    if (fclose(file) != 0 || !loaded) {
        return 0;
    }
    *game = candidate;
    return 1;
}

// This adds a command to history and keeps only the last ten commands.
void addHistory(CommandHistory *history, const char *command) {
    if (!validHistory(history) || command == NULL || *command == '\0' ||
        !validText(command, HISTORY_ENTRY_SIZE)) {
        return;
    }
    // Use memmove because the command may already be in the slot being replaced.
    memmove(history->entries[history->next], command, strlen(command) + 1);
    history->next = (history->next + 1) % HISTORY_CAPACITY;
    if (history->count < HISTORY_CAPACITY) {
        history->count++;
    }
}

// This finds a command by counting from the oldest one, starting at zero.
const char *historyAt(const CommandHistory *history, size_t index) {
    if (!validHistory(history) || index >= history->count) {
        return NULL;
    }
    // When all ten slots are full, the oldest command is the next one to replace.
    size_t first = history->count == HISTORY_CAPACITY ? history->next : 0;
    size_t slot = (first + index) % HISTORY_CAPACITY;  // Which slot holds this command
    const char *entry = history->entries[slot];       // The command in that slot
    return validSlot(entry, HISTORY_ENTRY_SIZE, 1) ? entry : NULL;
}

// This prints the last ten commands in the order the player entered them.
void printHistory(const CommandHistory *history) {
    if (!validHistory(history)) {
        return;
    }
    printf("--- last %d commands ---\n", HISTORY_CAPACITY);
    if (history->count == 0) {
        puts("(no commands yet)");
    }
    // Start numbering at 1 even though the first command has index 0.
    for (size_t i = 0; i < history->count; i++) {
        const char *entry = historyAt(history, i);  // The next command to print
        if (entry != NULL) {
            printf("%2zu: %s\n", i + 1, entry);
        }
    }
}

