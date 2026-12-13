// This chooses the Windows console code or the POSIX terminal code.
#if defined(_WIN32) && !defined(__CYGWIN__) && !defined(__MSYS__)
#define ACTION_WIN_CONSOLE 1
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#include <windows.h>
#include <io.h>
#include <stddef.h>
#include <wchar.h>
#else
#define ACTION_WIN_CONSOLE 0
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <errno.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>
#endif

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "actionAnimation.h"
#include "gen.h"
#include "dreamSprite.h"

// This table stores three ASCII frames and three possible captions for each action.
static const Action3D actions[ACTION_COUNT] = {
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
        { "@--*", "@--b", "@--b" } },
      { "a straight line finds the gap.",
        "stab: the shortest path between two points.",
        "thrust, freeze, return." },
      4, 3 },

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
      4, 3 },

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
      12, 3 }
};

// This returns the action table and writes its number of entries if requested.
const Action3D *actionDictionary(int *count) {
    if (count != NULL) *count = ACTION_COUNT;
    return actions;
}

// This checks an action number and returns its table entry.
const Action3D *actionById(int id) {
    if (id < 0 || id >= ACTION_COUNT) return NULL;
    return &actions[id];
}

// This gives an action a repeatable score using the seed, action number, and turn.
int actionLiquidScore(const Action3D *a, unsigned seed, unsigned turn) {
    int state, input, step;
    if (a == NULL || a->id < 0 || a->id >= ACTION_COUNT) return -1;
    // This sets the starting score and uses the action number to choose bits from the seed.
    state = (int)(seed % 997u);
    input = (int)(((uint64_t)(uint32_t)seed >> (a->id * 3)) & 1023u);
    // This mixes 70 percent of the current score with 30 percent of the input three times.
    for (step = 0; step < 3; step++)
        state = (state * 7 + input * 3) / 10;
    // This adds a small amount based on the turn and action number.
    return state + (int)((turn % 17u + (unsigned)a->id * 7u) % 17u);
}

// This scores the eight pictures from slash through torch and picks the best one.
int actionChoose(const char *seedText, unsigned turn) {
    unsigned seed = hashWord(seedText) + turn * 17u;
    int bestId = ACTION_SLASH, bestScore = -1, i, sc;
    for (i = ACTION_SLASH; i <= ACTION_TORCH; i++) {
        sc = actionLiquidScore(&actions[i], seed, turn);
        // This keeps the first action if two scores tie.
        if (sc > bestScore) { bestScore = sc; bestId = i; }
    }
    return bestId;
}

// This compares the slash and stab pictures and picks the one with the higher score.
int actionChooseCombat(const char *seedText, unsigned turn) {
    unsigned seed = hashWord(seedText) + turn * 17u;
    int bestId = ACTION_SLASH, bestScore = -1, i, sc;
    for (i = ACTION_SLASH; i <= ACTION_STAB; i++) {
        sc = actionLiquidScore(&actions[i], seed, turn);
        if (sc > bestScore) { bestScore = sc; bestId = i; }
    }
    return bestId;
}

// This looks for action keywords in a chat line and chooses a picture.
int actionForSentence(const char *sentence, unsigned turn) {
    char lower[64];
    size_t i;
    if (sentence == NULL) return -1;
    // This makes a short lowercase copy so capital letters work the same way.
    for (i = 0; i + 1 < sizeof lower && sentence[i] != '\0'; i++)
        lower[i] = (char)tolower((unsigned char)sentence[i]);
    lower[i] = '\0';

    // This uses the first keyword check that matches.
    if (strstr(lower, "slash") != NULL) return ACTION_SLASH;
    if (strstr(lower, "stab") != NULL || strstr(lower, "thrust") != NULL)
        return ACTION_STAB;
    if (strstr(lower, "sting") != NULL || strstr(lower, "bee") != NULL)
        return ACTION_STING;
    if (strstr(lower, "bite") != NULL || strstr(lower, "goblin") != NULL)
        return ACTION_BITE;
    if (strstr(lower, "heal") != NULL || strstr(lower, "chest") != NULL)
        return ACTION_HEAL;
    if (strstr(lower, "guard") != NULL || strstr(lower, "block") != NULL)
        return ACTION_GUARD;
    if (strstr(lower, "flee") != NULL || strstr(lower, "run") != NULL)
        return ACTION_FLEE;
    if (strstr(lower, "torch") != NULL || strstr(lower, "fire") != NULL)
        return ACTION_TORCH;
    // This picks slash or stab for a general fight keyword.
    if (strstr(lower, "attack") != NULL || strstr(lower, "fight") != NULL)
        return actionChooseCombat(sentence, turn);
    // This lets the caller choose a fallback picture when no keyword matches.
    return -1;
}

