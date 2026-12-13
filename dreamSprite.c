#include <stdio.h>
#include <string.h>
#include "dreamSprite.h"
#include "gen.h"

// This builds one small, symmetric star from a number called a seed.
void genSprite(unsigned seed, char rows[3][6]) {
    int r, c;
    for (r = 0; r < 3; r++) {
        for (c = 0; c < 3; c++) {
            // Mix the seed with the row and column so each position gets a repeatable mark.
            unsigned h = seed * 31 + (unsigned)(r * 7 + c * 13);
            h = h * 2654435761u;
            rows[r][c]     = ((h >> 16) & 1) ? '*' : ' ';
            // Copy each mark to the other side to make both halves match.
            rows[r][4 - c] = rows[r][c];
        }
        rows[r][5] = '\0';
    }
}

// This scores how clearly a star shape will show on the map.
int criticScore(const char rows[3][6]) {
    int r, c, stars = 0, score;
    for (r = 0; r < 3; r++)
        for (c = 0; c < 5; c++)
            if (rows[r][c] == '*') stars++;
    // Favor shapes close to seven marks and give two extra points for a marked bottom center.
    score = 10 - (stars > 7 ? stars - 7 : 7 - stars);
    if (rows[2][2] == '*') score += 2;
    return score;
}

// This shifts the five visible marks and wraps them around to the start.
static void rotateRow(const char in[6], char out[6], int shift) {
    int i;
    for (i = 0; i < 5; i++)
        out[i] = in[(i + shift) % 5];
    out[5] = '\0';
}

// This chooses a star shape and prepares its three animation frames.
void spriteInit(Sprite *s, unsigned seed, int x) {
    char best[3][6], cand[3][6];
    int bestScore = -1, t, f, r;
    // Try eight nearby seeds so the star can start from the best-scoring candidate.
    for (t = 0; t < 8; t++) {
        int sc;
        genSprite(seed + (unsigned)(t * 7), cand);
        sc = criticScore(cand);
        if (sc > bestScore) {
            bestScore = sc;
            memcpy(best, cand, sizeof best);
        }
    }

    // Rotate by a different amount for each frame so the shape flickers as it falls.
    for (f = 0; f < 3; f++)
        for (r = 0; r < 3; r++)
            rotateRow(best[r], s->frames[f][r], f);
    s->quality = bestScore;
    s->x = x;
    s->y = 1;
    s->vy = 0;
    s->frame = 0;
}

// This moves a falling star and advances its animation.
void spritePhysics(Sprite *s) {
    s->vy += 1;
    s->y  += s->vy;
    // Reverse the speed at the floor so the star can rise again.
    if (s->y >= ROWS - 2) {
        s->y = ROWS - 2;
        s->vy = -(s->vy / 2) - 4;
    }
    if (s->y < 1) { s->y = 1; s->vy = 1; }
    s->frame = (s->frame + 1) % 3;
}

// This draws a star without covering any walls.
void stampSprite(char grid[ROWS][COLS], const Sprite *s, int px, int py) {
    int r, c, dx, dy, dist2;
    char ink;

    // Check the star's position and frame before using them to read or draw.
    if (s->x < 0 || s->x >= COLS || s->y < 0 || s->y >= ROWS ||
        s->frame < 0 || s->frame >= 3) return;

    // Use squared distance so we can check how far away it looks without finding a square root.
    dx = px < 0 || px >= COLS ? COLS : px - s->x;
    dy = py < 0 || py >= ROWS ? ROWS : py - s->y;
    dist2 = dx * dx + dy * dy;
    // A faraway star only needs a dot, while a closer one shows its shape.
    if (dist2 > 60) {
        if (!isWall(s->x, s->y)) stampChar(grid, s->y, s->x, '.');
        return;
    }
    ink = dist2 > 20 ? '+' : '*';
    if (s->frame == 2 && ink == '*') ink = '+';
    // Center the pattern on the star's position and skip wall cells.
    for (r = 0; r < 3; r++)
        for (c = 0; c < 5; c++)
            if (s->frames[s->frame][r][c] == '*' && !isWall(s->x + c - 2, s->y + r - 1))
                stampChar(grid, s->y + r - 1, s->x + c - 2, ink);
}

