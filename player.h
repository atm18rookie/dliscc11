#ifndef PLAYER_H
#define PLAYER_H  // Only include this header once

#define PLAYER_MAX_HEALTH 100  // The most health the player can have

// This structure stores the player's position, health, torch and map symbol.
typedef struct Player {
    int x;       // The player's column
    int y;       // The player's row
    int health;  // The game ends when health reaches 0
    int torch;   // 1 means the player has the torch
    char symbol; // The player's usual symbol on the map
} Player;

// Start the player at (x, y) with the given health and no torch.
void playerInit(Player *player, int x, int y, int health);

// Move one space if the way is clear. Use dx for columns and dy for rows.
void playerMove(Player *player, int dx, int dy);

// Take away health without going below zero.
void damageHealth(int *health, int amount);

// Restore health up to the player's maximum.
void healHealth(int *health, int amount);

#endif

