#ifndef GEN_H
#define GEN_H

#include <stdio.h>

#include "dreamSprite.h"

#define COMMAND_LINE_SIZE 64    // Room for 63 bytes and the final zero

struct GameState;              // The full structure is in saveGame.h

// These amounts are the same on the map and in a live conversation.
enum {
    NORMAL_DAMAGE = 10,     // Health lost on a normal hit
    CRITICAL_DAMAGE = 20,   // Health lost when the roll divides evenly by five
    CHARM_DAMAGE = 5,       // Health a charm can take back for the player
    SPELL_DAMAGE = 10,      // Health lost to a spark
    LUNA_DAMAGE = 15,       // Health lost to a light spell
    STING_DAMAGE = 5,       // Health lost to a single bee
    DROP_HEALTH = 15        // Health a dropped bar can give back
};

// This keeps the actual changes from one hit so the pictures show the right amounts.
typedef struct CombatResult {
    int damage;     // Health the target actually lost
    int remaining;  // Health the target has left
    int drained;    // Health the player gained from a charm
    int recovered;  // Health the player gained from the dropped bar
} CombatResult;

// Check whether a chat picture stands for an attack or a spell.
int combatAction(int action);

// Apply one hit after the caller checks the distance to this bee or goblin.
CombatResult combatHit(struct GameState *game, ChatKind kind, int index, int action);

// Apply one eligible enemy's attack and return how much health the player lost.
int enemyAttack(struct GameState *game, ChatKind kind, int index);

// Turn a word into a seed, or return 0 for NULL.
unsigned hashWord(const char *word);

// Look for a whole word, treating capital and lowercase letters alike.
int hasWord(const char *text, const char *word);

// Check whether a space is a wall or lies outside the map.
int isWall(int x, int y);

// Find the fewest steps to the goal, or return -1 if there is no route.
// Give the first move through stepX and stepY when the caller supplies them.
int shortestPath(int startX, int startY, int goalX, int goalY,
                 int *stepX, int *stepY);

// Choose the floor symbol for this space and frame.
char floorChar(int x, int y, int frame);

// These values tell the game what happened when it read a line.
typedef enum InputResult {
    INPUT_END,      // End of input or a read error
    INPUT_OK,       // A line that may be empty after trimming
    INPUT_INVALID   // Bad arguments, invalid text or a line that is too long
} InputResult;

// Read and trim one line, leaving room for the final zero.
InputResult readInputLine(FILE *stream, char line[], size_t capacity);

// Set up the player, map, bees and stars for a new game.
void gameInit(struct GameState *game);

// Get the next random number from 0 to 32767.
unsigned gameRandom(struct GameState *game);

#endif

