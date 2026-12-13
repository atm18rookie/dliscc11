#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "dreamSprite.h"
#include "gen.h"

// This uses the seed and the spot in the picture to get a number for one pixel.
// The unsigned number can wrap around, so nearby spots can get different marks.
static unsigned pixelHash(unsigned seed, int offset) {
    return (seed * 31u + (unsigned)offset) * 2654435761u;
}

// This makes a five-column star with the same shape on both sides.
void genSprite(unsigned seed, char rows[3][6]) {
    if (rows == NULL) {
        return;
    }

    // Draw up to the middle, then copy each mark to the other side.
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
            unsigned bits = pixelHash(seed, row * 7 + col * 13);  // The bits for this spot
            rows[row][col] = ((bits >> 16) & 1u) ? '*' : ' ';
            rows[row][4 - col] = rows[row][col];
        }
        rows[row][5] = '\0';
    }
}

// This scores the shape of a star and returns -1 if the picture is missing.
// Seven marks score best. A mark in the middle of the bottom row adds two points.
int criticScore(const char rows[3][6]) {
    if (rows == NULL) {
        return -1;
    }

    int marks = 0;  // How many star marks the picture has
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 5; col++) {
            if (rows[row][col] == '*') {
                marks++;
            }
        }
    }
    int difference = marks > 7 ? marks - 7 : 7 - marks;  // How far the count is from seven
    return 10 - difference + (rows[2][2] == '*' ? 2 : 0);
}

// This tries eight shapes and starts the star in column x with the best one.
void spriteInit(Sprite *s, unsigned seed, int x) {
    if (s == NULL) {
        return;
    }

    char best[3][6];     // The best shape so far
    int bestScore = -1;  // Any shape can beat this first score

    // Add seven to the seed each time to try a different shape.
    for (int trial = 0; trial < 8; trial++) {
        char candidate[3][6];  // The shape we are trying
        genSprite(seed + (unsigned)trial * 7u, candidate);
        int score = criticScore(candidate);  // The score for this shape
        if (score > bestScore) {
            bestScore = score;
            memcpy(best, candidate, sizeof best);
        }
    }

    // Move each row left by one more place per frame and wrap the marks around.
    for (int frame = 0; frame < 3; frame++) {
        for (int row = 0; row < 3; row++) {
            for (int col = 0; col < 5; col++) {
                s->frames[frame][row][col] = best[row][(col + frame) % 5];
            }
            s->frames[frame][row][5] = '\0';
        }
    }
    s->quality = bestScore;
    s->x = x;
    s->y = 1;
    s->vy = 0;
    s->frame = 0;
}

// This moves the star for one turn and changes its picture.
void spritePhysics(Sprite *s) {
    if (s == NULL || s->vy < -ROWS || s->vy > ROWS || s->y < 1 ||
        s->y > ROWS - 2 || s->frame < 0 || s->frame >= 3) {
        return;
    }

    // Gravity pulls the star down. It bounces when it reaches the bottom row.
    s->vy++;
    s->y += s->vy;
    if (s->y >= ROWS - 2) {
        s->y = ROWS - 2;
        s->vy = -(s->vy / 2) - 4;
    } else if (s->y < 1) {
        s->y = 1;
        s->vy = 1;
    }
    s->frame = (s->frame + 1) % 3;
}

