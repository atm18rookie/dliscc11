#include <windows.h>

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "actionAnimation.h"
#include "dreamSprite.h"
#include "gen.h"

// Each action number matches its place in this list of pictures and captions.
static const Action3D actionClips[ACTION_COUNT] = {
    { ACTION_SLASH, "slash",
      { { "@  b",  "@\\ b", "@  b" },
        { "@- b",  "@--b", "@- b" },
        { "@--b", "@--*", "@--b" } },
      { "the blade paints a wide arc.",
        "slash: close, bright, and final.",
        "one swing becomes three frames." },
      4, 3 },

    { ACTION_STAB, "stab",
      { { "@   b", "@   b", "@   b" },
        { "@-  b", "@-  b", "@-  b" },
        { "@---*", "@---b", "@---b" } },
      { "a straight line finds the gap.",
        "stab: the shortest path between two points.",
        "thrust, freeze, return." },
      5, 3 },

    { ACTION_STING, "sting",
      { { "b  @", " b @", "b  @" },
        { "b- @", "b- @", "b  @" },
        { "b--*", "b--@", "b  @" } },
      { "the bee arrives like punctuation.",
        "sting: a tiny dash with a sharp end.",
        "the swarm writes its exclamation mark." },
      4, 3 },

    { ACTION_BITE, "bite",
      { { "g  @", "gv @", "g  @" },
        { "gv @", "gvv@", "g  @" },
        { "gvv*", "gv @", "g  @" } },
      { "the goblin opens a green door.",
        "bite: two teeth, one bad idea.",
        "the v becomes a wound." },
      4, 3 },

    { ACTION_HEAL, "heal",
      { { "#  @", "#+ @", "#  @" },
        { "#+ @", "##+@", "#+ @" },
        { "##+*", "#+ @", "#  @" } },
      { "the chest pours light back in.",
        "heal: plus signs behaving like medicine.",
        "health rises like water in a jar." },
      4, 3 },

    { ACTION_GUARD, "guard",
      { { "[]  b", "[]  b", "[]  b" },
        { "[]- b", "[]  b", "[]  b" },
        { "[]--b", "[]  b", "[]  b" } },
      { "the shield learns the shape of the room.",
        "guard: stand still and mean it.",
        "the wall borrows your patience." },
      5, 3 },

    { ACTION_FLEE, "flee",
      { { "b  @", "b  @", "b  @" },
        { " b @", "b  @", " b @" },
        { "  b@", " b @", "  b@" } },
      { "fear changes direction first.",
        "flee: every frame is one step farther away.",
        "the exit sign learns to buzz." },
      4, 3 },

    { ACTION_TORCH, "torch",
      { { "t  b", "t* b", "t  b" },
        { "t* b", "t**b", "t* b" },
        { "t***", "t**b", "t* b" } },
      { "the flame says the shortest sentence.",
        "torch: one star becomes a warning sign.",
        "light is the wall that moves." },
      4, 3 },

    { ACTION_BEE_ENCOUNTER, "bee encounter",
      { { " \\/         ", "(b)        @", "            " },
        { "     \\/     ", "    (b)    @", "   ~        " },
        { "        \\/  ", "       (b) @", "      ~     " } },
      { "A bee flutters into view.",
        "A bee moves closer.",
        "A bee hovers nearby." },
      12, 3 },

    { ACTION_BEE_TALK, "bee talk",
      { { " \\/  .----. ", "(b) <  .. | ", "     '----' " },
        { " \\/  .----. ", "(b) < bzz | ", "     '----' " },
        { " \\/  .----. ", "(b) < ... | ", "     '----' " } },
      { "The bee starts with a buzz.",
        "The bee hums a reply.",
        "The bee has something to say." },
      12, 3 },

    { ACTION_GOBLIN_ENCOUNTER, "goblin encounter",
      { { " ^          ", "<g>        @", "/ \\       /|" },
        { "    ^       ", "   <g>  .  @", "   /-\\    /|" },
        { "       ^!   ", "      <g>  @", "    ~ / \\ /|" } },
      { "A goblin steps into view.",
        "The goblin turns toward you.",
        "The goblin raises its guard." },
      12, 3 },

    { ACTION_GOBLIN_TALK, "goblin talk",
      { { " ^  .--.    ", "<g> <..|   @", "/ \\ '--'  /|" },
        { " ^  .--.    ", "<g> <!!|   @", "/-\\ '--'  /|" },
        { " ^  .--.    ", "<g> <~.|   @", "\\ / '--'  /|" } },
      { "The goblin mutters.",
        "The goblin speaks up.",
        "The goblin pauses for an answer." },
      12, 3 },

    { ACTION_CHARM, "charm",
      { { "    .       ", "@  <3      b", "            " },
        { "   .   .    ", "@ ----<3   b", "     .      " },
        { "      * *   ", "@       <3 b", "       * *  " } },
      { "A small heart glimmers.",
        "The heart drifts closer.",
        "The charm settles in a soft glow." },
      12, 3 },

    { ACTION_SPELL, "spell",
      { { " ^          ", "@*         b", " .          " },
        { "    ~*~     ", "@---o      b", "    .       " },
        { "         \\|/", "@       -o-b", "         /|\\" } },
      { "A spark gathers.",
        "The spark crosses the gap.",
        "The rune flashes." },
      12, 3 },

    { ACTION_MOVE, "move",
      { { "           -->           ",
          "  @       (b)            ",
          " / \\   .  .  .  .  .     " },
        { "               -->       ",
          " .    @       (b)        ",
          "  .  /|  .  .  .  .      " },
        { "                    -->  ",
          " .  .    @          (b)  ",
          "   .    / \\  .  .  .     " } },
      { "Follow the arrow.",
        "Walk along the trail.",
        "Your companion makes room." },
      25, 3 },

    { ACTION_NEGOTIATE, "negotiate",
      { { "    .---.                ",
          " @ <  ? |            (b) ",
          "/ \\ '---'                " },
        { "               .---.     ",
          " @             | ?  >(b) ",
          "/ \\            '---'     " },
        { "    .---.      .---.     ",
          " @ < ...|      |... >(b) ",
          "/ \\ '---'      '---'     " } },
      { "Ask a question.",
        "Listen to the answer.",
        "Talk it over." },
      25, 3 },

    { ACTION_PEACE, "peace",
      { { "          |>             ",
          " @        |          (b) ",
          "/ \\      _|_             " },
        { "          |--.           ",
          "    @     |__|    (b)    ",
          "   / \\   _|_             " },
        { "        . |----. .       ",
          "      @   |____| (b)     ",
          "     / \\ _|_             " } },
      { "Raise the white flag.",
        "Meet by the flag.",
        "Call a truce." },
      25, 3 },

    { ACTION_ATTACK, "attack",
      { { "    !            ?       ",
          "   @            (b)      ",
          "  / \\          .   .     " },
        { "       .--->       !     ",
          "     @  ---->    (b)     ",
          "    /|  .--->            " },
        { "             \\|/      !  ",
          "        @  -- *     (b)  ",
          "       / \\   /|\\         " } },
      { "Get ready.",
        "The player lunges.",
        "The other character jumps back." },
      25, 3 },

    { ACTION_LUMA, "luna",
      { { "          .              ",
          "  @   *             (b)  ",
          " / \\      .              " },
        { "          \\|/   .        ",
          "  @   . --*--       (b)  ",
          " / \\      /|\\            " },
        { "    .   \\   |   /   .    ",
          "  @   --  LUNA!  -- (b)  ",
          " / \\ .  /   |   \\   .    " } },
      { "A spark appears.",
        "The light spreads.",
        "Luna lights the path." },
      25, 3 },

    { ACTION_DROP, "health drop",
      { { "                 [+++]   ",
          "   @               .     ",
          "  / \\             ...    " },
        { "            .            ",
          "   @     [+++]  .        ",
          "  / \\               .    " },
        { "  + + +                  ",
          "   @ [+++]               ",
          "  / \\                    " } },
      { "A health bar falls.",
        "The player picks up the bar.",
        "The bar restores up to 15 health." },
      25, 3 }
};