// This pairs three search words with three replies for one general-chat topic.
typedef struct Topic {
    const char *keys[3];
    const char *replies[3];
} Topic;

// These are the topics the general chatbot can recognize in a sentence.
static const Topic topics[6] = {
    { { "torch", "fire", "light" },
      { "the torch? grab it and the swarm keeps its distance.",
        "fire is a torch's way of saying boo.",
        "the torch turns hunters into runners." } },
    { { "bee", "swarm", "buzz" },
      { "the bees re-decide their plans every turn. rude but honest.",
        "hurt a bee and the rest remember.",
        "they chase, they flee, they guard, they gossip." } },
    { { "chest", "heal", "health" },
      { "the chest glows for a reason. stand on it.",
        "health low? find the double-hash box.",
        "the chest gives back what the bees take." } },
    { { "goblin", "bite", "green" },
      { "goblins bite for 10. do not shake hands.",
        "green and grumpy. walk around.",
        "a goblin is just a bee with worse manners." } },
    { { "hello", "hi", "hey" },
      { "hello, walker of bitmaps.",
        "oh. hello. mind the swarm.",
        "hello! the floor is procedurally pleased to meet you." } },
    { { "help", "scared", "die" },
      { "keep moving. standing still feeds the swarm.",
        "tip: the torch turns hunters into cowards.",
        "health only comes back at chests and falling stars. run." } }
};

// Use these lines when none of the topics earns a point.
static const char *fallback[3] = {
    "the bot blinks in asterisks.",
    "unparseable. the bot is a dictionary, not a wizard.",
    "try asking about the torch, the bees, or the chest."
};

// These names match the order of the topics in the score display.
static const char *topicNames[6] = {
    "torch", "bees", "chest", "goblins", "greeting", "help"
};

// This makes a lowercase copy for searching words while leaving room for the ending zero.
static void lowerCopy(const char *in, char out[64]) {
    int i;
    for (i = 0; in[i] != '\0' && i < 63; i++)
        out[i] = (in[i] >= 'A' && in[i] <= 'Z') ? in[i] + 32 : in[i];
    out[i] = '\0';
}

// This gives each topic one point for every key found anywhere in the sentence.
static void topicScores(const char *lower, int scores[6]) {
    int i, k;
    for (i = 0; i < 6; i++) {
        scores[i] = 0;
        for (k = 0; k < 3; k++)
            if (strstr(lower, topics[i].keys[k]) != NULL)
                scores[i]++;
    }
}

// This returns the highest-scoring topic, or minus one when no keys matched.
int chatBotTopic(const char *sentence) {
    char lower[64];
    int scores[6];
    int i, best = -1, bestScore = 0;
    lowerCopy(sentence, lower);
    topicScores(lower, scores);
    // Only replace the winner for a higher score so the earliest topic wins a tie.
    for (i = 0; i < 6; i++)
        if (scores[i] > bestScore) { bestScore = scores[i]; best = i; }
    return best;
}

// This uses the sentence hash to pick one of the topic's three replies.
const char *chatBot(const char *sentence) {
    int best = chatBotTopic(sentence);
    if (best < 0) return fallback[hashWord(sentence) % 3];
    return topics[best].replies[hashWord(sentence) % 3];
}

// This turns a sentence into a small shaded picture.
void dreamPicture(const char *sentence) {
    unsigned seed = hashWord(sentence);
    int r, c;
    printf("bot dreams your sentence in pseudo-3d:\n");
    printf("+---------+\n");
    for (r = 0; r < 5; r++) {
        printf("|");
        // Use the seed and coordinates to pick a brightness for each position.
        for (c = 0; c < 9; c++) {
            unsigned h = seed * 31 + (unsigned)(r * 41 + c * 17);
            int height;
            h = h * 2654435761u;
            height = (int)((h >> 16) % 5) + r;
            putchar(intensityToChar(255 - height * 25));
        }
        printf("|\n");
    }
    printf("+---------+\n");
}

// This uses the same remainder as the picture code to name the chosen shape.
const char *wordBitmapName(const char *sentence) {
    static const char *names[4] = { "cube", "diamond", "wave", "spiral" };
    return names[hashWord(sentence) % 4];
}

