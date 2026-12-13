#ifndef PLAYER_H
#define PLAYER_H

// This holds the position, health, and map symbol for the player.
typedef struct Player {
    // The column comes first, followed by the row.
    int  x, y;
    int  health;
    // This flag is 1 when the player carries the torch.
    int  torch;
    char symbol;
} Player;

// This fills the starting player record.
void playerInit(Player *p, int x, int y, int health);
// This tries to move the player by the requested column and row offsets.
void playerMove(Player *p, int dx, int dy);
// This takes a positive amount of health away and stops at zero.
void damageHealth(int *health, int amount);
// This restores a positive amount of health up to the maximum.
void healHealth(int *health, int amount);

#endif