// This uses the action number and turn to choose one of the three stored captions.
const char *actionReply(int id, unsigned turn) {
    const Action3D *a = actionById(id);
    unsigned pick;
    if (a == NULL) return "the action dictionary is empty.";
    pick = (turn % 3u + (unsigned)a->id * 5u) % 3u;
    return a->replies[pick];
}

// This sets the panel sizes and the time between animation frames.
enum {
    ACTION_PANEL_WIDTH = 46,
    FRAME_BORDER_LINES = 4,
    DIALOGUE_BITMAP_ROWS = 5,
    DIALOGUE_BITMAP_COLUMNS = 12,
    FRAME_DELAY_MS = 180
};

// This supplies an empty scene for clips that only need the action picture.
static const ActionScene emptyScene = {0};

// This lists the ways the program can display the frames in the terminal.
typedef enum {
    PLAYBACK_SEQUENTIAL,
    PLAYBACK_IN_PLACE,
    PLAYBACK_ALTERNATE_SCREEN
} PlaybackMode;

// This stores the playback choice and any Windows console settings to restore.
typedef struct {
    PlaybackMode mode;
#if ACTION_WIN_CONSOLE
    HANDLE output;
    DWORD oldMode;
    int restoreMode;
#endif
} PlaybackTerminal;

// This checks that both the speaker and the spoken line are available.
static int sceneHasDialogue(const ActionScene *scene) {
    return scene->speaker != NULL && scene->line != NULL;
}

// This counts the terminal rows a frame needs, including the optional dialogue and status.
static int frameLineCount(const Action3D *action, const ActionScene *scene) {
    return action->height + FRAME_BORDER_LINES + (scene->health != NULL) +
           (scene->items != NULL) + (sceneHasDialogue(scene) ? 1 + DIALOGUE_BITMAP_ROWS : 0);
}

// This checks whether the terminal has room for a full frame.
static int screenFits(int columns, int rows, int frameLines) {
    return columns > ACTION_PANEL_WIDTH && rows > frameLines;
}

// This checks the TERM setting before trying to use terminal controls.
static int hasTerminalType(void) {
    const char *term = getenv("TERM");
    return term != NULL && term[0] != '\0' && strcmp(term, "dumb") != 0 &&
           strcmp(term, "unknown") != 0 && strcmp(term, "vt52") != 0;
}

#if ACTION_WIN_CONSOLE
// This finds the shared name of an MSYS2 or Cygwin terminal pipe.
static int terminalPipeName(HANDLE pipe, const wchar_t *direction, wchar_t name[256]) {
    union {
        FILE_NAME_INFO info;
        unsigned char bytes[1024];
    } fileName;
    size_t length;
    wchar_t *pty, *suffix;

    // This reads the name only if the handle belongs to a pipe.
    if (GetFileType(pipe) != FILE_TYPE_PIPE ||
        !GetFileInformationByHandleEx(pipe, FileNameInfo, &fileName, sizeof fileName))
        return 0;
    length = fileName.info.FileNameLength;
    if (length >= 256 * sizeof *name || length % sizeof *name != 0)
        return 0;
    memcpy(name, fileName.bytes + offsetof(FILE_NAME_INFO, FileName), length);
    name[length / sizeof *name] = L'\0';

    if (wcsncmp(name, L"\\msys-", 6) != 0 && wcsncmp(name, L"\\cygwin-", 8) != 0)
        return 0;
    pty = wcsstr(name, L"-pty");
    if (pty == NULL)
        return 0;
    // This checks the pipe direction and removes it so the two pipe names can match.
    suffix = wcschr(pty + 4, L'-');
    if (suffix == NULL || wcscmp(suffix, direction) != 0)
        return 0;
    *suffix = L'\0';
    return 1;
}

// This reads a positive terminal size from an environment variable.
static int terminalDimension(const char *name) {
    const char *text = getenv(name);
    char *end;
    long value;
    if (text == NULL || text[0] == '\0')
        return 0;
    value = strtol(text, &end, 10);
    return *end == '\0' && value > 0 && value <= 32767 ? (int)value : 0;
}
#endif