// This draws the simple picture used for a sentence.
void wordBitmap(const char *sentence, char rows[5][12]) {
    unsigned seed = hashWord(sentence);
    int kind = (int)(seed % 4);
    int r, c;
    for (r = 0; r < 5; r++) {
        for (c = 0; c < 11; c++) {
            unsigned h = seed * 31 + (unsigned)(r * 37 + c * 19);
            // Measure each position from the center so the shape can use distance rules.
            int cx = c - 5;
            int cy = r - 2;
            int dist2 = cx * cx + cy * cy;
            int man = (cx < 0 ? -cx : cx) + (cy < 0 ? -cy : cy);
            int on = 0;
            h = h * 2654435761u;
            // Use a different drawing rule for each kind, with a few marks chosen from the seed.
            if (kind == 0)
                on = (dist2 >= 2 && dist2 <= 8) || ((h >> 16) & 7) == 0;
            else if (kind == 1)
                on = (man <= 4 && ((h >> 16) & 3) != 0);
            else if (kind == 2)
                on = ((c + r * r) % 5 <= 1) || ((h >> 16) & 7) == 1;
            else
                on = ((dist2 + c * 2 + r * 3) % 7 <= 1) || ((h >> 16) & 7) == 2;
            rows[r][c] = on ? '*' : ' ';
        }
        // End each picture row with a zero so it can be printed as text.
        rows[r][11] = '\0';
    }
}

// This shows a sentence picture with its shape name.
void wordBitmapShow(const char *sentence) {
    char rows[5][12];
    char title[46];
    char buf[32];
    int i;
    wordBitmap(sentence, rows);
    snprintf(title, sizeof title, "WORD BITMAP - %s", wordBitmapName(sentence));
    panelTop(title);
    panelLine("your sentence, ground into an object:");
    for (i = 0; i < 5; i++) {
        snprintf(buf, sizeof buf, "       %.11s", rows[i]);
        panelLine(buf);
    }
    panelLine("same words = same bitmap (hash, not luck)");
    panelBot();
}

// This shifts a sentence picture and changes some marks to make one moving frame.
void wordBitmapFrame(const char *sentence, int frame, char rows[5][12]) {
    char base[5][12];
    unsigned seed = hashWord(sentence) + (unsigned)frame * 17u;
    // Wrap the shift to a valid column before reading the base picture.
    int offset = frame % 11;
    int r, c;
    if (offset < 0) offset += 11;
    wordBitmap(sentence, base);
    for (r = 0; r < 5; r++) {
        for (c = 0; c < 11; c++) {
            // Read from the shifted column and use the frame seed to pick accent marks.
            int src = (c + offset) % 11;
            unsigned h = seed * 31 + (unsigned)(r * 37 + c * 19);
            h = h * 2654435761u;
            if (base[r][src] == '*')
                rows[r][c] = ((h >> 16) % 5 == 0) ? '+' : '*';
            else
                rows[r][c] = ((h >> 16) % 13 == 0) ? '.' : ' ';
        }
        rows[r][11] = '\0';
    }
}

// This shows the recent chat again as a sequence of pictures.
void chatVideoShow(const ChatState *chat) {
    char title[46];
    char buf[96];
    char rows[5][12];
    size_t i;
    int f, r;
    panelTop("CONVERSATION VIDEO");
    if (chat->count == 0) {
        panelLine("no chat yet. press c or t first.");
    } else {
        snprintf(buf, sizeof buf, "replaying %zu lines as a bitmap film", chat->count);
        panelLine(buf);
        panelLine("same words + same frame = same picture");
    }
    panelBot();
    // Make three frames from each stored line without adding another entry to the chat.
    for (i = 0; i < chat->count; i++) {
        for (f = 0; f < 3; f++) {
            snprintf(title, sizeof title, "FRAME %d/3 - %s", f + 1, chat->who[i]);
            panelTop(title);
            snprintf(buf, sizeof buf, "%s: %s", chat->who[i], chat->text[i]);
            panelLine(buf);
            wordBitmapFrame(chat->text[i], (int)i + f, rows);
            for (r = 0; r < 5; r++) {
                snprintf(buf, sizeof buf, "       %.11s", rows[r]);
                panelLine(buf);
            }
            panelLine("hash + frame number = moving bitmap");
            panelBot();
        }
    }
}