// This gives us the list of actions and tells us how many there are if we ask.
const Action3D *actionDictionary(int *count) {
    if (count != NULL) {
        *count = ACTION_COUNT;
    }
    return actionClips;
}

// This finds an action by number and returns NULL if the number is out of range.
const Action3D *actionById(int id) {
    if (id < 0 || id >= ACTION_COUNT) {
        return NULL;
    }
    return &actionClips[id];
}

// This works out how many points to give an action on this turn.
// The seed gives us the starting score and the input for all three steps.
int actionLiquidScore(const Action3D *a, unsigned seed, unsigned turn) {
    if (a == NULL || a->id < 0 || a->id >= ACTION_COUNT) {
        return -1;
    }

    int state = (int)(seed % 997u);  // The starting score from 0 to 996
    int shift = (a->id * 3) % 23;    // Where the ten bits start
    int input = (int)(((uint32_t)seed >> shift) & 1023u);  // The ten bits for this action
    unsigned bias = (turn % 17u + (unsigned)a->id * 7u) % 17u;  // The turn bonus

    // Mix 70% of the old score with 30% of the input, then round down.
    for (int step = 0; step < 3; step++) {
        state = (state * 7 + input * 3) / 10;
    }
    return state + (int)bias;
}

// This picks the action with the highest score from slash up to the last choice.
// If there is no text to score, it returns -1.
static int chooseThrough(const char *text, unsigned turn, int last) {
    if (text == NULL) {
        return -1;
    }

    unsigned seed = hashWord(text) + turn * 17u;  // The same seed for each action
    int bestId = ACTION_SLASH;                    // The best action so far
    int bestScore = -1;                           // Any real score beats -1

    // Only change the winner for a higher score so the first action wins a tie.
    for (int id = ACTION_SLASH; id <= last; id++) {
        int score = actionLiquidScore(&actionClips[id], seed, turn);  // This action's score
        if (score > bestScore) {
            bestScore = score;
            bestId = id;
        }
    }
    return bestId;
}

