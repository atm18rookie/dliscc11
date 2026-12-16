#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00  // The Windows version these file and console functions need
#endif

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>

#include "canvasCode.h"
#include "gen.h"
#include "swarm.h"
#include "objectGame.h"
#include "dreamSprite.h"
#include "saveGame.h"
// The actions and scenes share one header.
#include "actionAnimation.h"

#ifdef BITSCENE_TEST  // This builds the test program instead of the game.

static int failures = 0;  // How many checks failed
static int checks = 0;  // How many checks have run

// This prints whether the check passed and counts any failures.
static void check(const char *name, int ok) {
    checks++;
    printf("%-58s %s\n", name, ok ? "PASS" : "FAIL");
    if (!ok) failures++;
}

// This opens a file for a test and returns NULL if it cannot open it.
static FILE *openFixture(const char *name, const char *mode) {
    FILE *file = NULL;  // The file the test will use
    if (fopen_s(&file, name, mode) != 0) return NULL;
    return file;
}

// This checks that both strings are there and have the same text.
static int sameText(const char *actual, const char *expected) {
    return actual && expected && strcmp(actual, expected) == 0;
}

// This checks whether the reply contains the words we expect.
static int containsText(const char *text, const char *part) {
    return text != NULL && strstr(text, part) != NULL;
}

// This checks that Windows says the file is missing.
static int missingFile(const wchar_t *path) {
    return GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES &&
           GetLastError() == ERROR_FILE_NOT_FOUND;
}

// This checks where the player can move and how much health they can gain or lose.
static void testPlayer(void) {
    Player player;  // The player starts beside a pillar
    int health = 30;  // The health we change during the test

    playerInit(&player, 12, 3, 70);
    check("new player has position, health and no torch",
          player.x == 12 && player.y == 3 && player.health == 70 &&
          player.torch == 0 && player.symbol == '@');
    playerMove(&player, 1, 0);
    check("cannot move into a pillar", player.x == 12 && player.y == 3);
    playerMove(&player, 2, 0);
    check("cannot jump over a pillar", player.x == 12 && player.y == 3);
    playerMove(&player, -1, 1);
    playerMove(&player, INT_MIN, INT_MAX);
    check("diagonal and extreme offsets refused", player.x == 12 && player.y == 3);
    playerMove(&player, 0, 1);
    check("valid cardinal step", player.x == 12 && player.y == 4);
    playerInit(&player, 1, 1, INT_MAX);
    playerMove(&player, -1, 0);
    check("outer wall blocks west and initial health is capped",
          player.x == 1 && player.y == 1 && player.health == 100);
    playerInit(&player, 1, 1, -1);
    check("negative starting health becomes zero", player.health == 0);

    damageHealth(&health, 10);
    check("ordinary damage reduces health", health == 20);
    healHealth(&health, 5);
    check("ordinary healing restores health", health == 25);
    healHealth(&health, INT_MAX);
    check("large heal saturates without overflow", health == 100);
    damageHealth(&health, -50);
    check("negative damage is ignored", health == 100);
    damageHealth(&health, INT_MAX);
    check("large damage saturates without overflow", health == 0);
    healHealth(&health, -50);
    check("negative healing is ignored", health == 0);
}

// This checks what stays on the map after we clear it and draw near the edges.
static void testCanvas(void) {
    char grid[ROWS][COLS];  // The map we draw on
    char expected[ROWS][COLS];  // How the map should look

    wipeCanvas(grid);
    memset(expected, ' ', sizeof expected);
    check("wipe fills every cell with a space", memcmp(grid, expected, sizeof grid) == 0);
    stampChar(grid, ROWS - 1, COLS - 1, '@');
    expected[ROWS - 1][COLS - 1] = '@';
    check("stamp reaches the last cell", memcmp(grid, expected, sizeof grid) == 0);
    stampChar(grid, -1, 0, 'X');
    stampChar(grid, 0, -1, 'X');
    stampChar(grid, ROWS, 0, 'X');
    stampChar(grid, 0, COLS, 'X');
    check("out-of-range stamps leave canvas unchanged", memcmp(grid, expected, sizeof grid) == 0);
    check("dark and bright shades", intensityToChar(0) == '@' && intensityToChar(255) == ' ');
    check("brightness saturates at both ends",
          intensityToChar(INT_MIN) == '@' && intensityToChar(INT_MAX) == ' ');
    check("floor pattern changes with the frame", floorChar(1, 1, 0) != floorChar(1, 1, 1));
    check("floor shading safely reduces large coordinates",
          floorChar(INT_MAX, INT_MIN, INT_MAX) == floorChar(INT_MAX % 10, INT_MIN % 10, INT_MAX % 10));
    printCanvas(grid);
}

// This checks the first step and the number of moves on short and blocked routes.
static void testRoutes(void) {
    int nextX = -9, nextY = -9;  // The next column and row, both starting outside the map

    check("map corners are walls", isWall(0, 0) && isWall(COLS - 1, ROWS - 1));
    check("pillars have open doorways", isWall(13, 3) && !isWall(13, 5) && !isWall(5, 5));
    check("route detours through the doorway",
          shortestPath(12, 3, 14, 3, &nextX, &nextY) == 6 && nextX == 12 && nextY == 4);
    check("same tile returns itself and zero distance",
          shortestPath(1, 1, 1, 1, &nextX, &nextY) == 0 && nextX == 1 && nextY == 1);
    check("adjacent goal is the next step",
          shortestPath(1, 1, 2, 1, &nextX, &nextY) == 1 && nextX == 2 && nextY == 1);
    check("wall endpoint leaves output unchanged",
          shortestPath(12, 3, 13, 3, &nextX, &nextY) == -1 && nextX == 2 && nextY == 1);
    check("out-of-bounds endpoints are rejected",
          shortestPath(INT_MIN, 1, 2, 1, NULL, NULL) == -1 &&
          shortestPath(1, 1, COLS, ROWS, NULL, NULL) == -1);
    check("torch is 34 moves from spawn", shortestPath(2, 2, 30, 8, NULL, NULL) == 34);
    check("either coordinate output may be omitted",
          shortestPath(1, 1, 2, 1, &nextX, NULL) == 1 && nextX == 2 &&
          shortestPath(1, 1, 1, 2, NULL, &nextY) == 1 && nextY == 2);

}

// This checks that a new game starts the same way and gives the same random numbers.
static void testGameStart(void) {
    GameState game;  // The game we start twice
    gameInit(&game);
    check("new world starts on open floor at full health",
          game.player.x == 2 && game.player.y == 2 && !isWall(2, 2) &&
          game.player.health == PLAYER_MAX_HEALTH && !game.player.torch &&
          !game.turn && !game.chat.count && !game.history.count && !game.scenario.available);
    check("starting objects, bee and star are initialized",
          game.objectCount == DICT_MAX && game.objects[2].alive &&
          game.swarm[0].x == 8 && game.swarm[0].y == 5 && game.swarm[0].alive &&
          game.swarm[0].health == NPC_MAX_HEALTH && game.stars[0].x == 8 &&
          game.stars[0].y == 1 && game.stars[0].frame == 0);
    check("initial seed and first three draws match fixed values",
          game.randomState == UINT32_C(1125563295) &&
          gameRandom(&game) == 31186 && gameRandom(&game) == 15786 &&
          gameRandom(&game) == 25730 && game.randomState == UINT32_C(3833762634));
    game.randomState = 0;
    check("zero seed advances instead of sticking at zero",
          gameRandom(&game) == 0 && game.randomState == 12345 && gameRandom(&game) == 21468);
    game.randomState = UINT32_MAX;
    check("maximum seed wraps in thirty-two bits",
          gameRandom(&game) == 15929 && game.randomState == UINT32_C(3191464396));
    game.turn = 12;
    game.player.torch = 1;
    addHistory(&game.history, "south");
    gameInit(&game);
    check("restart clears progress and repeats the first draw",
          !game.turn && !game.player.torch && !game.history.count &&
          gameRandom(&game) == 31186 && gameRandom(NULL) == 0);
}

// This works out how many steps each space is from the torch.
static void referenceDistances(int steps[ROWS][COLS]) {
    // We start with all the distances unknown. The torch itself is zero steps away.
    for (int y = 0; y < ROWS; y++) {
        // Start each space with a number bigger than any shortest route.
        for (int x = 0; x < COLS; x++) {
            steps[y][x] = ROWS * COLS;
        }
    }
    steps[8][30] = 0;
    int changed;  // 1 means we found a shorter route
    do {
        changed = 0;
        // Leave out the edge rows so we can check above and below each space.
        for (int y = 1; y < ROWS - 1; y++) {
            // Try one step up, down, left and right to find a shorter route.
            for (int x = 1; x < COLS - 1; x++) {
                if (isWall(x, y)) continue;
                int best = steps[y][x];  // The fewest steps found from this space
                if (steps[y - 1][x] + 1 < best) best = steps[y - 1][x] + 1;
                if (steps[y + 1][x] + 1 < best) best = steps[y + 1][x] + 1;
                if (steps[y][x - 1] + 1 < best) best = steps[y][x - 1] + 1;
                if (steps[y][x + 1] + 1 < best) best = steps[y][x + 1] + 1;
                if (best < steps[y][x]) {
                    steps[y][x] = best;
                    changed = 1;
                }
            }
        }
    } while (changed);
}

// This checks the game's route to the torch from every space on the map.
static void testTorchRoutes(void) {
    int steps[ROWS][COLS];  // How many steps each space should be from the torch
    int openTiles = 0;  // How many floor spaces we tried
    int distancesRight = 1;  // 1 means all the distances were right
    int stepsRight = 1;  // 1 means every first step was right
    int wallsRejected = 1;  // 1 means no route started in a wall
    referenceDistances(steps);

    // Include the walls at the top and bottom of the map.
    for (int y = 0; y < ROWS; y++) {
        // Start from each column in this row, even the walls.
        for (int x = 0; x < COLS; x++) {
            int nextX = -1;  // The next column, or -1 if there is no route
            int nextY = -1;  // The next row, or -1 if there is no route
            // The game should give the same number of moves we worked out earlier.
            int moves = shortestPath(x, y, 30, 8, &nextX, &nextY);
            if (isWall(x, y)) {
                if (moves != -1 || nextX != -1 || nextY != -1) wallsRejected = 0;
                continue;
            }
            openTiles++;
            if (moves != steps[y][x] || moves < 0 || moves >= ROWS * COLS)
                distancesRight = 0;
            if (x == 30 && y == 8) {
                if (nextX != x || nextY != y) stepsRight = 0;
            } else if (isWall(nextX, nextY) || abs(nextX - x) + abs(nextY - y) != 1 ||
                       steps[nextY][nextX] != steps[y][x] - 1) {
                stepsRight = 0;
            }
        }
    }
    check("all 364 floor tiles have the expected torch distance",
          openTiles == 364 && distancesRight);
    check("each first step takes one move off the route", stepsRight);
    check("all wall starts fail without changing the step", wallsRejected);
}

