#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "dreamSprite.h"
#include "gen.h"
// The actions and scenes share one header.
#include "actionAnimation.h"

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

// The first entry also greets the player when they type just a character's name.
static const ChatWord chatWords[] = {
    {"talk", {"talking", "hello", "hi", "hey", "chat"}, ACTION_BEE_TALK, SCEN_TALK,
     "Hello! Type goblin or bees to choose who answers.",
     "Hello! I look after the hive.", "Hello. I guard this path."},
    {"move", {"walk", "go", "walking", "moves", "moving"}, ACTION_MOVE, SCEN_EXPLORE,
     "Use w, a, s or d on the map to move.",
     "I'll fly over here. Watch my wings!", "I'll step aside. Mind the rocks."},
    {"attack", {"fight", "hit", "attacks", "fighting", "sword", "attacking"}, ACTION_ATTACK, SCEN_BATTLE,
     "On the map, j attacks bees and f fights a goblin.",
     "Watch out! I can sting.", "Careful! I bite back."},
    {"charm", {"charms"}, ACTION_CHARM, SCEN_TALK,
     "Try charm goblin or charm bees.",
     "That smells like flowers! Let's be friends.", "A heart for me? Let's be friends."},
    {"spell", {"spells", "magic", "cast", "spark"}, ACTION_SPELL, SCEN_MYSTERY,
     "Try cast luna or cast luma with a nearby bee or goblin.",
     "Say luma to light up the hive.", "Say luma to light up my cave."},
    {"luma", {"luna"}, ACTION_LUMA, SCEN_MYSTERY,
     "Luma! A little light appears.",
     "Luma! The whole hive is glowing!", "Luma! Now I can see the cave walls."},
    {"negotiate", {"negotiating", "negotiation", "truce", "peace", "deal"}, ACTION_NEGOTIATE, SCEN_TALK,
     "Choose goblin or bees, then type negotiate.",
     "Will you leave our hive in peace? Yes or no?",
     "Shall we put this fight aside? Yes or no?"},
    {"yes", {"accept", "agree"}, ACTION_PEACE, SCEN_TALK,
     "Choose a character first.", "Deal! Let's share the flowers.",
     "Agreed. We can talk in peace."},
    {"no", {"decline", "refuse"}, ACTION_GUARD, SCEN_TALK,
     "Choose a character first.", "Then I'll guard the hive.",
     "Then I'll keep my guard up."},
    {"torch", {"fire", "light"}, ACTION_TORCH, SCEN_DANGER,
     "Look for t on the map. The torch weakens a goblin's bite.",
     "Please keep the fire away.", "A torch can soften my bite."},
    {"chest", {"heal", "health", "rest", "potion", "healing", "heals"}, ACTION_HEAL, SCEN_HEAL,
     "Step on the chest to get up to 20 health back.",
     "The chest can heal you.", "The chest can mend your wounds."},
    {"guard", {"block"}, ACTION_GUARD, SCEN_TALK,
     "A shield blocks the path.", "We guard the hive.", "I guard this corner."},
    {"flee", {"run", "escape", "running", "fleeing"}, ACTION_FLEE, SCEN_ESCAPE,
     "Leave a little space between you and the swarm.",
     "Give the swarm some room!", "Go on. Take the open path."},
    {"slash", {NULL}, ACTION_SLASH, SCEN_BATTLE,
     "This shows a swing.", "Watch my wings!", "Watch where you swing!"},
    {"stab", {"thrust"}, ACTION_STAB, SCEN_BATTLE,
     "This shows a quick lunge.", "Stay away from the hive!", "Keep that away from me."},
    {"sting", {"stings"}, ACTION_STING, SCEN_DANGER,
     "Each nearby bee can sting for 5 health.",
     "We sting when we're crowded.", "Give the bees room."},
    {"bite", {"bites"}, ACTION_BITE, SCEN_DANGER,
     "A goblin bites for 10, or 5 if you carry the torch.",
     "Watch out for goblin teeth.", "My teeth are sharp. Let's talk."},
    {"map", {"look", "north", "south", "east", "west"}, ACTION_MOVE, SCEN_EXPLORE,
     "Use m on the map to find the chest or torch.",
     "The gaps in the walls lead east.", "Watch for gaps in the walls."},
    {"treasure", {"gold", "win", "done", "victory"}, ACTION_HEAL, SCEN_VICTORY,
     "Look for the chest marked ##.", "My treasure is honey.", "Find the chest marked ##."},
    {"help", {"scared", "die"}, ACTION_BEE_TALK, SCEN_TALK,
     "Type goblin or bees, then try talk, charm or spell.",
     "Luna is the magic word. Spells hurt me!", "Try negotiate. We can make a deal."}
};