// This uses the text and turn to pick one of the eight actions on the map.
int actionChoose(const char *seedText, unsigned turn) {
    return chooseThrough(seedText, turn, ACTION_TORCH);
}

// This compares the scores for slash and stab and picks one for the fight.
int actionChooseCombat(const char *seedText, unsigned turn) {
    return chooseThrough(seedText, turn, ACTION_STAB);
}

// This uses the same word for the picture and the reply on every turn.
int actionForSentence(const char *sentence, unsigned turn) {
    ChatKind speaker;  // The character named in the message
    const ChatWord *word = chatFindWord(sentence, &speaker);  // The action in the message
    (void)turn;
    return chatAction(word, speaker);
}

// This picks a caption for the action or gives a message if the action is missing.
const char *actionReply(int id, unsigned turn) {
    const Action3D *action = actionById(id);  // The action we looked up
    if (action == NULL) {
        return "Unknown action.";
    }
    unsigned choice = (turn % 3u + (unsigned)id * 5u) % 3u;  // Which caption to use
    return action->replies[choice];
}

enum {
    FRAME_BORDER_LINES = 3,    // The blank line, title and bottom edge
    DIALOGUE_BITMAP_ROWS = 5,  // Rows in the picture under the message
    FRAME_DELAY_MS = 180       // How long each frame stays on screen in milliseconds
};

// This checks if the picture fits and moves back up to draw the next frame.
// A return value of 0 means we need to print the frames one after another.
static int positionFrame(long long height, int redraw) {
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);    // Where the game reads input
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);  // Where the game prints the pictures
    DWORD inputMode;                         // The input settings Windows gives us
    CONSOLE_SCREEN_BUFFER_INFO screen;       // The window size and cursor position

    // Only move the cursor if we have a console with room for the whole picture.
    if (!GetConsoleMode(input, &inputMode) || !GetConsoleScreenBufferInfo(output, &screen)) {
        return 0;
    }
    int columns = screen.srWindow.Right - screen.srWindow.Left + 1;  // Columns we can see
    int rows = screen.srWindow.Bottom - screen.srWindow.Top + 1;     // Rows we can see
    if (columns <= PANEL_WIDTH || rows <= height) {
        return 0;
    }
    if (!redraw) {
        return 1;
    }
    if (screen.dwCursorPosition.Y < height) {
        return 0;
    }

    // Start at the left edge of the first row of the old picture.
    COORD start = {0, (SHORT)(screen.dwCursorPosition.Y - height)};
    return SetConsoleCursorPosition(output, start) != 0;
}