// This checks the numbers made from words and how the game finds whole words.
static void testWords(void) {
    check("text hashes match fixed values",
          hashWord("bee") == 97410u && hashWord("ant") == 96743u && hashWord(NULL) == 0);
    check("empty and distinct words hash as expected",
          hashWord("") == 0 && hashWord("bee") != hashWord("ant"));
    check("punctuation and mixed case around a word", hasWord("Hey, ToRcH!", "torch"));
    check("reject a larger word or digit suffix",
          !hasWord("this", "hi") && !hasWord("fire2", "fire") && !hasWord("2go", "go"));
    check("later whole word after a partial match", hasWord("firefly, fire!", "fire"));
    check("missing or empty search keys do not match",
          !hasWord(NULL, "key") && !hasWord("hello", NULL) && !hasWord("hello", ""));
}

// This checks that the game keeps the last ten commands in the right order.
static void testHistory(void) {
    CommandHistory history = {0};  // The player's recent commands
    char entry[HISTORY_ENTRY_SIZE + 1];  // Room to try a command one byte too long
    int correctOrder = 1;  // 1 means the commands are still in order

    check("empty history has no entry", historyAt(&history, 0) == NULL);
    printHistory(&history);

    // Add twelve commands so the last two take the place of the first two.
    for (int i = 0; i < 12; i++) {
        snprintf(entry, sizeof entry, "command %d", i);
        addHistory(&history, entry);
    }
    // The oldest command left should be number 2.
    for (size_t i = 0; i < HISTORY_CAPACITY; i++) {
        snprintf(entry, sizeof entry, "command %zu", i + 2);
        if (!sameText(historyAt(&history, i), entry)) correctOrder = 0;
    }
    check("history retains commands 2 through 11 in order",
          correctOrder && !historyAt(&history, 10) && !historyAt(&history, SIZE_MAX));
    addHistory(&history, "");
    addHistory(&history, NULL);
    addHistory(&history, "bad\033");
    memset(entry, 'n', sizeof entry - 1);
    entry[sizeof entry - 1] = '\0';
    addHistory(&history, entry);
    check("blank, unsafe and oversized entries ignored",
          sameText(historyAt(&history, 9), "command 11") &&
          sameText(historyAt(&history, 0), "command 2"));
    entry[HISTORY_ENTRY_SIZE - 1] = '\0';
    addHistory(&history, entry);
    check("maximum accepted command retained intact", sameText(historyAt(&history, 9), entry));
    printHistory(&history);
    addHistory(&history, historyAt(&history, 0));
    check("reusing oldest command with a full history is safe",
          sameText(historyAt(&history, 9), "command 3"));
}

// This checks which lines the game accepts and what it reads after a bad line.
static void testCommandInput(void) {
    // The last command has no new line after it.
    const char input[] = " \tW \r\n\n1234567\n12345678\na\0b\n\033d\n\177\n\233\na\rb\nq\nz";
    char line[8];  // Room for seven characters and the final zero
    FILE *file = openFixture("input.bin", "w+b");  // Binary mode keeps the exact bytes we put in

    if (file == NULL) {
        check("open temporary command stream", 0);
        return;
    }
    check("write input fixture", fwrite(input, 1, sizeof input - 1, file) == sizeof input - 1);
    rewind(file);
    check("null input arguments rejected",
          readInputLine(NULL, line, sizeof line) == INPUT_INVALID &&
          readInputLine(file, NULL, sizeof line) == INPUT_INVALID);
    check("zero-size destination rejected", readInputLine(file, line, 0) == INPUT_INVALID);
    check("trim spaces, tabs and CRLF",
          readInputLine(file, line, sizeof line) == INPUT_OK && sameText(line, "W"));
    check("blank line differs from EOF",
          readInputLine(file, line, sizeof line) == INPUT_OK && line[0] == '\0');
    check("exact fit accepted",
          readInputLine(file, line, sizeof line) == INPUT_OK && sameText(line, "1234567"));
    check("one byte too many rejected with no usable prefix",
          readInputLine(file, line, sizeof line) == INPUT_INVALID && line[0] == '\0');
    check("embedded NUL rejected", readInputLine(file, line, sizeof line) == INPUT_INVALID);
    check("terminal escape rejected", readInputLine(file, line, sizeof line) == INPUT_INVALID);
    check("DEL byte rejected", readInputLine(file, line, sizeof line) == INPUT_INVALID);
    check("extended control rejected", readInputLine(file, line, sizeof line) == INPUT_INVALID);
    check("embedded CR rejected", readInputLine(file, line, sizeof line) == INPUT_INVALID);
    check("next command remains readable",
          readInputLine(file, line, sizeof line) == INPUT_OK && sameText(line, "q"));
    check("last command needs no newline",
          readInputLine(file, line, sizeof line) == INPUT_OK && sameText(line, "z"));
    check("end of input reported", readInputLine(file, line, sizeof line) == INPUT_END);
    if (fclose(file) != 0 || !DeleteFileW(L"input.bin"))
        check("remove temporary command stream", 0);
}

// This checks where objects appear and what happens after the player uses them.
static void testObjects(void) {
    Dictionary3D dict[DICT_MAX];  // The objects on a new map
    int count = 0;  // How many objects the game added
    char grid[ROWS][COLS];  // The map showing the objects
    int allFound = 1;  // 1 means we found every object in its own space
    int moldsOnFloor = 1;  // 1 means all the action pictures fit on the floor

    initDictionary(dict, &count);
    check("dictionary fills all slots", count == DICT_MAX);
    if (count != DICT_MAX) return;

    // Look up each object at its starting position.
    for (int i = 0; i < count; i++) {
        const Dictionary3D *object = &dict[i];  // The object we expect to find
        if (lookupObject(dict, count, object->x, object->y) != object) allFound = 0;
        if (!sameText(object->relation, "action")) continue;
        if (!actionById(object->effect)) moldsOnFloor = 0;
        // An action picture can cover more than one row.
        for (int row = 0; row < object->height; row++) {
            // Check that none of the spaces in this row are walls.
            for (int col = 0; col < object->width; col++) {
                if (isWall(object->x + col, object->y + row)) moldsOnFloor = 0;
            }
        }
    }
    check("lookup finds every object at its origin", allFound);
    check("all action previews have templates and lie on floor", moldsOnFloor);
    check("bad dictionary pointers and sizes cannot yield objects",
          !lookupObject(NULL, count, 6, 3) && !lookupObject(dict, -1, 6, 3) &&
          !lookupObject(dict, DICT_MAX + 1, 6, 3));
    check("empty tile and pillar excluded",
          lookupObject(dict, count, 1, 1) == NULL && lookupObject(dict, count, 13, 9) == NULL);
    check("visible preview wins at overlapping tile", lookupObject(dict, count, 15, 4) == &dict[11]);
    dict[11].alive = 0;
    check("used preview reveals underlying preview", lookupObject(dict, count, 15, 4) == &dict[7]);
    wipeCanvas(grid);
    stampObject(grid, &dict[11]);
    check("used preview disappears", grid[3][15] == ' ');
    stampObject(grid, &dict[0]);
    check("chest occupies both corners",
          grid[3][6] == '#' && grid[4][7] == '#' && lookupObject(dict, count, 7, 4) == &dict[0]);
    dict[0].alive = 0;
    stampObject(grid, &dict[0]);
    check("opened chest stays visible and cannot heal twice",
          grid[3][6] == '(' && grid[3][7] == ')' && grid[4][6] == '(' && grid[4][7] == ')' &&
          lookupObject(dict, count, 6, 3) == NULL);
    stampObject(grid, &dict[2]);
    check("torch is a single pickup at (30,8)",
          grid[8][30] == 't' && lookupObject(dict, count, 30, 8) == &dict[2]);
    dict[2].alive = 0;
    wipeCanvas(grid);
    stampObject(grid, &dict[2]);
    check("torch marker remains after collection without retriggering",
          grid[8][30] == 't' && lookupObject(dict, count, 30, 8) == NULL);
    stampObject(grid, &dict[3]);
    check("goblin art respects pillar", grid[9][12] == 'g' && grid[9][13] == ' ');
}

// This checks when the player can talk to a goblin or fight it again.
static void testGoblins(void) {
    GameState game;  // A game with both goblins
    gameInit(&game);
    Dictionary3D *goblin = &game.objects[1];  // The goblin we hurt and then defeat

    check("bite preview is distinct from a goblin",
          objectIsGoblin(goblin) && !objectIsGoblin(&game.objects[7]) && !objectIsGoblin(NULL));
    check("same tile or edge shares goblin reach",
          goblinInReach(game.objects, DICT_MAX, 21, 7) == 1 &&
          goblinInReach(game.objects, DICT_MAX, 19, 6) == 1);
    check("diagonals, walls and invalid counts cannot start combat",
          goblinInReach(game.objects, DICT_MAX, 19, 5) == -1 &&
          goblinInReach(game.objects, DICT_MAX, 13, 9) == -1 &&
          goblinInReach(game.objects, DICT_MAX + 1, 20, 6) == -1);
    check("goblin distinguishes carried and mentioned fire",
          sameText(goblinReply(goblin, "FIRE!", 0), "A torch can soften my bite.") &&
          sameText(goblinReply(goblin, "torch", 1), "Lower the torch, please."));
    check("greeting, peace, chest and fallback are distinct",
          sameText(goblinReply(goblin, "hi", 0), goblinReply(goblin, NULL, 0)) &&
          sameText(goblinReply(goblin, "truce", 0), "Fine. Words before teeth.") &&
          sameText(goblinReply(goblin, "chest", 0), "The chest can mend your wounds.") &&
          sameText(goblinReply(goblin, "this", 0), "What do you want to know?"));
    goblin->alive = 0;
    goblin->health = 10;
    check("wounded goblin stays in reach and remembers injury",
          goblinInReach(game.objects, DICT_MAX, 19, 6) == 1 &&
          sameText(goblinReply(goblin, "fight", 0), "I'd rather skip another fight.") &&
          sameText(goblinReply(goblin, NULL, 1), "I'm hurt. Keep that flame back."));
    goblin->health = 0;
    char grid[ROWS][COLS];  // The map after the goblin loses all its health
    wipeCanvas(grid);
    stampObject(grid, goblin);
    check("defeated goblin stays visible but cannot interact",
          grid[6][20] == 'G' && goblinInReach(game.objects, DICT_MAX, 19, 6) == -1 &&
          sameText(goblinReply(goblin, "hello", 0), "There's no reply."));
}