// This draws the star in less detail when the player is farther away.
void stampSprite(char grid[ROWS][COLS], const Sprite *s, int px, int py) {
    if (grid == NULL || s == NULL || s->x < 0 || s->x >= COLS ||
        s->y < 0 || s->y >= ROWS || s->frame < 0 || s->frame >= 3) {
        return;
    }

    // Check the player's position before we square the gaps across and down the map.
    int dx = px < 0 || px >= COLS ? COLS : px - s->x;
    int dy = py < 0 || py >= ROWS ? ROWS : py - s->y;
    int squared = dx * dx + dy * dy;  // The distance to the player squared
    if (squared > 60) {
        if (!isWall(s->x, s->y)) {
            stampChar(grid, s->y, s->x, '.');
        }
        return;
    }

    char mark = squared > 20 || s->frame == 2 ? '+' : '*';  // A plus sign looks dimmer
    // Put the middle of the picture on the star's map space and skip any walls.
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 5; col++) {
            int x = s->x + col - 2;  // The column to draw in
            int y = s->y + row - 1;  // The row to draw in
            if (s->frames[s->frame][row][col] == '*' && !isWall(x, y)) {
                stampChar(grid, y, x, mark);
            }
        }
    }
}

// This structure keeps the words and replies for one topic together.
typedef struct Topic {
    const char *name;        // The topic name shown in the list
    const char *keys[4];     // Words to find, with NULL in any spare spaces
    const char *replies[3];  // Three answers the bot can give
} Topic;

// The first topic in this list wins if two topics get the same score.
static const Topic topics[] = {
    { "torch", { "torch", "fire", "light" },
      { "the torch makes nearby bees flee.",
        "the torch halves goblin damage.",
        "look for t on the map to find the torch." } },
    { "bees", { "bee", "bees", "swarm", "buzz" },
      { "the bees choose a plan each turn.",
        "wounded bees may try to flee.",
        "each nearby bee can sting for 5." } },
    { "chest", { "chest", "heal", "health" },
      { "step onto the chest to heal.",
        "health low? find the double-hash chest.",
        "the chest restores up to 20 health once." } },
    { "goblins", { "goblin", "goblins", "bite", "green" },
      { "goblins bite for 10, or 5 if you carry the torch.",
        "stand beside a goblin to talk or fight.",
        "goblin bites are weaker in torchlight." } },
    { "greeting", { "hello", "hi", "hey" },
      { "hello, walker of bitmaps.",
        "oh. hello. mind the swarm.",
        "hello! ask me about the torch." } },
    { "help", { "help", "scared", "die" },
      { "type /quit to return to the map.",
        "type m on the map to find a chest or torch.",
        "a chest or a falling star can restore health." } }
};

enum { TOPIC_COUNT = sizeof topics / sizeof topics[0] };  // How many topics we can check

// This counts how many different words match each topic.
// It returns the best topic number or -1 if no words match.
static int scoreTopics(const char *sentence, int scores[TOPIC_COUNT]) {
    int best = -1;  // No topic has any points yet

    // Check each word once, even if the player typed it more than once.
    for (int i = 0; i < TOPIC_COUNT; i++) {
        scores[i] = 0;
        for (int key = 0; key < 4 && topics[i].keys[key] != NULL; key++) {
            if (hasWord(sentence, topics[i].keys[key])) {
                scores[i]++;
            }
        }
        if (scores[i] > 0 && (best < 0 || scores[i] > scores[best])) {
            best = i;
        }
    }
    return best;
}

// This finds the best topic for the sentence or returns -1 if none match.
int chatBotTopic(const char *sentence) {
    int scores[TOPIC_COUNT];  // How many words matched each topic
    return scoreTopics(sentence, scores);
}

// This uses the sentence to pick one of the three replies for a topic.
static const char *topicReply(const char *sentence, int topic) {
    // If no topic matched, show the player a word to try next.
    static const char *const fallback[3] = {
        "try asking about the torch, bees or chest.",
        "try hello or help.",
        "type animate to preview an action."
    };
    unsigned pick = hashWord(sentence) % 3;  // Which reply to use
    if (topic < 0) {
        return fallback[pick];
    }
    return topics[topic].replies[pick];
}

// This finds a topic and picks a reply for the player's sentence.
const char *chatBot(const char *sentence) {
    return topicReply(sentence, chatBotTopic(sentence));
}