// This chooses a way to show the frames based on the current terminal.
static PlaybackTerminal preparePlayback(int frameLines) {
    // This starts with the option that prints the frames one after another.
    PlaybackTerminal terminal = {0};
#if ACTION_WIN_CONSOLE
    int inputFile = _fileno(stdin);
    int outputFile = _fileno(stdout);
    HANDLE input, output;
    DWORD inputMode, outputMode;
    if (inputFile < 0 || outputFile < 0 ||
        (getenv("TERM") != NULL && !hasTerminalType()))
        return terminal;
    input = (HANDLE)_get_osfhandle(inputFile);
    output = (HANDLE)_get_osfhandle(outputFile);

    // This prepares a Windows console for drawing each frame in the same place.
    if (GetConsoleMode(output, &outputMode)) {
        CONSOLE_SCREEN_BUFFER_INFO screen;
        DWORD desired = outputMode | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING;
        if (GetConsoleMode(input, &inputMode) && GetConsoleScreenBufferInfo(output, &screen) &&
            screenFits(screen.srWindow.Right - screen.srWindow.Left + 1,
                       screen.srWindow.Bottom - screen.srWindow.Top + 1, frameLines) &&
            (desired == outputMode || SetConsoleMode(output, desired))) {
            terminal.output = output;
            terminal.oldMode = outputMode;
            terminal.restoreMode = desired != outputMode;
            terminal.mode = PLAYBACK_IN_PLACE;
        }
    // This checks for input and output pipes from the same terminal.
    } else if (hasTerminalType()) {
        int columns = terminalDimension("COLUMNS");
        int rows = terminalDimension("LINES");
        wchar_t inputName[256], outputName[256];
        if ((columns == 0 || columns > ACTION_PANEL_WIDTH) &&
            (rows == 0 || rows > frameLines) &&
            terminalPipeName(input, L"-from-master", inputName) &&
            terminalPipeName(output, L"-to-master", outputName) &&
            wcscmp(inputName, outputName) == 0) {
            // This uses a separate screen when the pipe terminal has no known size.
            terminal.mode = columns > 0 && rows > 0
                            ? PLAYBACK_IN_PLACE : PLAYBACK_ALTERNATE_SCREEN;
        }
    }
#else
    int input = fileno(stdin);
    int output = fileno(stdout);
    struct winsize screen;
    // This uses in-place playback when both streams are terminals and the frame fits.
    if (isatty(input) && isatty(output) && hasTerminalType() &&
        ioctl(output, TIOCGWINSZ, &screen) == 0 &&
        screenFits(screen.ws_col, screen.ws_row, frameLines))
        terminal.mode = PLAYBACK_IN_PLACE;
#endif
    return terminal;
}

// This pauses for 180 milliseconds so the current picture stays visible.
static void pauseFrame(void) {
#if ACTION_WIN_CONSOLE
    Sleep(FRAME_DELAY_MS);
#else
    struct timespec delay = {0, FRAME_DELAY_MS * 1000000L};
    // This finishes the remaining wait if a signal interrupts it.
    while (nanosleep(&delay, &delay) == -1 && errno == EINTR) {
    }
#endif
}

// This moves the cursor back up so the next picture can replace the previous one.
static int rewindFrame(const PlaybackTerminal *terminal, int frameLines) {
#if ACTION_WIN_CONSOLE
    if (terminal->output != NULL) {
        CONSOLE_SCREEN_BUFFER_INFO screen;
        COORD position;
        if (!GetConsoleScreenBufferInfo(terminal->output, &screen) ||
            !screenFits(screen.srWindow.Right - screen.srWindow.Left + 1,
                        screen.srWindow.Bottom - screen.srWindow.Top + 1, frameLines) ||
            screen.dwCursorPosition.Y < frameLines)
            return 0;
        position.X = 0;
        position.Y = (SHORT)(screen.dwCursorPosition.Y - frameLines);
        return SetConsoleCursorPosition(terminal->output, position) != 0;
    }
#else
    struct winsize screen;
    (void)terminal;
    if (ioctl(fileno(stdout), TIOCGWINSZ, &screen) != 0 ||
        !screenFits(screen.ws_col, screen.ws_row, frameLines))
        return 0;
#endif
    return printf("\033[%dA\r", frameLines) >= 0;
}

// This prints the clip title and its caption before the numbered frames.
static void renderActionHeader(const Action3D *a, unsigned turn, const ActionScene *scene) {
    char title[46];
    if (a == NULL) {
        panelTop("ACTION ANIMATION");
        panelLine("no such action template.");
        panelBot();
        return;
    }
    // This adds a conversation heading when the clip includes a spoken line.
    if (sceneHasDialogue(scene)) {
        panelTop("CONVERSATION VIDEO");
        panelBot();
    }
    snprintf(title, sizeof title, "ACTION ANIMATION - %s", a->name);
    panelTop(title);
    panelLine(actionReply(a->id, turn));
    panelLine("deterministic liquid-inspired template");
    panelBot();
}