// This checks when a bee chases, runs away, waits or moves around a wall.
static void testSwarm(void) {
    Npc bee;  // The bee whose mood and position we change

    npcInit(&bee, 10, 10, 0);
    check("angry bee chases at short range", npcChooseGoal(&bee, 12, 10, 0) == GOAL_CHASE);
    check("torch range includes three tiles but excludes four",
          npcChooseGoal(&bee, 7, 10, 1) == GOAL_FLEE &&
          npcChooseGoal(&bee, 6, 10, 1) == GOAL_CHASE);
    bee.health = 14;
    check("health below 15 causes retreat", npcChooseGoal(&bee, 12, 10, 0) == GOAL_FLEE);
    bee.health = 15;
    check("health of 15 allows chase", npcChooseGoal(&bee, 12, 10, 0) == GOAL_CHASE);
    bee.mood = 1;
    npcThink(&bee, 18, 10, 0);
    npcMove(&bee);
    check("mid-range guard stays in place", bee.goal == GOAL_GUARD && bee.x == 10 && bee.y == 10);
    bee.mood = 2;
    npcThink(&bee, 35, 10, 0);
    check("lazy bee wanders when distant", bee.goal == GOAL_WANDER && bee.target > 0);
    check("bee range affects marker",
          npcSymbol(&bee, 10, 10) == '*' && npcSymbol(&bee, 17, 10) == '+' &&
          npcSymbol(&bee, 35, 10) == ':');
    check("goals and moods have display names",
          sameText(npcGoalName(GOAL_CHASE), "chase") && sameText(npcGoalName(GOAL_GUARD), "guard") &&
          sameText(npcGoalName(GOAL_FLEE), "flee") && sameText(npcGoalName(GOAL_WANDER), "wander") &&
          sameText(npcMoodName(0), "angry") && npcMoodName(1) && npcMoodName(2));

    npcInit(&bee, 12, 3, 0);
    npcThink(&bee, 14, 3, 0);
    npcMove(&bee);
    check("chasing bee detours around a pillar", bee.x == 12 && bee.y == 4);
    npcInit(&bee, 30, 8, 0);
    npcThink(&bee, 30, 8, 1);
    npcMove(&bee);
    check("first half-speed turn stores movement",
          bee.goal == GOAL_FLEE && bee.x == 30 && bee.y == 8 && bee.state == 0.5f);
    npcMove(&bee);
    check("second half-speed turn leaves shared torch tile",
          (bee.x != 30 || bee.y != 8) && !isWall(bee.x, bee.y) && bee.state == 0);
    npcInit(&bee, 12, 3, 0);
    bee.state = 0.5f;
    npcThink(&bee, 11, 3, 1);
    npcMove(&bee);
    check("blocked retreat takes a side step",
          bee.goal == GOAL_FLEE && bee.x == 12 && bee.y != 3 && !isWall(bee.x, bee.y));

    npcInit(&bee, 10, 4, 0);
    bee.dx = 2;
    bee.target = 1;
    npcMove(&bee);
    check("a bee cannot jump two squares in a turn",
          bee.x == 10 && bee.y == 4 && bee.frame == 0 && bee.state == 0);
    bee.dx = 1;
    bee.target = 1.5f;
    npcMove(&bee);
    bee.target = 1;
    bee.state = -0.25f;
    npcMove(&bee);
    check("invalid speed and movement progress stop movement",
          bee.x == 10 && bee.y == 4 && bee.frame == 0 && bee.state == -0.25f);
}

// This checks which bees can sting and what they say about fire and injuries.
static void testBeeReach(void) {
    Npc group[3];  // Two living bees and one defeated bee
    npcInit(&group[0], 8, 8, 0);
    npcInit(&group[1], 9, 9, 0);
    npcInit(&group[2], 8, 7, 0);
    group[2].alive = 0;
    group[2].health = 0;
    npcThink(&group[2], 8, 8, 0);
    npcMove(&group[2]);
    check("defeated bee does not think or move",
          group[2].goal == GOAL_WANDER && group[2].x == 8 && group[2].y == 7);
    check("adjacency includes diagonal and same tile, excludes dead bee",
          npcInReach(&group[0], 8, 8) && npcInReach(&group[1], 8, 8) &&
          !npcInReach(&group[2], 8, 8) && !npcInReach(&group[0], INT_MIN, INT_MAX) &&
          npcCountAdjacent(group, 3, 8, 8) == 2 && npcCountAdjacent(group, 0, 8, 8) == 0);
    check("missing or oversized swarms contribute no stings",
          !npcCountAdjacent(NULL, 3, 8, 8) && !npcCountAdjacent(group, -1, 8, 8) &&
          !npcCountAdjacent(group, NPC_COUNT + 1, 8, 8));
    check("absent or defeated bees have no display or dialogue",
          npcSymbol(NULL, 8, 8) == ' ' && npcSymbol(&group[2], 8, 8) == ' ' &&
          sameText(npcTalk(&group[2], 0), "There's no reply.") &&
          sameText(npcReply(NULL, "fire", 0), "There's no reply."));
    check("bee dialogue repeats reliably and handles null input",
          sameText(npcReply(&group[0], NULL, 7), npcTalk(&group[0], 7)) &&
          sameText(npcReply(&group[0], "firefly", 7), npcTalk(&group[0], 7)));
    // Try the largest turn number the game can store.
    const char *reply = npcReply(&group[0], "TORCH!", UINT_MAX);
    check("torch response recognizes uppercase at maximum turn",
          containsText(reply, "fire") || containsText(reply, "torch"));
    group[0].health = 1;
    npcThink(&group[0], 10, 8, 0);
    check("a wounded bee talks about injury instead of fire",
          group[0].goal == GOAL_FLEE &&
          sameText(npcTalk(&group[0], 2), "ouch! my wings hurt!"));
}

// This checks how a star looks, falls and bounces.
static void testSprites(void) {
    Sprite star;  // The falling star we move
    char a[3][6], b[3][6];  // Two drawings of a star to compare
    char grid[ROWS][COLS];  // The map we draw the star on
    int drawn = 0;  // How many spaces show part of the star

    genSprite(42, a);
    genSprite(42, b);
    check("star generation is repeatable", memcmp(a, b, sizeof a) == 0);
    check("star shape is symmetric", a[1][0] == a[1][4] && a[0][1] == a[0][3]);
    genSprite(7, b);
    check("different star seeds produce different shapes", memcmp(a, b, sizeof a) != 0);
    check("star rating lies between 0 and 12", criticScore(a) >= 0 && criticScore(a) <= 12);
    spriteInit(&star, 99, 10);
    star.y = ROWS - 3;
    star.vy = 3;
    spritePhysics(&star);
    check("floor bounce reverses speed and advances frame", star.vy < 0 && star.frame == 1);
    wipeCanvas(grid);
    stampSprite(grid, &star, star.x, star.y);

    // Count the visible parts of the star one row at a time.
    for (int row = 0; row < ROWS; row++) {
        // A blank space does not count.
        for (int col = 0; col < COLS; col++) {
            if (grid[row][col] != ' ') drawn++;
        }
    }
    check("near star shows its shape", drawn > 1);
    wipeCanvas(grid);
    stampSprite(grid, &star, 38, 1);
    check("distant star becomes a dot", grid[star.y][star.x] == '.');
    star.y = 1;
    star.vy = -3;
    spritePhysics(&star);
    check("upper edge reverses rise", star.y == 1 && star.vy > 0 && star.frame == 2);
    spritePhysics(&star);
    check("third update wraps to frame zero", star.frame == 0);
    star.vy = INT_MAX;
    spritePhysics(&star);
    check("an impossible velocity cannot overflow the position",
          star.y == 3 && star.vy == INT_MAX && star.frame == 0);
    star.vy = 0;
    star.frame = 3;
    spritePhysics(&star);
    wipeCanvas(grid);
    stampSprite(grid, &star, 38, 1);
    check("invalid star frame is skipped", star.frame == 3 && grid[star.y][star.x] == ' ');
}

// This checks that the picture has visible marks and uses only the allowed characters.
static int validPicture(const char rows[5][12], const char *palette) {
    int ink = 0;  // How many marks we can see

    // Each row needs a zero after the last character.
    for (int row = 0; row < 5; row++) {
        if (rows[row][11] != '\0') return 0;
        // Check the eleven spaces before that zero.
        for (int col = 0; col < 11; col++) {
            char pixel = rows[row][col];  // The character in this space
            if (pixel == '\0' || !strchr(palette, pixel)) return 0;
            if (pixel != ' ') ink++;
        }
    }
    return ink > 0;
}

// This checks the pictures made from words and how they change from frame to frame.
static void testBitmaps(void) {
    char first[5][12], repeat[5][12];  // Two pictures made with the same words
    char other[5][12];  // A picture from different words or a different frame
    wordBitmap("hello bee", first);
    wordBitmap("hello bee", repeat);
    wordBitmap("torch torch", other);
    check("word bitmap is repeatable and bounded",
          validPicture(first, " *") && memcmp(first, repeat, sizeof first) == 0);
    check("words change the bitmap", memcmp(first, other, sizeof first) != 0);

    const char *keys[] = {"d", "a", "b", "c"};  // Each letter gives a different shape
    const char *shapes[] = {"cube", "diamond", "wave", "spiral"};  // The matching shape names
    int allShapes = 1;  // 1 means every shape has the right name and a picture
    // Use the same position in both lists to match each letter to its shape.
    for (size_t kind = 0; kind < sizeof keys / sizeof keys[0]; kind++) {
        wordBitmap(keys[kind], other);
        if (!sameText(wordBitmapName(keys[kind]), shapes[kind]) || !validPicture(other, " *"))
            allShapes = 0;
    }
    check("cube, diamond, wave and spiral are all visible", allShapes);

    wordBitmapFrame("hello bee", 0, first);
    wordBitmapFrame("hello bee", 0, repeat);
    wordBitmapFrame("torch torch", 0, other);
    check("video frame is repeatable and bounded",
          validPicture(first, " *+.") && memcmp(first, repeat, sizeof first) == 0);
    check("sentence changes video frame", memcmp(first, other, sizeof first) != 0);
    wordBitmapFrame("hello bee", 1, other);
    wordBitmapFrame("hello bee", 2, repeat);
    check("all three video frames are distinct and visible",
          validPicture(other, " *+.") && validPicture(repeat, " *+.") &&
          memcmp(first, other, sizeof first) && memcmp(other, repeat, sizeof other) &&
          memcmp(first, repeat, sizeof first));
    wordBitmapFrame("hello bee", INT_MIN, first);
    wordBitmapFrame("hello bee", INT_MAX, other);
    check("frame offsets wrap safely at numeric limits",
          validPicture(first, " *+.") && validPicture(other, " *+."));
    wordBitmap(NULL, first);
    wordBitmap("", other);
    check("missing text generates the empty sentence bitmap",
          sameText(wordBitmapName(NULL), "cube") && !memcmp(first, other, sizeof other));
    wordBitmapFrame(NULL, 2, first);
    wordBitmapFrame("", 2, other);
    check("missing video text uses the empty sentence frame",
          !memcmp(first, other, sizeof other));
    wordBitmapShow("hello bee");
}

// This checks that the game finds both the word and the character we expect.
static int matchesChat(const char *line, const char *keyword, ChatKind speaker) {
    ChatKind target = GENERAL_CHAT;  // Who the player named
    const ChatWord *word = chatFindWord(line, &target);  // The word in the guide
    return word != NULL && sameText(word->keyword, keyword) && target == speaker;
}

// This checks that each word in the guide leads to the right pictures and replies.
static void testChatDictionary(void) {
    size_t count = 0;  // How many words are in the guide
    const ChatWord *guide = chatDictionary(&count);  // The list the player can use
    int namesMatch = 1;    // 1 means every main word finds its own entry
    int aliasesMatch = 1;  // 1 means no other entry took the same spelling
    int pictures = 1;      // 1 means the actions and scenes all exist
    int replies = 1;       // 1 means each speaker has a line to say

    check("the guide has all twenty words", count == 20 && guide && guide == chatDictionary(NULL));
    if (!guide || count != 20) return;

    // Looking each word up again also catches two entries using the same word.
    for (size_t i = 0; i < count; i++) {
        const ChatWord *word = &guide[i];  // The entry we expect to find
        if (chatFindWord(word->keyword, NULL) != word) namesMatch = 0;
        // Stop at the first empty slot in this word's list of other names.
        for (size_t j = 0; j < sizeof word->aliases / sizeof word->aliases[0]; j++) {
            if (!word->aliases[j]) break;
            if (chatFindWord(word->aliases[j], NULL) != word) aliasesMatch = 0;
        }
        if (!actionById(chatAction(word, BEE_DIALOGUE)) ||
            !actionById(chatAction(word, GOBLIN_DIALOGUE)) || !scenarioById(word->scenario)) {
            pictures = 0;
        }
        if (!word->bot || !*word->bot || !word->bee || !*word->bee ||
            !word->goblin || !*word->goblin) {
            replies = 0;
        }
    }
    check("every main word has its own entry", namesMatch);
    check("every other spelling finds the same entry", aliasesMatch);
    check("both characters have an action and a scene for each word", pictures);
    check("the bot, bee and goblin each have a reply for every word", replies);
}