// This displays the reply, how the bot chose it, and the sentence pictures.
void chatBotShow(const char *sentence) {
    char lower[64];
    int scores[6];
    int i, best;
    lowerCopy(sentence, lower);
    topicScores(lower, scores);
    best = chatBotTopic(sentence);

    printf("bot: \"%s\"\n", chatBot(sentence));

    // Show the points and reply index so the player can see how the rules worked.
    printf("bot trace (how i decided, in pseudocode):\n");
    printf("  lower <- lowercase(sentence)\n");
    printf("  for each topic: score <- count(keywords found in lower)\n");
    for (i = 0; i < 6; i++)
        printf("    %-9s %d point%s%s\n", topicNames[i], scores[i],
               scores[i] == 1 ? " " : "s", i == best ? "  <-- wins" : "");
    printf("  if no topic scored: answer a fallback line\n");
    printf("  reply <- replies[hash(sentence) mod 3] = replies[%u]\n",
           hashWord(sentence) % 3);

    dreamPicture(sentence);
    wordBitmapShow(sentence);
}

// Every terminal panel takes 46 columns, including its edges.
#define PANEL_W 46
// Leave room for two border characters and two spaces around the text.
#define PANEL_TEXT_W (PANEL_W - 4)

// This centers a title between the panel's border marks.
void panelTop(const char *title) {
    size_t titleLength = strlen(title);
    int i, left, right;
    // Shorten a long title first so both sides still fit.
    int tlen = titleLength > PANEL_W - 2 ? PANEL_W - 2 : (int)titleLength;
    left = (PANEL_W - tlen - 2) / 2;
    right = PANEL_W - left - tlen - 2;
    printf("\n");
    for (i = 0; i < left; i++) putchar('*');
    printf(" %.*s ", tlen, title);
    for (i = 0; i < right; i++) putchar('*');
    printf("\n");
}

// This pads or shortens one line to keep the panel width fixed.
void panelLine(const char *text) {
    printf("* %-*.*s *\n", PANEL_TEXT_W, PANEL_TEXT_W, text);
}

// This prints the bottom border of a panel.
void panelBot(void) {
    int i;
    for (i = 0; i < PANEL_W; i++) putchar('*');
    printf("\n");
}

// This appends a chat line to the file and keeps it in the recent replay.
void chatLogLine(ChatState *chat, const char *who, const char *text) {
    char speaker[CHAT_WHO_CAPACITY] = {0};
    char message[CHAT_TEXT_CAPACITY] = {0};
    FILE *file;
    int written = 0;

    // Make bounded copies before shifting the replay in case the input came from it.
    snprintf(speaker, sizeof speaker, "%s", who);
    snprintf(message, sizeof message, "%s", text);

    // Append to the file so a new line does not erase earlier messages.
    file = fopen("chatlog.txt", "a");
    if (file != NULL) {
        written = fprintf(file, "%s: %s\n", speaker, message) >= 0;
        if (fclose(file) != 0) {
            written = 0;
        }
    }
    if (!written) {
        puts("Could not update chatlog.txt.");
    }

    // When the replay is full, move both arrays together to drop the oldest line.
    if (chat->count == CHAT_RECENT_MAX) {
        memmove(chat->who, chat->who + 1, sizeof chat->who - sizeof chat->who[0]);
        memmove(chat->text, chat->text + 1, sizeof chat->text - sizeof chat->text[0]);
        chat->count--;
    }
    memcpy(chat->who[chat->count], speaker, sizeof speaker);
    memcpy(chat->text[chat->count], message, sizeof message);
    chat->count++;
}

// This shows the speaker and text of each retained chat line.
void chatShowRecent(const ChatState *chat) {
    char buf[96];

    size_t i;
    panelTop("RECENT CHAT LOG");
    if (chat->count == 0)
        panelLine("(nothing yet - say something!)");
    for (i = 0; i < chat->count; i++) {
        snprintf(buf, sizeof buf, "%s: %s", chat->who[i], chat->text[i]);
        panelLine(buf);
    }
    panelBot();
}