_Static_assert(sizeof chatWords / sizeof chatWords[0] <= CHAT_WORD_LIMIT,
               "Make room for all the words in the guide");

// This returns the same list for the chat and the word guide.
const ChatWord *chatDictionary(size_t *count) {
    if (count != NULL) *count = sizeof chatWords / sizeof chatWords[0];
    return chatWords;
}

// This checks one whole word against each name and its other spellings.
static const ChatWord *lookupChatWord(const char *text) {
    size_t count;  // How many words are in the guide
    const ChatWord *words = chatDictionary(&count);  // All the words we know
    for (size_t i = 0; i < count; i++) {
        if (strcmp(text, words[i].keyword) == 0) return &words[i];
        for (size_t j = 0; j < sizeof words[i].aliases / sizeof words[i].aliases[0]; j++) {
            if (words[i].aliases[j] == NULL) break;
            if (strcmp(text, words[i].aliases[j]) == 0) return &words[i];
        }
    }
    return NULL;
}

// This lets us say "talk to the bees" or "please move" without adding new actions.
static int joiningWord(const char *text) {
    static const char *const words[] = {
        "please", "to", "the", "a", "an", "with", "at", "on", "me", "can",
        "you", "i", "my", "do", "how", "where", "is", "are", "what", "your"
    };
    for (size_t i = 0; i < sizeof words / sizeof words[0]; i++) {
        if (strcmp(text, words[i]) == 0) return 1;
    }
    return 0;
}

// This reads one word at a time so "bee" works but "beetle" does not.
// A second character or a different action would make the request unclear.
const ChatWord *chatFindWord(const char *line, ChatKind *target) {
    ChatKind who = GENERAL_CHAT;   // No character named yet
    const ChatWord *word = NULL;   // The action we found
    int charmSpell = 0;          // The player can finish "charm spell" with "luna"
    int magic = 0;                 // We allow "word" after "magic"
    if (target != NULL) *target = GENERAL_CHAT;
    if (line == NULL || strlen(line) >= COMMAND_LINE_SIZE) return NULL;

    while (*line != '\0') {
        char text[COMMAND_LINE_SIZE];  // One word in lowercase
        size_t length = 0;             // Letters we have copied
        if (strchr(" \t,.!?;:", *line) != NULL) {
            line++;
            continue;
        }
        // The commands only use the letters a to z.
        while (*line != '\0') {
            int letter = tolower((unsigned char)*line);  // The next letter in the word
            if (letter < 'a' || letter > 'z') break;
            text[length++] = (char)letter;
            line++;
        }
        if (length == 0) return NULL;
        text[length] = '\0';
        if (magic && (!strcmp(text, "word") || !strcmp(text, "words"))) {
            magic = 0;
            continue;
        }
        magic = strcmp(text, "magic") == 0;
        if (joiningWord(text)) continue;

        ChatKind name = GENERAL_CHAT;  // Check whether this word names a character
        if (!strcmp(text, "bee") || !strcmp(text, "bees") || !strcmp(text, "swarm"))
            name = BEE_DIALOGUE;
        if (!strcmp(text, "goblin") || !strcmp(text, "goblins"))
            name = GOBLIN_DIALOGUE;
        if (name != GENERAL_CHAT) {
            if (who != GENERAL_CHAT && who != name) return NULL;
            who = name;
            continue;
        }

        const ChatWord *next = lookupChatWord(text);  // The new word from the guide
        if (next == NULL) return NULL;
        if (word != NULL && word != next) {
            // In "cast luna" or "charm spell" the name tells us which spell to use.
            if (next->action == ACTION_SPELL &&
                (word->action == ACTION_LUMA || word->action == ACTION_CHARM)) {
                charmSpell = word->action == ACTION_CHARM && !strcmp(text, "spell");
                continue;
            }
            // The full phrase casts Luna once. It cannot also take health with a charm.
            if (charmSpell && next->action == ACTION_LUMA) {
                word = next;
                charmSpell = 0;
                continue;
            }
            if (word->action != ACTION_SPELL ||
                (next->action != ACTION_LUMA && next->action != ACTION_CHARM)) return NULL;
        }
        word = next;
    }
    if (target != NULL) *target = who;
    if (word == NULL && who != GENERAL_CHAT) return &chatWords[0];
    return word;
}