// This checks which words can go together in one message.
static void testChatWords(void) {
    ChatKind target = GOBLIN_DIALOGUE;  // A rejected line should clear this choice
    char line[COMMAND_LINE_SIZE + 1];    // Room for one extra character

    check("a character name on its own starts a conversation",
          matchesChat("BeEs!", "talk", BEE_DIALOGUE) &&
          matchesChat("swarm", "talk", BEE_DIALOGUE) &&
          matchesChat("GOBLINS?", "talk", GOBLIN_DIALOGUE));
    check("mixed case, tabs and punctuation keep the right speaker",
          matchesChat("Please,\tTaLk to the BEES!", "talk", BEE_DIALOGUE) &&
          matchesChat("Goblin, can you WALK?", "move", GOBLIN_DIALOGUE) &&
          matchesChat("Where is the torch?", "torch", GENERAL_CHAT));
    check("two names for the same action are allowed",
          matchesChat("fight, hit the goblin", "attack", GOBLIN_DIALOGUE));
    check("the magic word can come before or after the spell",
          matchesChat("magic word", "spell", GENERAL_CHAT) &&
          matchesChat("cast LUMA at the bee", "luma", BEE_DIALOGUE) &&
          matchesChat("goblin, luma spell", "luma", GOBLIN_DIALOGUE));
    check("Luna and Luma choose the same light spell",
          matchesChat("LuNa!", "luma", GENERAL_CHAT) &&
          matchesChat("cast luna at the swarm", "luma", BEE_DIALOGUE) &&
          matchesChat("goblin spell luna", "luma", GOBLIN_DIALOGUE));
    check("a charm can be named on either side of spell",
          matchesChat("cast charm on the goblin", "charm", GOBLIN_DIALOGUE) &&
          matchesChat("bee charm spell", "charm", BEE_DIALOGUE));
    check("charm spell luna makes one Luna hit on the chosen character",
          matchesChat("charm spell luna", "luma", GENERAL_CHAT) &&
          matchesChat("charm spell luna on the bee", "luma", BEE_DIALOGUE) &&
          matchesChat("goblin charm spell luna", "luma", GOBLIN_DIALOGUE) &&
          !chatFindWord("charm fight luna", NULL));
    check("unknown spells and conflicting attacks are refused",
          !chatFindWord("lunar", NULL) && !chatFindWord("attack spell", NULL) &&
          !chatFindWord("cast luna fight", NULL) && !chatFindWord("charm attack", NULL));
    check("a word inside another word does not count",
          !chatFindWord("beetle", NULL) && !chatFindWord("firefly", NULL) &&
          !chatFindWord("this", NULL) && !chatFindWord("goblin2", NULL));
    check("two different characters leave no speaker selected",
          !chatFindWord("goblin and bee", NULL) &&
          !chatFindWord("talk to bee goblin", &target) && target == GENERAL_CHAT);
    check("two different actions or an unknown word cancel the request",
          !chatFindWord("attack torch", NULL) && !chatFindWord("yes no", NULL) &&
          !chatFindWord("charm the dolphin", NULL) && !chatFindWord("bee\033", NULL));
    check("no keyword means no action",
          !chatFindWord(NULL, NULL) && !chatFindWord("", NULL) &&
          !chatFindWord("please ...", NULL) && chatAction(NULL, BEE_DIALOGUE) == -1);

    // Keep the same word and add one space to go over the limit.
    memset(line, ' ', sizeof line);
    memcpy(line, "talk", 4);
    line[COMMAND_LINE_SIZE - 1] = '\0';
    check("the longest allowed chat line still works",
          matchesChat(line, "talk", GENERAL_CHAT));
    line[COMMAND_LINE_SIZE - 1] = ' ';
    line[COMMAND_LINE_SIZE] = '\0';
    check("one extra character rejects the whole chat line", !chatFindWord(line, NULL));
}

// This checks how the bee and goblin remember a deal and a change of mind.
static void testChatDeals(void) {
    Conversation bee = {BEE_DIALOGUE, 0, 0};        // The bee's own offer and reply
    Conversation goblin = {GOBLIN_DIALOGUE, 0, 0};  // The goblin starts with no offer
    const ChatWord *deal = chatFindWord("negotiate", NULL);  // Ask for a truce
    const ChatWord *yes = chatFindWord("agree", NULL);       // Accept the offer
    const ChatWord *no = chatFindWord("decline", NULL);      // Turn it down
    const ChatWord *talk = chatFindWord("talk", NULL);       // Ask for a greeting

    check("yes and no need an offer first",
          !chatAnswer(&bee, yes) && !chatAnswer(&goblin, no) &&
          !bee.friendly && !goblin.friendly && !bee.offered && !goblin.offered);
    check("the bee offers a deal without changing the goblin",
          sameText(chatAnswer(&bee, deal), "Will you leave our hive in peace? Yes or no?") &&
          bee.offered && !bee.friendly && !goblin.offered);
    check("a rejected message leaves the offer open",
          !chatAnswer(&bee, chatFindWord("attack torch", NULL)) &&
          !chatAnswer(&bee, NULL) && !chatAnswer(NULL, yes) &&
          bee.speaker == BEE_DIALOGUE && bee.offered && !bee.friendly);
    const char *answer = chatAnswer(&bee, yes);  // What the bee says after we agree
    check("accepting the offer makes the bee friendly",
          sameText(answer, "Deal! Let's share the flowers.") && !bee.offered && bee.friendly &&
          sameText(chatAnswer(&bee, talk), "Hello, friend! Come see the hive."));
    check("a second answer cannot undo an accepted deal",
          !chatAnswer(&bee, no) && bee.friendly && !bee.offered);
    actionChatReplay(chatAction(yes, BEE_DIALOGUE), "bee", answer);

    check("the goblin can make a separate offer",
          sameText(chatAnswer(&goblin, deal), "Shall we put this fight aside? Yes or no?") &&
          goblin.offered && !goblin.friendly);
    check("refusing the goblin leaves the bee friendly",
          sameText(chatAnswer(&goblin, no), "Then I'll keep my guard up.") &&
          !goblin.offered && !goblin.friendly && bee.friendly);
    check("the goblin can accept a later truce",
          chatAnswer(&goblin, deal) && goblin.offered &&
          sameText(chatAnswer(&goblin, yes), "Agreed. We can talk in peace.") &&
          !goblin.offered && goblin.friendly);
    check("a different topic closes an unanswered offer",
          chatAnswer(&bee, deal) && bee.offered && chatAnswer(&bee, talk) &&
          !bee.offered && !chatAnswer(&bee, no) && bee.friendly);
}

// This checks how each character answers a charm, an attack and a spell.
static void testChatReplies(void) {
    Conversation bot = {GENERAL_CHAT, 0, 0};        // Nobody has been named yet
    Conversation bee = {BEE_DIALOGUE, 0, 0};        // The bee in this chat
    Conversation goblin = {GOBLIN_DIALOGUE, 0, 0};  // The goblin in this chat
    const ChatWord *charm = chatFindWord("charm", NULL);  // Make a friend
    const ChatWord *talk = chatFindWord("hi", NULL);      // Check the next greeting
    const ChatWord *attack = chatFindWord("fight", NULL); // End the friendship
    const ChatWord *spell = chatFindWord("spell", NULL);  // Ask for the magic word
    const ChatWord *luma = chatFindWord("luma", NULL);    // Try the magic word

    check("the bot gives a hint without making a friend",
          sameText(chatAnswer(&bot, charm), "Try charm goblin or charm bees.") &&
          !bot.offered && !bot.friendly);
    check("a charm changes the goblin's next greeting",
          containsText(chatAnswer(&goblin, charm), "heart") && goblin.friendly &&
          sameText(chatAnswer(&goblin, talk), "Hello, friend. Pull up a stone."));
    check("a charm changes the bee's next greeting",
          containsText(chatAnswer(&bee, charm), "flowers") && bee.friendly &&
          sameText(chatAnswer(&bee, talk), "Hello, friend! Come see the hive."));
    check("attacking ends each friendship and restores normal greetings",
          sameText(chatAnswer(&bee, attack), "Watch out! I can sting.") &&
          sameText(chatAnswer(&goblin, attack), "Careful! I bite back.") &&
          !bee.friendly && !goblin.friendly &&
          sameText(chatAnswer(&bee, talk), "Hello! I look after the hive.") &&
          sameText(chatAnswer(&goblin, talk), "Hello. I guard this path."));
    check("each speaker teaches the same magic word",
          containsText(chatAnswer(&bot, spell), "luma") &&
          containsText(chatAnswer(&bee, spell), "luma") &&
          containsText(chatAnswer(&goblin, spell), "luma"));
    check("luma lights the bee's hive and the goblin's cave",
          sameText(chatAnswer(&bee, luma), "Luma! The whole hive is glowing!") &&
          sameText(chatAnswer(&goblin, luma), "Luma! Now I can see the cave walls."));
    check("a hostile spell ends the bee's friendship",
          chatAnswer(&bee, charm) && bee.friendly &&
          chatAnswer(&bee, spell) && !bee.friendly);
    check("Luna ends the goblin's friendship and open deal",
          chatAnswer(&goblin, charm) && goblin.friendly &&
          chatAnswer(&goblin, chatFindWord("deal", NULL)) && goblin.offered &&
          chatAnswer(&goblin, chatFindWord("luna", NULL)) &&
          !goblin.friendly && !goblin.offered);
}

