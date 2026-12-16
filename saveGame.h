#ifndef SAVEGAME_H
#define SAVEGAME_H  // Include these definitions only once

#include <stddef.h>
#include <stdint.h>

#include "dreamSprite.h"
#include "gen.h"              // Player and the command size are defined here.
#include "objectGame.h"
#include "actionAnimation.h"  // The scene types include the picture saved between turns.
#include "swarm.h"

#define HISTORY_CAPACITY 10                   // The game remembers up to 10 commands
#define HISTORY_ENTRY_SIZE COMMAND_LINE_SIZE  // Space for one command and its ending zero
#define STAR_COUNT 3                          // The map has 3 falling stars

// This structure stores the ten most recent commands.
typedef struct CommandHistory {
    char entries[HISTORY_CAPACITY][HISTORY_ENTRY_SIZE];  // The saved commands
    size_t count;  // How many commands are stored
    size_t next;   // Which slot the next command will use
} CommandHistory;

// This structure stores the player's progress, the map and the recent conversations.
typedef struct GameState {
    Player player;                   // The player's position, health and torch
    Npc swarm[NPC_COUNT];            // Where each bee is and what it plans to do
    Dictionary3D objects[DICT_MAX];  // The objects and the goblins' remaining health
    int objectCount;                 // How many objects are on the map
    Sprite stars[STAR_COUNT];        // Each star's position, speed and picture
    unsigned turn;                   // How many turns have passed
    uint32_t randomState;            // The value used to work out the next attack
    CommandHistory history;          // Recent commands from the map and chat
    ChatState chat;                  // The speakers and messages kept for replay
    ScenarioMemory scenario;         // The last picture shown in a scene
} GameState;

// Save the player's progress and the world to save.txt.
int saveGame(const GameState *game);

// Load save.txt and check it before changing the current game.
int loadGame(GameState *game);

// Add a command to history and keep only the last ten.
void addHistory(CommandHistory *history, const char *command);

// Find a command in history, counting from zero at the oldest one.
// Return NULL if there is no valid command at that position.
const char *historyAt(const CommandHistory *history, size_t index);

// Print the commands in history from oldest to newest.
void printHistory(const CommandHistory *history);

#endif