// This turns the player's words into a shaded picture nine spaces wide.
void dreamPicture(const char *sentence) {
    unsigned seed = hashWord(sentence);  // The number we get from the words
    puts("Shaded picture");
    puts("+---------+");

    // Make the lower rows darker and vary the shade across each row.
    for (int row = 0; row < 5; row++) {
        putchar('|');
        for (int col = 0; col < 9; col++) {
            unsigned bits = pixelHash(seed, row * 41 + col * 17);  // The bits for this spot
            int depth = (int)((bits >> 16) % 5) + row;           // The shade from 0 to 8
            putchar(intensityToChar(255 - depth * 25));
        }
        puts("|");
    }
    puts("+---------+");
}

// This gives us the name of the shape that goes with the sentence.
const char *wordBitmapName(const char *sentence) {
    // Keep the names in the same order as the four shapes drawn below.
    static const char *const names[] = { "cube", "diamond", "wave", "spiral" };
    return names[hashWord(sentence) % 4];
}

// This draws a picture five rows high and eleven spaces wide from the sentence.
void wordBitmap(const char *sentence, char rows[5][12]) {
    if (rows == NULL) {
        return;
    }

    unsigned seed = hashWord(sentence);  // The number we get from the sentence
    unsigned kind = seed % 4;            // Which of the four shapes to draw
    // Measure each spot from the middle of the picture.
    for (int row = 0; row < 5; row++) {
        for (int col = 0; col < 11; col++) {
            unsigned bits = pixelHash(seed, row * 37 + col * 19) >> 16;  // Bits for small changes
            int x = col - 5;              // How far left or right
            int y = row - 2;              // How far up or down
            int squared = x * x + y * y;  // The distance from the middle squared
            int on;                       // 1 means draw a star, 0 means leave a space

            if (kind == 0) {
                on = (squared >= 2 && squared <= 8) || (bits & 7u) == 0;
            } else if (kind == 1) {
                // Add both distances without their signs to give the diamond straight sides.
                int distance = (x < 0 ? -x : x) + (y < 0 ? -y : y);
                on = distance <= 4 && (bits & 3u) != 0;
            } else if (kind == 2) {
                on = (col + row * row) % 5 <= 1 || (bits & 7u) == 1;
            } else {
                on = (squared + col * 2 + row * 3) % 7 <= 1 || (bits & 7u) == 2;
            }
            rows[row][col] = on ? '*' : ' ';
        }
        rows[row][11] = '\0';
    }
}

// This makes one moving frame from the picture for a sentence.
// If the frame number is negative, wrap the starting column back into the row.
void wordBitmapFrame(const char *sentence, int frame, char rows[5][12]) {
    if (rows == NULL) {
        return;
    }

    char base[5][12];  // The picture before we move it
    unsigned seed = hashWord(sentence) + (unsigned)frame * 17u;  // The seed for this frame
    int offset = frame % 11;  // How far to shift the picture left
    if (offset < 0) {
        offset += 11;
    }
    wordBitmap(sentence, base);

    // Read from the shifted column and add a few plus signs and dots.
    for (int row = 0; row < 5; row++) {
        for (int col = 0; col < 11; col++) {
            int source = (col + offset) % 11;  // Where to read the old mark
            unsigned bits = pixelHash(seed, row * 37 + col * 19) >> 16;  // Bits for the new marks
            if (base[row][source] == '*') {
                rows[row][col] = bits % 5 == 0 ? '+' : '*';
            } else {
                rows[row][col] = bits % 13 == 0 ? '.' : ' ';
            }
        }
        rows[row][11] = '\0';
    }
}

// This prints the five rows with the same space on the left as the action picture.
static void showBitmap(const char rows[5][12]) {
    char line[32];  // One row with its left margin
    for (int row = 0; row < 5; row++) {
        snprintf(line, sizeof line, "       %.11s", rows[row]);
        panelLine(line);
    }
}