// This checks which chat actions can hurt a character and when a hit must be ignored.
static void testCombatTargets(void) {
    GameState game, before;  // The game before and after trying unsuitable targets
    gameInit(&game);
    memcpy(&before, &game, sizeof game);
    check("attacks and the three spells can change health",
          combatAction(ACTION_ATTACK) && combatAction(ACTION_SLASH) &&
          combatAction(ACTION_STAB) && combatAction(ACTION_CHARM) &&
          combatAction(ACTION_SPELL) && combatAction(ACTION_LUMA));
    check("talk, deals, previews and unknown actions cannot hit",
          !combatAction(ACTION_BEE_TALK) && !combatAction(ACTION_NEGOTIATE) &&
          !combatAction(ACTION_TORCH) && !combatAction(ACTION_HEAL) &&
          !combatAction(-1) && !combatAction(ACTION_COUNT));
    check("a hit needs a game and a real opponent",
          !combatHit(NULL, BEE_DIALOGUE, 0, ACTION_ATTACK).damage &&
          !combatHit(&game, GENERAL_CHAT, 0, ACTION_ATTACK).damage &&
          !combatHit(&game, (ChatKind)99, 0, ACTION_ATTACK).damage);
    check("out-of-range bee and goblin numbers are refused",
          !combatHit(&game, BEE_DIALOGUE, -1, ACTION_ATTACK).damage &&
          !combatHit(&game, BEE_DIALOGUE, NPC_COUNT, ACTION_ATTACK).damage &&
          !combatHit(&game, GOBLIN_DIALOGUE, -1, ACTION_ATTACK).damage &&
          !combatHit(&game, GOBLIN_DIALOGUE, game.objectCount, ACTION_ATTACK).damage);
    check("a chest or a bite picture is not a goblin",
          !combatHit(&game, GOBLIN_DIALOGUE, 0, ACTION_ATTACK).damage &&
          !combatHit(&game, GOBLIN_DIALOGUE, 7, ACTION_ATTACK).damage);
    check("rejected requests leave health and the next roll alone",
          !combatHit(&game, BEE_DIALOGUE, 0, ACTION_MOVE).damage &&
          !combatHit(&game, GOBLIN_DIALOGUE, 1, INT_MAX).damage &&
          !memcmp(&before, &game, sizeof game));
    game.player.health = 0;
    memcpy(&before, &game, sizeof game);
    check("a defeated player cannot attack or drain health",
          !combatHit(&game, GOBLIN_DIALOGUE, 1, ACTION_ATTACK).damage &&
          !combatHit(&game, BEE_DIALOGUE, 0, ACTION_CHARM).damage &&
          !memcmp(&before, &game, sizeof game));
}

// This checks how the player's health and the chosen opponent's health change together.
static void testCombatHealth(void) {
    GameState game;  // One world for the player, both goblins and the swarm
    CombatResult hit;  // How much health changed on this hit
    gameInit(&game);
    game.player.health = 60;
    hit = combatHit(&game, BEE_DIALOGUE, 0, ACTION_CHARM);
    check("charm transfers five health from the selected bee",
          hit.damage == 5 && hit.remaining == 25 && hit.drained == 5 && !hit.recovered &&
          game.player.health == 65 && game.swarm[0].health == 25 &&
          game.swarm[0].alive && game.swarm[1].health == NPC_MAX_HEALTH);
    hit = combatHit(&game, BEE_DIALOGUE, 0, ACTION_SPELL);
    check("a spell takes ten without healing the player",
          hit.damage == 10 && hit.remaining == 15 && !hit.drained && !hit.recovered &&
          game.player.health == 65 && game.swarm[0].health == 15 && game.swarm[0].alive);
    hit = combatHit(&game, BEE_DIALOGUE, 0, ACTION_LUMA);
    check("the last fifteen health give one bee drop",
          hit.damage == 15 && !hit.remaining && !hit.drained && hit.recovered == 15 &&
          game.player.health == 80 && !game.swarm[0].alive && !game.swarm[0].health);
    hit = combatHit(&game, BEE_DIALOGUE, 0, ACTION_ATTACK);
    check("a defeated bee gives no second drop or attack roll",
          !hit.damage && !hit.recovered && game.player.health == 80 &&
          game.randomState == UINT32_C(1125563295));

    // The first two rolls give ordinary hits. The third doubles the damage.
    hit = combatHit(&game, GOBLIN_DIALOGUE, 3, ACTION_ATTACK);
    check("a wounded goblin has used its first encounter",
          hit.damage == 10 && hit.remaining == 20 && !hit.recovered &&
          game.objects[3].health == 20 && !game.objects[3].alive &&
          game.objects[1].alive && game.objects[1].health == GOBLIN_MAX_HEALTH);
    hit = combatHit(&game, BEE_DIALOGUE, 1, ACTION_SLASH);
    check("slash uses the next roll on a different bee",
          hit.damage == 10 && hit.remaining == 20 && game.swarm[1].health == 20);
    hit = combatHit(&game, GOBLIN_DIALOGUE, 3, ACTION_STAB);
    check("a critical hit defeats the goblin and restores fifteen",
          hit.damage == 20 && !hit.remaining && !hit.drained && hit.recovered == 15 &&
          !game.objects[3].health && game.player.health == 95 &&
          game.randomState == UINT32_C(3833762634));
    hit = combatHit(&game, GOBLIN_DIALOGUE, 3, ACTION_CHARM);
    check("a defeated goblin gives no more health",
          !hit.damage && !hit.drained && !hit.recovered && game.player.health == 95);

    // Try a hit larger than the remaining health and a player who is nearly full.
    game.swarm[1].health = 2;
    hit = combatHit(&game, BEE_DIALOGUE, 1, ACTION_CHARM);
    check("charm takes only two and the drop fills the last three",
          hit.damage == 2 && hit.drained == 2 && hit.recovered == 3 &&
          !game.swarm[1].alive && game.player.health == PLAYER_MAX_HEALTH);
    game.player.health = 99;
    hit = combatHit(&game, GOBLIN_DIALOGUE, 1, ACTION_CHARM);
    check("charm takes five but only one fits the player's bar",
          hit.damage == 5 && hit.drained == 1 && !hit.recovered &&
          game.player.health == 100 && game.objects[1].health == 25);
    hit = combatHit(&game, GOBLIN_DIALOGUE, 1, ACTION_LUMA);
    check("Luna leaves a wounded goblin able to fight",
          hit.damage == 15 && hit.remaining == 10 && !hit.recovered &&
          game.objects[1].health == 10 && !game.objects[1].alive);
    hit = combatHit(&game, GOBLIN_DIALOGUE, 1, ACTION_SPELL);
    check("a drop at full health never overfills the player",
          hit.damage == 10 && !hit.remaining && !hit.recovered &&
          game.player.health == 100 && game.turn == 0);
}

// This checks which messages the player can replay.
static void testChat(void) {
    ChatState chat = {0}, other = {0};  // Chat from two separate games
    char message[160];  // A message longer than the game can keep

    chatShowRecent(&chat);
    chatVideoShow(&chat);
    chatLogLine(&chat, "you", NULL);
    chatLogLine(&chat, "", "hello");
    chatLogLine(&chat, "you", "bad\033");
    check("missing or unsafe text leaves chat empty", chat.count == 0);
    memset(message, 'x', sizeof message - 1);
    message[sizeof message - 1] = '\0';
    chatLogLine(&chat, "very long name", message);
    check("oversized chat name and message are terminated",
          chat.count == 1 && chat.who[0][CHAT_WHO_CAPACITY - 1] == '\0' &&
          chat.text[0][CHAT_TEXT_CAPACITY - 1] == '\0');

    // Add seven messages so the game has to drop the oldest one.
    for (int i = 0; i < 7; i++) {
        snprintf(message, sizeof message, "message %d", i);
        chatLogLine(&chat, "you", message);
    }
    check("chat replay keeps six newest messages",
          chat.count == 6 && sameText(chat.text[0], "message 1") && sameText(chat.text[5], "message 6"));
    check("chat stays private to its own game",
          other.count == 0 && missingFile(L"chatlog.txt"));
    chatLogLine(&chat, chat.who[0], chat.text[0]);
    check("reply copies a reused line before shifting the replay",
          chat.count == 6 && sameText(chat.text[5], "message 1"));
    chatLogLine(&other, "you", "hello");
    chatShowRecent(&other);
    chatVideoShow(&other);
    check("replay does not append messages", other.count == 1 && sameText(other.text[0], "hello"));
    other.count = CHAT_RECENT_MAX + 1;
    chatLogLine(&other, "bot", "bad");
    check("an oversized chat count cannot move the first entry",
          other.count == CHAT_RECENT_MAX + 1 && sameText(other.text[0], "hello"));
    other.count = 1;
    memset(other.text[0], 'a', sizeof other.text[0]);
    chatLogLine(&other, "bot", "bad");
    check("an unterminated message blocks appends",
          other.count == 1 && other.text[1][0] == '\0');
    dreamPicture("hello bee");
}

// This checks when a long line of text needs another row in the panel.
static void testPanel(void) {
    enum { WIDTH = PANEL_WIDTH - 4 };  // How many characters fit between the borders
    char line[WIDTH * 2 + 2];  // Room for two full rows, a space and the final zero

    check("blank and missing text have different heights",
          panelLineCount("") == 1 && panelLineCount(NULL) == 0);
    memset(line, 'a', WIDTH);
    line[WIDTH] = '\0';
    check("exactly one full panel row", panelLineCount(line) == 1);
    line[WIDTH] = 'a';
    line[WIDTH + 1] = '\0';
    check("one extra character wraps to another row", panelLineCount(line) == 2);
    line[WIDTH] = ' ';
    memset(line + WIDTH + 1, 'b', WIDTH);
    line[sizeof line - 1] = '\0';
    check("two full words occupy exactly two rows", panelLineCount(line) == 2);
    line[WIDTH - 2] = ' ';
    line[WIDTH] = 'b';
    check("wrap before a word that would be split", panelLineCount(line) == 3);
    panelTop("PANEL WRAP");
    panelLine(line);
    panelBot();
}

// This checks that each action has three changing pictures and a line for each one.
static int validClip(const Action3D *action) {
    if (!action || !action->name || action->height != 3 || action->width < 1) return 0;

    // After the first frame, each picture should change.
    for (int frame = 0; frame < 3; frame++) {
        int changed = frame == 0;  // The first frame has nothing to compare with
        if (!action->replies[frame] || !action->replies[frame][0]) return 0;
        // A change in any of the three rows is enough.
        for (int row = 0; row < 3; row++) {
            const char *art = action->frames[frame][row];  // One row of the picture
            if (!art || strlen(art) != (size_t)action->width) return 0;
            if (frame > 0 && !sameText(art, action->frames[frame - 1][row])) changed = 1;
        }
        if (!changed) return 0;
    }
    return 1;
}