// This prints the speaker's words and draws their bitmap for the current frame.
static void renderFrameDialogue(const ActionScene *scene, int frame) {
    char bitmap[DIALOGUE_BITMAP_ROWS][DIALOGUE_BITMAP_COLUMNS];
    char text[96];
    int row;
    snprintf(text, sizeof text, "%s: %s", scene->speaker, scene->line);
    panelLine(text);
    wordBitmapFrame(scene->line, frame, bitmap);
    for (row = 0; row < DIALOGUE_BITMAP_ROWS; row++) {
        snprintf(text, sizeof text, "       %.11s", bitmap[row]);
        panelLine(text);
    }
}

// This draws one complete frame with its picture, dialogue, and status.
static void renderActionFrame(const Action3D *a, int frame, const ActionScene *scene) {
    char title[46], buf[96];
    int row;
    snprintf(title, sizeof title, "FRAME %d/3 - %s", frame + 1, a->name);
    panelTop(title);
    for (row = 0; row < a->height; row++) {
        char *pixel;
        snprintf(buf, sizeof buf, "       %s", a->frames[frame][row]);
        // This lets the action art show a different opponent in place of the bee symbol.
        if (scene->opponent != '\0')
            for (pixel = buf; *pixel != '\0'; pixel++)
                if (*pixel == 'b')
                    *pixel = scene->opponent;
        panelLine(buf);
    }
    if (sceneHasDialogue(scene))
        renderFrameDialogue(scene, frame);
    if (scene->health != NULL)
        panelLine(scene->health);
    if (scene->items != NULL)
        panelLine(scene->items);
    panelLine("frame = time step; pixels = action");
    panelBot();
}

// This draws the three frames using the playback option chosen for the terminal.
static void renderAction(const Action3D *a, unsigned turn, PlaybackTerminal terminal,
                         const ActionScene *scene) {
    int f, frameLines;
    renderActionHeader(a, turn, scene);
    if (a == NULL)
        return;

    frameLines = frameLineCount(a, scene);
    for (f = 0; f < 3; f++) {
        // This waits before clearing the screen or moving back to the previous frame.
        if (terminal.mode != PLAYBACK_SEQUENTIAL && f > 0) {
            pauseFrame();
            if (terminal.mode == PLAYBACK_ALTERNATE_SCREEN) {
                fputs("\033[H\033[2J", stdout);
                renderActionHeader(a, turn, scene);
            } else if (!rewindFrame(&terminal, frameLines)) {
                // This prints the rest in order if the cursor cannot move back.
                terminal.mode = PLAYBACK_SEQUENTIAL;
            }
        }
        renderActionFrame(a, f, scene);
        if (terminal.mode != PLAYBACK_SEQUENTIAL && fflush(stdout) == EOF)
            return;
    }
    if (terminal.mode != PLAYBACK_SEQUENTIAL)
        pauseFrame();
}

// This prints the three frames of a plain action one after another.
void actionShow(int id, unsigned turn) {
    const PlaybackTerminal terminal = {0};
    renderAction(actionById(id), turn, terminal, &emptyScene);
}

// This prints a strike picture with a goblin as the opponent.
void actionShowGoblinStrike(int id, unsigned turn) {
    const PlaybackTerminal terminal = {0};
    const ActionScene scene = {.opponent = id == ACTION_SLASH || id == ACTION_STAB ? 'g' : '\0'};
    renderAction(actionById(id), turn, terminal, &scene);
}

// This plays an action with the health and item information supplied by the caller.
void actionPlay(int id, unsigned turn, const char *health, const char *items) {
    const ActionScene scene = {.health = health, .items = items};
    actionPlayScene(id, turn, &scene);
}

// This plays an action with the dialogue and status information in the scene.
void actionPlayScene(int id, unsigned turn, const ActionScene *scene) {
    const Action3D *action = actionById(id);
    PlaybackTerminal terminal = {0};
    if (scene == NULL)
        scene = &emptyScene;
    if (action != NULL)
        terminal = preparePlayback(frameLineCount(action, scene));
    // This opens a separate terminal screen when the selected playback mode needs it.
    if (terminal.mode == PLAYBACK_ALTERNATE_SCREEN) {
        fflush(stdout);
        fputs("\033[?1049h\033[H\033[2J", stdout);
    }
    renderAction(action, turn, terminal, scene);
    // This restores the main screen and leaves the final frame visible there.
    if (terminal.mode == PLAYBACK_ALTERNATE_SCREEN) {
        fputs("\033[?1049l", stdout);
        renderActionHeader(action, turn, scene);
        renderActionFrame(action, 2, scene);
        fflush(stdout);
    }
#if ACTION_WIN_CONSOLE
    // This restores the Windows console mode if playback changed it.
    if (terminal.restoreMode)
        SetConsoleMode(terminal.output, terminal.oldMode);
#endif
}