// This draws one frame with any message, health bar and items for the scene.
static void renderFrame(const Action3D *action, int frame, const ActionScene *scene,
                        const char *dialogue, int chat) {
    char title[PANEL_WIDTH];  // The frame number and action name
    char line[PANEL_WIDTH];   // One row of the picture with space on the left
    int margin = chat ? (PANEL_WIDTH - 4 - action->width) / 2 : 7;  // Centre the chat picture
    // A goblin can talk about a bee, so keep the bee in its own pictures.
    int bee = action->id == ACTION_STING || action->id == ACTION_BEE_ENCOUNTER ||
              action->id == ACTION_BEE_TALK;

    snprintf(title, sizeof title, "FRAME %d/3 - %s", frame + 1, action->name);
    panelTop(title);

    // Change a copy of the row so the next fight can still show a bee.
    for (int row = 0; row < action->height; row++) {
        snprintf(line, sizeof line, "%*s%s", margin, "", action->frames[frame][row]);
        if (scene->opponent != '\0' && !bee) {
            // Look for the bee's letter before drawing the other opponent.
            for (char *pixel = line; *pixel != '\0'; pixel++) {
                if (*pixel == 'b') {
                    *pixel = scene->opponent;
                }
            }
        }
        panelLine(line);
    }
    if (!chat && dialogue[0] != '\0') {
        char bitmap[DIALOGUE_BITMAP_ROWS][12];  // Eleven marks and an ending zero on each row
        panelLine(dialogue);
        wordBitmapFrame(scene->line, frame, bitmap);

        // Leave the same space on the left as in the action picture.
        for (int row = 0; row < DIALOGUE_BITMAP_ROWS; row++) {
            snprintf(line, sizeof line, "       %.11s", bitmap[row]);
            panelLine(line);
        }
    }
    // Let the hit land on the last picture before changing either bar.
    if (scene->health != NULL) {
        panelLine(frame < 2 && scene->beforeHealth ? scene->beforeHealth : scene->health);
    }
    if (scene->target != NULL) {
        panelLine(frame < 2 && scene->beforeTarget ? scene->beforeTarget : scene->target);
    }
    if (scene->items != NULL) {
        panelLine(scene->items);
    }
    panelBot();
}

// This shows the action and its caption for the current turn.
// If the console has room, each moving frame can replace the one before it.
static void renderAction(int id, unsigned turn, const ActionScene *scene, int animate) {
    const Action3D *action = actionById(id);  // The pictures for this action
    const ActionScene empty = {0};            // A scene with no extra text or opponent
    char title[PANEL_WIDTH];                  // The name above the caption
    char dialogue[96] = "";                   // The speaker's name and words
    long long height;                         // Room for all the rows, even when text wraps
    int chat = 0;                             // Show a chat reply in place of the usual caption

    if (action == NULL) {
        panelTop("ACTION ANIMATION");
        panelLine("Unknown action.");
        panelBot();
        return;
    }
    if (scene == NULL) {
        scene = &empty;
    }

    height = action->height + FRAME_BORDER_LINES;
    if (scene->speaker != NULL && scene->line != NULL) {
        snprintf(dialogue, sizeof dialogue, "%s: %s", scene->speaker, scene->line);
        chat = strcmp(scene->speaker, "bee") == 0 || strcmp(scene->speaker, "goblin") == 0 ||
               strcmp(scene->speaker, "bot") == 0;
        if (!chat) {
            height += panelLineCount(dialogue) + DIALOGUE_BITMAP_ROWS;
            panelTop("CONVERSATION VIDEO");
            panelBot();
        }
    }
    height += panelLineCount(scene->health);
    height += panelLineCount(scene->target);
    height += panelLineCount(scene->items);

    // Keep the reply in view while the three pictures change below it.
    snprintf(title, sizeof title, "%s - %s", chat ? "AGENTIC CHAT VIDEO" : "ACTION ANIMATION",
             action->name);
    panelTop(title);
    panelLine(chat ? dialogue : actionReply(id, turn));
    panelBot();

    // Check again before each frame in case the player resized the window.
    for (int frame = 0; frame < 3; frame++) {
        if (animate) {
            animate = positionFrame(height, frame != 0);
        }
        renderFrame(action, frame, scene, dialogue, chat);
        if (animate) {
            if (fflush(stdout) == EOF) {
                return;
            }
            Sleep(FRAME_DELAY_MS);
        }
    }
}

// This prints all three pictures in order without pausing between them.
void actionShow(int id, unsigned turn) {
    renderAction(id, turn, NULL, 0);
}

// This plays the action with the words and details for the current scene.
void actionPlayScene(int id, unsigned turn, const ActionScene *scene) {
    renderAction(id, turn, scene, 1);
}

// This shows the same action and reply in a live chat and in a replay.
void actionChatReplay(int id, const char *speaker, const char *reply) {
    if (speaker == NULL || *speaker == '\0' || reply == NULL || *reply == '\0') {
        return;
    }

    // A tip from the guide has no character in the picture.
    if (strcmp(speaker, "bot") == 0) {
        panelTop("CHAT GUIDE");
        panelLine(reply);
        panelBot();
        return;
    }

    // Keep the bee in the picture unless the goblin is speaking.
    const ActionScene scene = {
        .speaker = speaker, .line = reply, .opponent = strcmp(speaker, "goblin") == 0 ? 'g' : '\0'
    };
    renderAction(id, 0, &scene, 1);
}