// This checks which action the game picks and what it shows for that action.
static void testActions(void) {
    int count = 0;  // How many actions the game has
    const Action3D *actions = actionDictionary(&count);  // The list of actions
    char name[80];  // The name shown beside the result
    int attack = actionChooseCombat("player attack", 0);  // The attack chosen for these words

    check("action dictionary size and optional count",
          count == ACTION_COUNT && actions && actions == actionDictionary(NULL));
    if (count != ACTION_COUNT || !actions) return;

    // Check all three pictures for every action in the list.
    for (int id = 0; id < count; id++) {
        snprintf(name, sizeof name, "three frames and captions for %s",
                 actions[id].name ? actions[id].name : "(missing name)");
        check(name, actionById(id) == &actions[id] && actions[id].id == id &&
              validClip(&actions[id]) && actionReply(id, UINT_MAX) &&
              actionLiquidScore(&actions[id], UINT_MAX, UINT_MAX) >= 0);
    }
    check("reject invalid action IDs",
          !actionById(-1) && !actionById(ACTION_COUNT) && actionReply(-1, 0) != NULL);
    check("combat choice repeats within its two legal options",
          attack == ACTION_STAB && attack == actionChooseCombat("player attack", 0) &&
          actionChooseCombat("attack", 0) == ACTION_SLASH);
    check("an unclear or unknown request plays no action",
          actionForSentence("attack torch", 0) == -1 &&
          actionForSentence("animate", 1) == -1 &&
          actionForSentence("xyzzy", UINT_MAX) == -1);
    check("liquid-inspired score depends on the seed",
          actionLiquidScore(actions, 42, 1) == 43 && actionLiquidScore(actions, 43, 1) == 44 &&
          actionLiquidScore(&actions[ACTION_STAB], 97410u, 0) == 846);
    check("missing score or sentence input handled",
          actionLiquidScore(NULL, 42, 1) == -1 && actionForSentence(NULL, 0) == -1 &&
          actionChoose(NULL, 0) == -1 && actionChooseCombat(NULL, 0) == -1);
    check("the same chat command plays the same action on any turn",
          actionForSentence("please slash", 0) == ACTION_SLASH &&
          actionForSentence("bee sting", 0) == ACTION_STING &&
          actionForSentence("fight", 1) == ACTION_ATTACK &&
          actionForSentence("fight", UINT_MAX) == ACTION_ATTACK);
    check("the speaker chooses the talking picture",
          actionForSentence("goblin", 0) == ACTION_GOBLIN_TALK &&
          actionForSentence("bees", 0) == ACTION_BEE_TALK &&
          actionForSentence("talk to the goblin", 8) == ACTION_GOBLIN_TALK);
    check("walking, negotiation and answers have their own pictures",
          actionForSentence("move", 3) == ACTION_MOVE &&
          actionForSentence("negotiate", 0) == ACTION_NEGOTIATE &&
          actionForSentence("accept", 0) == ACTION_PEACE &&
          actionForSentence("refuse", 0) == ACTION_GUARD);
    check("guard, run, stab, bite and chest keywords",
          actionForSentence("guard", 0) == ACTION_GUARD && actionForSentence("run", 0) == ACTION_FLEE &&
          actionForSentence("thrust", 0) == ACTION_STAB &&
          actionForSentence("goblin bite", 0) == ACTION_BITE &&
          actionForSentence("chest", 0) == ACTION_HEAL);
    check("spells and charm take priority over creature names",
          actionForSentence("cast luma at bee", 0) == ACTION_LUMA &&
          actionForSentence("magic words", 0) == ACTION_SPELL &&
          actionForSentence("charm goblin", 0) == ACTION_CHARM);
    check("torch keyword and no false positives",
          actionForSentence("FIRE!", 0) == ACTION_TORCH && actionForSentence("testing trunk", 0) == -1);
    actionShow(ACTION_SLASH, 0);
    actionShow(-1, 0);
    // Show the torch with a line from the player and a goblin on screen.
    const ActionScene scene = {
        .speaker = "you", .line = "torch", .health = "Health 100", .items = "torch", .opponent = 'g'
    };
    actionPlayScene(ACTION_TORCH, 1, &scene);
}

// This checks which scene the game picks and how it changes from one picture to the next.
static void testScenarios(void) {
    int count = 0;  // How many scenes the game has
    const Scenario3D *catalog = scenarioDictionary(&count);  // The list of scenes
    char a[SCEN_ROWS][SCEN_COLS], b[SCEN_ROWS][SCEN_COLS];  // A picture to try and the one the game picked
    char blend[SCEN_ROWS][SCEN_COLS];  // A second drawing or a mix of two pictures
    ScenarioMemory memory = {0};  // The last picture the game showed

    check("scenario dictionary and ID limits",
          count == SCEN_COUNT && catalog && catalog == scenarioDictionary(NULL) &&
          !scenarioById(-1) && !scenarioById(SCEN_COUNT));
    if (count != SCEN_COUNT || !catalog) return;
    check("whole words select scenes regardless of case",
          scenarioForSentence("i attack the goblin", 1) == scenarioById(SCEN_BATTLE) &&
          scenarioForSentence("please heal me", 0) == scenarioById(SCEN_HEAL) &&
          scenarioForSentence("GOBLIN!", 5) == scenarioById(SCEN_DANGER) &&
          scenarioForSentence("Gold", 0) == scenarioById(SCEN_VICTORY));
    check("an action picks the scene even when a character is named",
          scenarioForSentence("move to the bees", 0) == scenarioById(SCEN_EXPLORE) &&
          scenarioForSentence("cast luma at goblin", 1) == scenarioById(SCEN_MYSTERY) &&
          scenarioForSentence("negotiate with goblin", 2) == scenarioById(SCEN_TALK));
    check("missing or unknown words never pick a scene",
          !scenarioForSentence("xyzzy", 1) && !scenarioForSentence("", 0) &&
          !scenarioForSentence("beetle", UINT_MAX) && !scenarioForSentence(NULL, 1));
    scenarioVideoShow(&memory, "xyzzy", 1);
    check("an unknown word cannot start a preview", !memory.available);
    memset(a, ' ', sizeof a);
    check("empty and missing scenes have distinct scores",
          scenarioCritic(a) == 40 && scenarioCritic(NULL) == -1);
    memset(b, '#', sizeof b);
    memset(blend, '#', sizeof blend);
    scenarioGenerate(NULL, 42, 0, b);
    scenarioGenerateBest(NULL, 42, 0, blend);
    check("missing scene templates clear the image",
          !memcmp(a, b, sizeof a) && !memcmp(a, blend, sizeof a));

    int ranked = 1;  // 1 means the game kept the best score each time
    // Try each scene in the list.
    for (int id = 0; id < count; id++) {
        // Check all three frames of this scene.
        for (int frame = 0; frame < 3; frame++) {
            int bestScore = -1;  // The highest score for this frame
            // Make all three pictures ourselves so we know which score should win.
            for (unsigned trial = 0; trial < 3; trial++) {
                scenarioGenerate(&catalog[id], 42u + trial * 7919u, frame, a);
                int score = scenarioCritic(a);  // The score for this picture
                if (score > bestScore) bestScore = score;
            }
            scenarioGenerateBest(&catalog[id], 42, frame, b);
            scenarioGenerateBest(&catalog[id], 42, frame, blend);
            if (scenarioCritic(b) != bestScore || memcmp(b, blend, sizeof b)) ranked = 0;
        }
    }
    check("all 24 scene frames rank reproducibly", ranked);
    memset(a, '#', sizeof a);
    memset(b, '.', sizeof b);
    scenarioMorph(a, b, 0, 3, blend);
    check("transition starts at the previous image", memcmp(blend, a, sizeof a) == 0);
    scenarioMorph(a, b, 1, 2, blend);
    check("intermediate marks blend both images",
          blend[0][0] == '=' && blend[SCEN_ROWS - 1][SCEN_COLS - 1] == '=');
    scenarioMorph(a, b, 1, 0, blend);
    check("zero steps use the target", memcmp(blend, b, sizeof b) == 0);
    scenarioMorph(a, b, 3, 3, blend);
    check("last step lands exactly on target", memcmp(blend, b, sizeof b) == 0);
    a[0][0] = '?';
    scenarioMorph(a, b, 1, 2, blend);
    check("unknown marks blend as blank cells", blend[0][0] == ' ');
    scenarioVideoShowById(&memory, -1, "heal", 1);
    check("unknown ID leaves scene memory alone", memory.available == 0);
    scenarioVideoShow(&memory, "attack", 1);
    scenarioGenerateBest(scenarioById(SCEN_BATTLE), hashWord("attack") + 17u, 2, a);
    check("general chat keeps the final scene", memory.available && !memcmp(memory.image, a, sizeof a));
    scenarioVideoShowById(&memory, SCEN_HEAL, "heal", 2);
    scenarioGenerateBest(scenarioById(SCEN_HEAL), hashWord("heal") + 34u, 2, b);
    check("NPC video updates the retained image", !memcmp(memory.image, b, sizeof b));
    scenarioVideoShow(&memory, "xyzzy", UINT_MAX);
    check("a rejected preview keeps the last picture",
          memory.available && !memcmp(memory.image, b, sizeof b));
}

// This reads the whole save file into a string.
static int readSaveText(char *text, size_t capacity) {
    FILE *file = openFixture("save.txt", "rb");  // Binary mode keeps the original line endings
    if (!file) return 0;
    // Leave the last byte free for the zero at the end of the string.
    size_t length = fread(text, 1, capacity - 1, file);
    int complete = fgetc(file) == EOF && !ferror(file);  // 1 means we read the whole file
    text[length] = '\0';
    return fclose(file) == 0 && complete;
}

// This finds the first line with the given tag and changes it or leaves it out.
static int replaceSaveLine(const char *snapshot, const char *tag, const char *line) {
    const char *begin = snapshot;  // Where this line starts
    size_t tagLength = strlen(tag);  // How many characters are in the tag
    while (strncmp(begin, tag, tagLength) != 0) {
        begin = strchr(begin, '\n');
        if (!begin) return 0;
        begin++;
    }
    const char *end = strchr(begin, '\n');  // Where the matching line ends
    if (!end) return 0;
    FILE *file = openFixture("save.txt", "wb");  // The copy we will try to load
    if (!file) return 0;
    size_t length = (size_t)(begin - snapshot);  // How many bytes come before this line

    // Keep the text on either side of the line we change.
    int wrote = fwrite(snapshot, 1, length, file) == length &&
                (!line || (fputs(line, file) >= 0 && fputs("\n", file) >= 0)) &&
                fputs(end + 1, file) >= 0;
    return fclose(file) == 0 && wrote;
}

// This writes the given number of bytes to a test save file.
static int writeSaveBytes(const char *data, size_t count) {
    // We can leave part of the save out or make the file too big.
    FILE *file = openFixture("save.txt", "wb");
    if (!file) return 0;
    int written = fwrite(data, 1, count, file) == count;  // 1 means we wrote every byte
    return fclose(file) == 0 && written;
}

// This checks that a bad save file leaves the current game alone.
static void testDamagedSaves(const char *snapshot) {
    // Each test changes one part of a good save.
    static const struct {
        const char *name;  // What is wrong with this save
        const char *tag;  // How to find the line
        const char *line;  // What to write in its place
    } cases[] = {  // The changes we try one at a time
        {"unsupported header", "player ", "BITSCENE 1\nplayer 3 4 77 1"},
        {"out-of-range position", "player ", "player 2147483647 4 77 1"},
        {"player in a wall", "player ", "player 13 3 77 1"},
        {"game over at zero health", "player ", "player 3 4 0 1"},
        {"health above maximum", "player ", "player 3 4 101 1"},
        {"inventory contradicts torch pickup", "player ", "player 3 4 77 0"},
        {"malformed signed integer", "player ", "player 3z 4 77 1"},
        {"short NPC record", "npc ", "npc 9 9 7 0 1 -1 0 1 1 0.5"},
        {"unsupported five-field NPC", "npc ", "npc 9 9 7 0 1"},
        {"living bee without health", "npc ", "npc 9 9 0 0 1 -1 0 1 1 0.5 1"},
        {"non-finite bee state", "npc ", "npc 9 9 7 0 1 -1 0 1 1 nan 1"},
        {"underflow in bee state", "npc ", "npc 9 9 7 0 1 -1 0 1 1 1e-999 1"},
        {"invalid bee movement", "npc ", "npc 9 9 7 0 1 -2 0 1 1 0.5 1"},
        {"relocated chest", "obj ", "obj 3 4 0"},
        {"invalid star frame", "star ", "star 10 8 1 3"},
        {"negative turn", "world ", "world -1 5"},
        {"excessive random state", "world ", "world 42 4294967296"},
        {"excessive history count", "history ", "history 11 2"},
        {"invalid history cursor", "history ", "history 2 3"},
        {"blank occupied history slot", "north", ""},
        {"control in command", "north", "n\033orth"},
        {"extended control in chat", "hello bee", "hi\233"},
        {"excessive chat count", "chat ", "chat 7"},
        {"hidden chat records", "chat ", "chat 0"},
        {"missing chat records", "chat ", "chat 5"},
        {"goblin health above maximum", "goblin-health ", "goblin-health 31 0"},
        {"missing goblin health value", "goblin-health ", "goblin-health 12"},
        {"duplicate health record", "goblin-health ", "goblin-health 12 0\ngoblin-health 12 0"},
        {"short scenario row", "++++", "gh"},
        {"invalid scenario pixel", "++++", "X+++++++++++++++++++++++++++++++++++++++"}
    };
    GameState live, before;  // The game and a copy from before we tried to load
    gameInit(&live);
    memcpy(&before, &live, sizeof live);

    // Use the same good save each time so one change cannot affect the next test.
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        char label[80];  // Which change this result is for
        snprintf(label, sizeof label, "reject save and keep state: %s", cases[i].name);
        check(label, replaceSaveLine(snapshot, cases[i].tag, cases[i].line) &&
              !loadGame(&live) && !memcmp(&before, &live, sizeof live));
    }
    size_t length = strlen(snapshot);  // The size of the file before we cut it short
    check("truncated last row preserves live state",
          length > 2 && writeSaveBytes(snapshot, length - 2) &&
          !loadGame(&live) && !memcmp(&before, &live, sizeof live));

    static const char oversized[16385] = {0};  // One byte over the file size limit
    check("oversized file preserves live state",
          writeSaveBytes(oversized, sizeof oversized) &&
          !loadGame(&live) && !memcmp(&before, &live, sizeof live));
}