// This shows the shape and its name for the player's sentence.
void wordBitmapShow(const char *sentence) {
    char rows[5][12];         // The five rows of the picture
    char title[PANEL_WIDTH];  // The title with the shape name

    wordBitmap(sentence, rows);
    snprintf(title, sizeof title, "WORD BITMAP - %s", wordBitmapName(sentence));
    panelTop(title);
    showBitmap(rows);
    panelBot();
}

// This shows the bot's reply, the word scores and both pictures.
void chatBotShow(const char *sentence) {
    int scores[TOPIC_COUNT];                   // How many words matched each topic
    int best = scoreTopics(sentence, scores);  // The topic to mark in the list

    printf("bot: \"%s\"\n", topicReply(sentence, best));
    puts("Dictionary matches");
    // Show the scores so the player can see why the bot picked that topic.
    for (int i = 0; i < TOPIC_COUNT; i++) {
        printf("  %-9s %d%s\n", topics[i].name, scores[i], i == best ? "  <- selected" : "");
    }
    if (best < 0) {
        puts("  No match. Showing a fallback reply.");
    }
    dreamPicture(sentence);
    wordBitmapShow(sentence);
}

// This replaces tabs and other nonprinting characters with a space.
static char panelMark(char byte) {
    return byte >= ' ' && byte <= '~' ? byte : ' ';
}

// This shortens a long title to fit and puts it in the middle of the top border.
void panelTop(const char *title) {
    if (title == NULL) {
        return;
    }

    char heading[PANEL_WIDTH];  // The part of the title we can print
    int length = 0;             // How many spaces the title takes up
    while (length < PANEL_WIDTH - 2 && title[length] != '\0') {
        heading[length] = panelMark(title[length]);
        length++;
    }
    heading[length] = '\0';
    int left = (PANEL_WIDTH - length - 2) / 2;       // Stars on the left
    int right = PANEL_WIDTH - left - length - 2;    // Stars on the right

    // Leave one space between the title and the stars on each side.
    putchar('\n');
    for (int col = 0; col < left; col++) {
        putchar('*');
    }
    printf(" %s ", heading);
    for (int col = 0; col < right; col++) {
        putchar('*');
    }
    putchar('\n');
}

// This counts how many rows the text needs and prints them if asked.
// The count must match the printed rows so the next frame starts in the right place.
static int layoutText(const char *text, int draw) {
    if (text == NULL) {
        return 0;
    }

    const int width = PANEL_WIDTH - 4;  // Room for text between the two borders
    int rows = 0;                       // How many rows we have counted
    do {
        char line[PANEL_WIDTH];  // The row we are filling
        int length = 0;          // How many spaces we have filled
        int space = -1;          // The last place we can break the line

        while (length < width && text[length] != '\0') {
            line[length] = panelMark(text[length]);
            if (line[length] == ' ') {
                space = length;
            }
            length++;
        }

        // Move a whole word to the next row if there is a space to break at.
        if (text[length] != '\0' && text[length] != ' ' && space > 0) {
            length = space;
        }
        line[length] = '\0';
        if (draw) {
            printf("* %-*s *\n", width, line);
        }
        if (rows == INT_MAX) {
            return INT_MAX;
        }
        rows++;
        text += length;
        while (*text == ' ') {
            text++;
        }
    } while (*text != '\0');
    return rows;
}

// This prints a message inside the panel, using more rows if needed.
void panelLine(const char *text) {
    layoutText(text, 1);
}

// This counts the rows the message will take up without printing it.
int panelLineCount(const char *text) {
    return layoutText(text, 0);
}

// This draws a row of stars along the bottom of the panel.
void panelBot(void) {
    for (int col = 0; col < PANEL_WIDTH; col++) {
        putchar('*');
    }
    putchar('\n');
}

