#ifndef DREAMSPRITE_H
#define DREAMSPRITE_H  // Read the star and chat types only once

#include <stddef.h>
#include "canvasCode.h"

#define CHAT_RECENT_MAX 6      // How many messages we keep for replay
#define CHAT_WHO_CAPACITY 8    // Room for a name and its ending zero
#define CHAT_TEXT_CAPACITY 72  // Room for a message and its ending zero
#define PANEL_WIDTH 46         // The width of the panel including both edges

// This structure stores a falling star's pictures, position and speed.
typedef struct Sprite {
    char frames[3][3][6]; // Three frames with five marks and a zero per row
    int x;                // The star's column on the map
    int y;                // The star's row on the map
    int vy;               // Spaces per turn, positive when moving down
    int frame;            // Which picture to show, from 0 to 2
    int quality;          // How well the chosen shape scored
} Sprite;

// This structure keeps each name and message at the same place in both lists.
typedef struct ChatState {
    char who[CHAT_RECENT_MAX][CHAT_WHO_CAPACITY];    // Who said each line
    char text[CHAT_RECENT_MAX][CHAT_TEXT_CAPACITY];  // What each speaker said
    size_t count;                                   // How many lines we have kept
} ChatState;

// Start a star in column x and use the seed to choose its shape.
void spriteInit(Sprite *s, unsigned seed, int x);

// Draw both sides of a star from the same seed.
void genSprite(unsigned seed, char rows[3][6]);

// Score a star's shape, or return -1 if the picture is missing.
int criticScore(const char rows[3][6]);

// Move the star and change its picture for the next turn.
void spritePhysics(Sprite *s);

// Draw the star in more detail when the player is close.
void stampSprite(char grid[ROWS][COLS], const Sprite *s, int px, int py);

// Find an answer for the sentence or suggest a word to try.
const char *chatBot(const char *sentence);

// Find the best topic for the sentence, or return -1 if none match.
int chatBotTopic(const char *sentence);

// Print a shaded picture made from the player's words.
void dreamPicture(const char *sentence);

// Show the reply, word scores and pictures for a sentence.
void chatBotShow(const char *sentence);

// Make a picture with five rows and eleven columns from a sentence.
void wordBitmap(const char *sentence, char rows[5][12]);

// Draw one frame of the moving picture for a sentence.
void wordBitmapFrame(const char *sentence, int frame, char rows[5][12]);

// Get the name of the shape that goes with the sentence.
const char *wordBitmapName(const char *sentence);

// Show the shape and its name together.
void wordBitmapShow(const char *sentence);

// Add a name and message, dropping the oldest line if the list is full.
// Shorten long entries and skip empty or invalid ones.
void chatLogLine(ChatState *chat, const char *who, const char *text);

// Print the recent chat from the oldest line to the newest.
void chatShowRecent(const ChatState *chat);

// Show three pictures for each line in the chat.
void chatVideoShow(const ChatState *chat);

// Fit the title in the middle of the top border.
void panelTop(const char *title);

// Print the message inside the panel and wrap long lines.
void panelLine(const char *text);

// Count the rows needed for a message, including one for an empty line.
int panelLineCount(const char *text);

// Draw the bottom border of the panel.
void panelBot(void);

#endif