// This checks that saving the game leaves an existing temporary file alone.
static int preservesExistingFile(const GameState *game) {
    const char *name = "save.txt.tmp.0";  // The first name the game tries
    FILE *file = openFixture(name, "wb");  // The file where we put the letter X
    if (!file) return 0;
    int wrote = fputs("X", file) >= 0;  // 1 means we wrote the X
    if (fclose(file) != 0 || !wrote) return 0;

    int saved = saveGame(game);  // 1 means the game could still save
    file = openFixture(name, "rb");
    if (!file) return 0;
    // The file should still contain just the X we put there.
    int unchanged = fgetc(file) == 'X' && fgetc(file) == EOF && !ferror(file);
    return fclose(file) == 0 && DeleteFileW(L"save.txt.tmp.0") && saved && unchanged;
}

// This checks what happens when the game finds a file or folder using a name it needs.
static void testFileErrors(const GameState *game) {
    GameState live;  // The game we try to load into
    gameInit(&live);
    check("existing temporary name is skipped without changes", preservesExistingFile(game));

    // Put a folder where the game expects its save file.
    int ready = DeleteFileW(L"save.txt") && CreateDirectoryW(L"save.txt", NULL);
    check("create a directory in place of a regular file", ready);
    if (!ready) return;
    int loaded = loadGame(&live);  // 0 means the game refused to load the folder
    int saved = saveGame(game);  // 0 means the game could not replace the folder
    check("failed load and replacement leave directory intact",
          RemoveDirectoryW(L"save.txt") && !loaded && !saved);
}

// This checks that a save includes what happened on the player's current space.
static void testPendingEncounters(void) {
    GameState game;  // The game we change for each encounter
    GameState loaded;  // The last game we loaded
    char fresh[8192];  // The save from the start of the game
    gameInit(&game);
    gameInit(&loaded);
    // Keep a copy of the new game before moving the player.
    int ready = saveGame(&game) && readSaveText(fresh, sizeof fresh);
    check("fresh game can be saved before collecting anything", ready);
    if (!ready) return;

    game.player.x = 30;
    game.player.y = 8;
    check("a player cannot stand on an uncollected torch",
          !saveGame(&game) && replaceSaveLine(fresh, "player ", "player 30 8 100 0") &&
          !loadGame(&loaded) && loaded.player.x == 2 && !loaded.player.torch);
    game.player.torch = 1;
    game.objects[2].alive = 0;
    check("a player can resume on the collected torch",
          saveGame(&game) && loadGame(&loaded) &&
          loaded.player.x == 30 && loaded.player.y == 8 &&
          loaded.player.torch && !loaded.objects[2].alive);
    game.player.x = 7;
    game.player.y = 4;
    check("an unopened chest blocks an inconsistent snapshot",
          !saveGame(&game) && replaceSaveLine(fresh, "player ", "player 7 4 100 0") &&
          !loadGame(&loaded) && loaded.player.x == 30 && loaded.player.torch);
    game.objects[0].alive = 0;
    check("a player can resume on an opened chest",
          saveGame(&game) && loadGame(&loaded) && !loaded.objects[0].alive);
    game.player.x = 20;
    game.player.y = 6;
    check("a goblin encounter must run before a save on its tile",
          !saveGame(&game) && replaceSaveLine(fresh, "player ", "player 20 6 100 0") &&
          !loadGame(&loaded) && loaded.player.x == 7 && !loaded.objects[0].alive);
    game.player.x = 15;
    game.player.y = 4;
    game.objects[11].alive = 0;
    check("a second preview can remain at an overlapping tile",
          saveGame(&game) && loadGame(&loaded) &&
          lookupObject(loaded.objects, loaded.objectCount, 15, 4) == &loaded.objects[7]);
}

// This checks that a saved fight keeps the damage and pays each health drop only once.
static void testCombatSave(void) {
    GameState game, loaded;  // The fight before and after a restart
    CombatResult hit;        // The result of attacking after loading
    gameInit(&game);
    gameInit(&loaded);
    game.player.health = 50;
    combatHit(&game, GOBLIN_DIALOGUE, 1, ACTION_LUMA);
    combatHit(&game, BEE_DIALOGUE, 2, ACTION_CHARM);
    combatHit(&game, BEE_DIALOGUE, 2, ACTION_ATTACK);
    check("save and resume two wounded opponents",
          saveGame(&game) && loadGame(&loaded) && loaded.player.health == 55 &&
          !loaded.objects[1].alive && loaded.objects[1].health == 15 &&
          loaded.swarm[2].alive && loaded.swarm[2].health == 15 &&
          loaded.randomState == game.randomState);
    hit = combatHit(&loaded, GOBLIN_DIALOGUE, 1, ACTION_LUMA);
    check("a resumed goblin fight still awards the drop",
          hit.recovered == 15 && loaded.player.health == 70 && !loaded.objects[1].health);
    hit = combatHit(&loaded, BEE_DIALOGUE, 2, ACTION_LUMA);
    check("a resumed bee fight still awards the drop",
          hit.recovered == 15 && loaded.player.health == 85 && !loaded.swarm[2].alive);
    check("reloading a victory cannot award either drop again",
          saveGame(&loaded) && loadGame(&game) && !game.objects[1].health &&
          !game.swarm[2].alive && !game.swarm[2].health &&
          !combatHit(&game, GOBLIN_DIALOGUE, 1, ACTION_ATTACK).damage &&
          !combatHit(&game, BEE_DIALOGUE, 2, ACTION_ATTACK).damage &&
          game.player.health == 85 && game.randomState == loaded.randomState);
}

// This checks that loading brings back the player's progress, even from older saves.
static void testPersistence(void) {
    GameState saved, loaded;  // The game we save and the game we load into
    char snapshot[8192], current[8192];  // The file before and after a failed save
    gameInit(&saved);
    gameInit(&loaded);
    check("missing file leaves player initialized", !loadGame(&loaded) && loaded.player.health == 100);
    check("null game arguments are rejected", !loadGame(NULL) && !saveGame(NULL));
    check("new game round trip without history or scenes",
          saveGame(&saved) && loadGame(&loaded) && !loaded.history.count && !loaded.scenario.available);

    saved.player.x = 3;
    saved.player.y = 4;
    saved.player.health = 77;
    saved.player.torch = 1;
    saved.objects[0].alive = 0;
    saved.objects[2].alive = 0;
    saved.objects[1].alive = 0;
    saved.objects[1].health = 12;
    saved.objects[3].alive = 0;
    saved.objects[3].health = 0;
    saved.swarm[0].x = 9;
    saved.swarm[0].y = 9;
    saved.swarm[0].dx = -1;
    saved.swarm[0].health = 7;
    saved.swarm[0].goal = GOAL_FLEE;
    saved.swarm[0].frame = 1;
    saved.swarm[0].state = 0.123456789f;
    saved.swarm[0].target = 0.876543211f;
    saved.swarm[1].alive = 0;
    saved.swarm[1].health = 0;
    saved.stars[0].x = 16;
    saved.stars[0].y = 5;
    saved.stars[0].vy = -1;
    saved.stars[0].frame = 2;
    saved.turn = 42;
    gameRandom(&saved);
    gameRandom(&saved);
    addHistory(&saved.history, "north");
    addHistory(&saved.history, "attack");
    chatLogLine(&saved.chat, "you", "hello bee");
    chatLogLine(&saved.chat, "bee", "Hello! I look after the hive.");
    saved.scenario.available = 1;
    memset(saved.scenario.image, '+', sizeof saved.scenario.image);

    check("write and restore played world", saveGame(&saved) && loadGame(&loaded));
    check("restore player and torch",
          loaded.player.x == 3 && loaded.player.y == 4 && loaded.player.health == 77 &&
          loaded.player.torch && !loaded.objects[2].alive);
    check("restore bee position, health, goal and frame",
          loaded.swarm[0].x == 9 && loaded.swarm[0].y == 9 && loaded.swarm[0].dx == -1 &&
          loaded.swarm[0].health == 7 && loaded.swarm[0].goal == GOAL_FLEE &&
          loaded.swarm[0].frame == 1);
    check("retain exact fractional movement", loaded.swarm[0].state == saved.swarm[0].state &&
          loaded.swarm[0].target == saved.swarm[0].target);
    check("retain defeated bee", !loaded.swarm[1].alive && !loaded.swarm[1].health);
    check("retain opened chest", loaded.objectCount == saved.objectCount &&
          !loaded.objects[0].alive && sameText(loaded.objects[0].word, "chest"));
    check("retain wounded and defeated goblins",
          loaded.objects[1].health == 12 && loaded.objects[3].health == 0);
    check("restore animated stars",
          loaded.stars[0].x == 16 && loaded.stars[0].y == 5 &&
          loaded.stars[0].vy == -1 && loaded.stars[0].frame == 2 &&
          !memcmp(loaded.stars[0].frames, saved.stars[0].frames, sizeof loaded.stars[0].frames));
    check("resume turn and next random draw",
          loaded.turn == 42 && loaded.randomState == saved.randomState &&
          gameRandom(&loaded) == gameRandom(&saved));
    check("restore commands in chronological order",
          sameText(historyAt(&loaded.history, 0), "north") &&
          sameText(historyAt(&loaded.history, 1), "attack") && !historyAt(&loaded.history, 2));
    check("restore recent speakers and messages",
          loaded.chat.count == 2 && sameText(loaded.chat.who[1], "bee") &&
          sameText(loaded.chat.text[0], "hello bee") &&
          sameText(loaded.chat.text[1], "Hello! I look after the hive."));
    check("restore previous scenario pixels",
          loaded.scenario.available &&
          !memcmp(loaded.scenario.image, saved.scenario.image, sizeof loaded.scenario.image));

    if (!readSaveText(snapshot, sizeof snapshot)) {
        check("read good snapshot for malformed-input cases", 0);
        return;
    }
    saved.player.health = 0;
    check("zero health cannot replace a saved game",
          !saveGame(&saved) && readSaveText(current, sizeof current) && sameText(current, snapshot));
    saved.player.health = 77;
    saved.player.x = 0;
    check("invalid write preserves existing file",
          !saveGame(&saved) && readSaveText(current, sizeof current) && sameText(current, snapshot));
    saved.player.x = 3;
    check("accept legacy six-place fractions",
          replaceSaveLine(snapshot, "npc ", "npc 9 9 7 0 1 -1 0 1 1 0.123457 0.876543") &&
          loadGame(&loaded) && loaded.swarm[0].state == 0.123457f &&
          loaded.swarm[0].target == 0.876543f);
    check("accept CRLF on a player record",
          replaceSaveLine(snapshot, "player ", "player 3 4 77 1\r") && loadGame(&loaded));

    check("older saves without goblin health use initial health",
          replaceSaveLine(snapshot, "goblin-health ", NULL) && loadGame(&loaded) &&
          loaded.objects[1].health == GOBLIN_MAX_HEALTH);
    FILE *legacy = openFixture("save.txt", "ab");  // Some older saves put goblin health last
    // Add both goblins' health at the end of the file.
    int appended = legacy && fputs("goblin-health 12 0\n", legacy) >= 0;
    if (legacy && fclose(legacy) != 0) appended = 0;
    check("older trailing goblin health restores both opponents",
          appended && loadGame(&loaded) && loaded.objects[1].health == 12 &&
          loaded.objects[3].health == 0);
    testDamagedSaves(snapshot);
    testPendingEncounters();
    testCombatSave();

    // Add ten more lines so both lists have to make room for new entries.
    for (int i = 0; i < HISTORY_CAPACITY; i++) {
        char command[32];  // The numbered command we also send in chat
        snprintf(command, sizeof command, "move %d", i);
        addHistory(&saved.history, command);
        chatLogLine(&saved.chat, "you", command);
    }
    saved.turn = UINT_MAX;
    saved.randomState = UINT32_MAX;
    saved.player.health = 1;
    saved.swarm[2].state = 0.99999994f;
    saved.swarm[2].target = 1.0f;
    saved.stars[0].vy = -ROWS;
    saved.scenario.image[0][0] = '@';
    saved.scenario.image[SCEN_ROWS - 1][SCEN_COLS - 1] = ' ';
    // The game has to save and load before we can check what it kept.
    int restored = saveGame(&saved) && loadGame(&loaded);
    check("wrapped history survives a save and reload", restored &&
          sameText(historyAt(&loaded.history, 0), "move 0") &&
          sameText(historyAt(&loaded.history, 9), "move 9"));
    check("both chat and history wrap in the same save",
          restored && loaded.history.next == 2 && loaded.chat.count == CHAT_RECENT_MAX &&
          sameText(loaded.chat.text[0], "move 4") && sameText(loaded.chat.text[5], "move 9"));
    check("motion limits and the final space survive together",
          restored && loaded.stars[0].vy == -ROWS && loaded.swarm[2].state == 0.99999994f &&
          loaded.swarm[2].target == 1.0f && loaded.scenario.image[0][0] == '@' &&
          loaded.scenario.image[SCEN_ROWS - 1][SCEN_COLS - 1] == ' ');
    check("one health point and maximum turn and seed resume",
          restored && loaded.turn == UINT_MAX && loaded.player.health == 1 &&
          loaded.randomState == UINT32_MAX && gameRandom(&loaded) == 15929 &&
          gameRandom(&loaded) == 4409);
    testFileErrors(&saved);
}

