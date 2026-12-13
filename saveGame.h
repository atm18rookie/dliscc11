#ifndef SAVEGAME_H
#define SAVEGAME_H

#include <stddef.h>
#include <stdint.h>

#include "dreamSprite.h"
#include "gen.h"
#include "objectGame.h"
#include "player.h"
#include "scenarioGame.h"
#include "swarm.h"

#define HISTORY_CAPACITY 10
#define HISTORY_ENTRY_SIZE COMMAND_LINE_SIZE

// This holds the ten most recent commands and the next space to write to.
typedef struct CommandHistory {
    char entries[HISTORY_CAPACITY][HISTORY_ENTRY_SIZE];
    size_t count;
    size_t next;
} CommandHistory;

#define NPC_COUNT 6
#define STAR_COUNT 3

// This groups the information that the game needs to keep or save.
typedef struct GameState {
    Player player;
    Npc swarm[NPC_COUNT];
    Dictionary3D objects[DICT_MAX];
    int objectCount;
    Sprite stars[STAR_COUNT];
    unsigned turn;
    // This value lets the next damage roll continue from the same point after loading.
    uint32_t randomState;
    CommandHistory history;
    // These are the recent lines that can be played back in the chat video.
    ChatState chat;
    // This keeps the previous scene so another one can blend into it.
    ScenarioMemory scenario;
} GameState;

// This saves the current game to save.txt.
int saveGame(const GameState *game);
// This reads save.txt and puts a valid save into the current game.
int loadGame(GameState *game);

// This stores a new command in the recent history.
void addHistory(CommandHistory *history, const char *command);
// This gets a saved command, starting at zero for the oldest one.
const char *historyAt(const CommandHistory *history, size_t index);
// This shows the most recent commands to the player.
void printHistory(const CommandHistory *history);

#endif
