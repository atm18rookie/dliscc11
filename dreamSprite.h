#ifndef DREAMSPRITE_H
#define DREAMSPRITE_H

#include <stddef.h>
#include "canvasCode.h"

// The replay keeps the six most recent chat lines.
#define CHAT_RECENT_MAX 6
// A speaker name can use seven characters plus the ending zero.
#define CHAT_WHO_CAPACITY 8
// A replay line can use 71 characters plus the ending zero.
#define CHAT_TEXT_CAPACITY 72

// This stores the art, position, and movement of one falling star.
typedef struct Sprite {
    // Three frames each have three rows of five marks and a string ending.
    char frames[3][3][6];

    // These are the current map column and row of the star.
    int x, y;
    // Positive vertical speed moves the star down.
    int vy;
    // This is the frame index currently shown.
    int frame;
    // This is the score of the chosen shape.
    int quality;
} Sprite;

// This stores a short conversation that can be replayed or saved.
typedef struct ChatState {
    // Each name matches the message at the same index.
    char who[CHAT_RECENT_MAX][CHAT_WHO_CAPACITY];
    char text[CHAT_RECENT_MAX][CHAT_TEXT_CAPACITY];
    // This counts the occupied replay slots.
    size_t count;
} ChatState;

// This picks the star art and sets its starting position.
void spriteInit(Sprite *s, unsigned seed, int x);
// This fills one possible star shape from the seed.
void genSprite(unsigned seed, char rows[3][6]);
// This scores a possible star shape.
int  criticScore(const char rows[3][6]);
// This moves the star and selects its next animation frame.
void spritePhysics(Sprite *s);
// This draws the star using its distance from the player.
void stampSprite(char grid[ROWS][COLS], const Sprite *s, int px, int py);
// This gives the general chatbot's reply to a sentence.
const char *chatBot(const char *sentence);
// This finds the best matching general-chat topic.
int  chatBotTopic(const char *sentence);
// This prints a small shaded picture from the sentence.
void dreamPicture(const char *sentence);
// This shows the general chatbot's reply, topic scores, and pictures.
void chatBotShow(const char *sentence);

// This fills a five-row picture from the sentence.
void wordBitmap(const char *sentence, char rows[5][12]);
// This fills one numbered frame of the sentence picture.
void wordBitmapFrame(const char *sentence, int frame, char rows[5][12]);
// This names the shape chosen for the sentence.
const char *wordBitmapName(const char *sentence);
// This displays the sentence picture in a panel.
void wordBitmapShow(const char *sentence);
// This displays the conversation stored in memory.
void chatVideoShow(const ChatState *chat);

// This prints the title and top edge of a terminal panel.
void panelTop(const char *title);
// This puts one line of text inside the panel.
void panelLine(const char *text);
// This closes the panel with a bottom edge.
void panelBot(void);

// This adds a line to the chat file and to the recent replay.
void chatLogLine(ChatState *chat, const char *who, const char *text);
// This prints the messages currently retained for replay.
void chatShowRecent(const ChatState *chat);

#endif
