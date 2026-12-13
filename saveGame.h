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

typedef struct CommandHistory {
    char entries[HISTORY_CAPACITY][HISTORY_ENTRY_SIZE];
    size_t count;
    size_t next;
} CommandHistory;

#define NPC_COUNT 6
#define STAR_COUNT 3

typedef struct GameState {
    Player player;
    Npc swarm[NPC_COUNT];
    Dictionary3D objects[DICT_MAX];
    int objectCount;
    Sprite stars[STAR_COUNT];
    unsigned turn;
    uint32_t randomState;
    CommandHistory history;
    ChatState chat;
    ScenarioMemory scenario;
} GameState;

int saveGame(const GameState *game);
int loadGame(GameState *game);

void addHistory(CommandHistory *history, const char *command);
const char *historyAt(const CommandHistory *history, size_t index);
void printHistory(const CommandHistory *history);

#endif