// This gives the goblin its own talking picture instead of the bee's picture.
int chatAction(const ChatWord *word, ChatKind speaker) {
    if (word == NULL) return -1;
    if (word->action == ACTION_BEE_TALK && speaker == GOBLIN_DIALOGUE)
        return ACTION_GOBLIN_TALK;
    return word->action;
}

// This remembers a deal until we answer it or start a different topic.
const char *chatAnswer(Conversation *chat, const ChatWord *word) {
    if (chat == NULL || word == NULL) return NULL;
    int yes = strcmp(word->keyword, "yes") == 0;  // The player accepts a deal
    int no = strcmp(word->keyword, "no") == 0;    // The player turns it down
    if ((yes || no) && !chat->offered) return NULL;
    if (chat->speaker == GENERAL_CHAT) return word->bot;

    chat->offered = word->action == ACTION_NEGOTIATE;
    if (yes || word->action == ACTION_CHARM) chat->friendly = 1;
    if (no || (combatAction(word->action) && word->action != ACTION_CHARM))
        chat->friendly = 0;

    if (chat->friendly && !strcmp(word->keyword, "talk"))
        return chat->speaker == BEE_DIALOGUE ? "Hello, friend! Come see the hive."
                                              : "Hello, friend. Pull up a stone.";
    return chat->speaker == BEE_DIALOGUE ? word->bee : word->goblin;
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

    // A reply needs its command for the right picture. Keep or drop them together.
    if (chat->count == CHAT_RECENT_MAX) {
        size_t drop = 1;  // A greeting takes one line and a whole exchange takes two
        if (!strcmp(chat->who[0], "you") && strcmp(chat->who[1], "you") != 0) drop = 2;
        chat->count -= drop;
        memmove(chat->who, chat->who + drop, chat->count * sizeof chat->who[0]);
        memmove(chat->text, chat->text + drop, chat->count * sizeof chat->text[0]);

        // The save file expects unused names and messages to be empty.
        memset(chat->who + chat->count, 0, drop * sizeof chat->who[0]);
        memset(chat->text + chat->count, 0, drop * sizeof chat->text[0]);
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

// This replays the saved replies without asking the character to decide again.
void chatVideoShow(const ChatState *chat) {
    if (!readableChat(chat)) return;
    panelTop("CONVERSATION VIDEO");
    if (!chat->count) panelLine("No chat yet. Try c, t or g first.");
    panelBot();

    for (size_t i = 0; i < chat->count; i++) {
        const char *name = chat->who[i];  // The speaker stored with this message
        ChatKind kind = GENERAL_CHAT;      // Change this if a character answered
        if (!strcmp(name, "bee")) kind = BEE_DIALOGUE;
        else if (!strcmp(name, "goblin")) kind = GOBLIN_DIALOGUE;
        else if (strcmp(name, "bot")) {
            showMessage(chat, i);
            continue;
        }

        // An opening greeting has no player message before it.
        const char *line = i > 0 && !strcmp(chat->who[i - 1], "you") ?
                           chat->text[i - 1] : "talk";
        const ChatWord *word = chatFindWord(line, NULL);  // The picture for this message
        if (word == NULL) {
            // Keep older chat lines readable even if we no longer know the word.
            showMessage(chat, i);
        } else {
            actionChatReplay(chatAction(word, kind), name, chat->text[i]);
        }
    }
}