// This checks that the chat list fits and each name has a message.
static int readableChat(const ChatState *chat) {
    if (chat == NULL || chat->count > CHAT_RECENT_MAX) {
        return 0;
    }

    // Both strings must end in their own space before we can print them.
    for (size_t i = 0; i < chat->count; i++) {
        if (chat->who[i][0] == '\0' || chat->text[i][0] == '\0' ||
            memchr(chat->who[i], '\0', CHAT_WHO_CAPACITY) == NULL ||
            memchr(chat->text[i], '\0', CHAT_TEXT_CAPACITY) == NULL) {
            return 0;
        }
    }
    return 1;
}

// This copies a name or message and stops before it runs out of room.
// It returns 0 for missing or invalid text and 1 if the copy can be saved.
static int copyChatField(char *field, size_t capacity, const char *text) {
    if (capacity < 2 || text == NULL || *text == '\0') {
        return 0;
    }

    size_t length = 0;  // How many bytes we have copied
    while (length < capacity - 1 && text[length] != '\0') {
        char ch = text[length];  // The next letter or mark to check
        if (ch != '\t' && (ch < ' ' || ch > '~')) {
            return 0;
        }
        field[length++] = ch;
    }
    field[length] = '\0';
    return 1;
}

// This adds a speaker and a message to the recent chat.
// Copy both first in case they come from a line we are about to move.
void chatLogLine(ChatState *chat, const char *who, const char *text) {
    char speaker[CHAT_WHO_CAPACITY] = {0};   // A copy of the speaker's name
    char message[CHAT_TEXT_CAPACITY] = {0};  // A copy of the message

    if (!readableChat(chat) || !copyChatField(speaker, sizeof speaker, who) ||
        !copyChatField(message, sizeof message, text)) {
        return;
    }

    // Drop the oldest line and move each name along with its message.
    if (chat->count == CHAT_RECENT_MAX) {
        memmove(chat->who, chat->who + 1, sizeof chat->who - sizeof chat->who[0]);
        memmove(chat->text, chat->text + 1, sizeof chat->text - sizeof chat->text[0]);
        chat->count--;
    }
    memcpy(chat->who[chat->count], speaker, sizeof speaker);
    memcpy(chat->text[chat->count], message, sizeof message);
    chat->count++;
}

// This prints the name and message for one line of chat.
static void showMessage(const ChatState *chat, size_t i) {
    // Leave enough room for the name, the message and the gap between them.
    char line[CHAT_WHO_CAPACITY + CHAT_TEXT_CAPACITY + 2];
    snprintf(line, sizeof line, "%s: %s", chat->who[i], chat->text[i]);
    panelLine(line);
}

// This shows recent messages in the order the player saw them.
void chatShowRecent(const ChatState *chat) {
    if (!readableChat(chat)) {
        return;
    }
    panelTop("RECENT CHAT LOG");
    if (chat->count == 0) {
        panelLine("(nothing yet - say something!)");
    }

    // The oldest message still in the list comes first.
    for (size_t i = 0; i < chat->count; i++) {
        showMessage(chat, i);
    }
    panelBot();
}

// This shows three pictures for each saved message without changing the chat.
void chatVideoShow(const ChatState *chat) {
    if (!readableChat(chat)) {
        return;
    }
    char title[PANEL_WIDTH];  // The message count or the frame name
    char rows[5][12];         // The five rows to show in this frame

    panelTop("CONVERSATION VIDEO");
    if (chat->count == 0) {
        panelLine("No chat yet. Try c, t or g first.");
    } else {
        snprintf(title, sizeof title, "Replaying %zu chat lines.", chat->count);
        panelLine(title);
    }
    panelBot();

    // Start each message one frame later so the pictures vary during the replay.
    for (size_t i = 0; i < chat->count; i++) {
        for (int frame = 0; frame < 3; frame++) {
            snprintf(title, sizeof title, "FRAME %d/3 - %s", frame + 1, chat->who[i]);
            panelTop(title);
            showMessage(chat, i);
            wordBitmapFrame(chat->text[i], (int)i + frame, rows);
            showBitmap(rows);
            panelBot();
        }
    }
}