// This makes a new folder for the tests so they leave the player's files alone.
static int enterTestDirectory(wchar_t directory[MAX_PATH]) {
    wchar_t base[MAX_PATH];  // The temporary folder Windows uses
    DWORD size = GetTempPathW(MAX_PATH, base);  // The length of the folder path
    if (!size || size >= MAX_PATH - 48) return 0;
    if (size < 3 || base[1] != L':' || base[2] != L'\\') return 0;
    wchar_t drive[] = {base[0], L':', L'\\', L'\0'};  // The drive we check before making the folder
    if (GetDriveTypeW(drive) != DRIVE_FIXED) return 0;

    // If a folder already has this name, try another one.
    for (unsigned attempt = 0; attempt < 64; attempt++) {
        // Check that the full name fits before we create the folder.
        int length = swprintf(directory, MAX_PATH, L"%lsBitScene-%lu-%u",
                              base, GetCurrentProcessId(), attempt);
        if (length < 0 || length >= MAX_PATH) return 0;
        if (!CreateDirectoryW(directory, NULL)) {
            if (GetLastError() == ERROR_ALREADY_EXISTS) continue;
            return 0;
        }
        if (SetCurrentDirectoryW(directory)) return 1;
        RemoveDirectoryW(directory);
        return 0;
    }
    return 0;
}

// This checks a fresh fight for each attack. Charm heals before the opponent hits back.
static void testEnemyReplies(void) {
    static const int actions[] = {  // The six ways to land a hit
        ACTION_ATTACK, ACTION_SLASH, ACTION_STAB, ACTION_CHARM, ACTION_SPELL, ACTION_LUMA
    };
    GameState game;  // Start both fights at the same health and with the same first roll
    char label[80];  // Name the action if a check fails

    for (size_t i = 0; i < sizeof actions / sizeof actions[0]; i++) {
        int action = actions[i];  // The player's attack in both fights
        int gain = action == ACTION_CHARM ? 5 : 0;  // Only charm gives health on a nonfatal hit
        gameInit(&game);
        game.player.health = 60;
        CombatResult hit = combatHit(&game, BEE_DIALOGUE, 0, action);  // The player's hit
        uint32_t nextRoll = game.randomState;  // A sting or bite should not use an attack roll
        snprintf(label, sizeof label, "bee stings back after %s", actionById(action)->name);
        check(label, hit.damage > 0 && hit.remaining > 0 && hit.drained == gain &&
              game.player.health == 60 + gain && enemyAttack(&game, BEE_DIALOGUE, 0) == 5 &&
              game.player.health == 55 + gain && game.swarm[0].health == hit.remaining &&
              game.randomState == nextRoll && game.turn == 0);

        gameInit(&game);
        game.player.health = 60;
        hit = combatHit(&game, GOBLIN_DIALOGUE, 1, action);
        nextRoll = game.randomState;
        snprintf(label, sizeof label, "goblin bites back after %s", actionById(action)->name);
        check(label, hit.damage > 0 && hit.remaining > 0 && hit.drained == gain &&
              game.player.health == 60 + gain && enemyAttack(&game, GOBLIN_DIALOGUE, 1) == 10 &&
              game.player.health == 50 + gain && game.objects[1].health == hit.remaining &&
              game.randomState == nextRoll && game.turn == 0);
    }
}

// This checks who can attack and prevents a last hit from taking more health than is left.
static void testEnemyLimits(void) {
    GameState game, before;  // Compare the whole game when the attacker is invalid
    gameInit(&game);
    memcpy(&before, &game, sizeof game);
    check("a reply needs a game and a real attacker",
          !enemyAttack(NULL, BEE_DIALOGUE, 0) && !enemyAttack(&game, GENERAL_CHAT, 0) &&
          !enemyAttack(&game, (ChatKind)99, 1) && !enemyAttack(&game, GOBLIN_DIALOGUE, 0) &&
          !enemyAttack(&game, GOBLIN_DIALOGUE, 7));
    check("bad enemy numbers leave the game alone",
          !enemyAttack(&game, BEE_DIALOGUE, -1) && !enemyAttack(&game, BEE_DIALOGUE, NPC_COUNT) &&
          !enemyAttack(&game, GOBLIN_DIALOGUE, -1) &&
          !enemyAttack(&game, GOBLIN_DIALOGUE, game.objectCount) &&
          !memcmp(&game, &before, sizeof game));

    check("a bite uses the goblin's first encounter",
          game.objects[1].alive && enemyAttack(&game, GOBLIN_DIALOGUE, 1) == 10 &&
          !game.objects[1].alive && game.player.health == 90);
    game.turn++;
    game.player.torch = 1;
    check("a torch halves the next bite but not a bee sting",
          enemyAttack(&game, GOBLIN_DIALOGUE, 1) == 5 && game.player.health == 85 &&
          enemyAttack(&game, BEE_DIALOGUE, 0) == 5 && game.player.health == 80);

    game.player.health = 40;
    game.swarm[0].health = 5;
    game.objects[1].health = 15;
    check("a defeated bee cannot take back its charm or drop",
          combatHit(&game, BEE_DIALOGUE, 0, ACTION_CHARM).recovered == 15 &&
          !enemyAttack(&game, BEE_DIALOGUE, 0) && game.player.health == 60);
    check("a goblin defeated by Luna cannot bite back",
          combatHit(&game, GOBLIN_DIALOGUE, 1, ACTION_LUMA).recovered == 15 &&
          !enemyAttack(&game, GOBLIN_DIALOGUE, 1) && game.player.health == 75);
    game.swarm[1].alive = 0;
    game.swarm[2].health = 0;
    check("a sting needs both a living bee and positive health",
          !enemyAttack(&game, BEE_DIALOGUE, 1) && !enemyAttack(&game, BEE_DIALOGUE, 2) &&
          game.player.health == 75);

    gameInit(&game);
    game.player.health = 3;
    check("the last sting only takes the remaining three",
          enemyAttack(&game, BEE_DIALOGUE, 0) == 3 && !game.player.health);
    memcpy(&before, &game, sizeof game);
    check("no one attacks after the player runs out of health",
          !enemyAttack(&game, BEE_DIALOGUE, 1) && !enemyAttack(&game, GOBLIN_DIALOGUE, 1) &&
          !memcmp(&game, &before, sizeof game));
    game.player.health = 1;
    check("the last bite only takes the remaining one",
          enemyAttack(&game, GOBLIN_DIALOGUE, 1) == 1 && !game.player.health);
}

// This runs the tests in their own folder and reports how many passed.
int main(void) {
    wchar_t original[MAX_PATH], directory[MAX_PATH];  // The starting folder and the test folder
    checks = 0;
    failures = 0;
    // Keep the starting path so we can go back when the tests finish.
    DWORD size = GetCurrentDirectoryW(MAX_PATH, original);
    if (!size || size >= MAX_PATH) {
        fputs("Cannot record the launch directory.\n", stderr);
        return EXIT_FAILURE;
    }
    if (!enterTestDirectory(directory)) {
        fputs("Cannot create a fresh test folder on the local temporary drive.\n", stderr);
        return EXIT_FAILURE;
    }

    testPlayer();
    testCanvas();
    testRoutes();
    testGameStart();
    testTorchRoutes();
    testWords();
    testHistory();
    testCommandInput();
    testObjects();
    testGoblins();
    testSwarm();
    testBeeReach();
    testSprites();
    testBitmaps();
    testChatDictionary();
    testChatWords();
    testChatDeals();
    testChatReplies();
    testCombatTargets();
    testCombatHealth();
    testEnemyReplies();
    testEnemyLimits();
    testChat();
    testPanel();
    testActions();
    testScenarios();
    testPersistence();

    check("restore launch directory", SetCurrentDirectoryW(original));
    check("temporary test directory empty and removed", RemoveDirectoryW(directory));

    printf("%d/%d checks passed.\n", checks - failures, checks);
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

#endif

