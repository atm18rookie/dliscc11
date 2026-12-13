#define _POSIX_C_SOURCE 200809L

#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <string.h>
#include <unistd.h>
#include "canvasCode.h"
#include "gen.h"
#include "player.h"
#include "swarm.h"
#include "objectGame.h"
#include "dreamSprite.h"
#include "saveGame.h"
#include "actionAnimation.h"
#include "scenarioGame.h"

static int failures = 0;
static int checks = 0;

// This prints the result of one check and counts any failure.
static void check(const char *name, int ok) {
    checks++;
    printf("%-40s %s\n", name, ok ? "PASS" : "FAIL");
    if (!ok) failures++;
}

// This checks that the player can move and that health stays in range.
static void testPlayer(void) {
    Player player;
    int health = 99;
    playerInit(&player, 12, 3, 70);
    check("player initialization sets visible state",
          player.x == 12 && player.y == 3 && player.health == 70 &&
          player.torch == 0 && player.symbol == '@');
    playerMove(&player, 1, 0);
    check("player cannot pass through a pillar", player.x == 12 && player.y == 3);
    playerMove(&player, 0, 1);
    check("player can move to adjacent floor", player.x == 12 && player.y == 4);
    // Try large and negative health changes.
    healHealth(&health, INT_MAX);
    check("large heal saturates without overflow", health == 100);
    damageHealth(&health, -50);
    check("negative damage is ignored", health == 100);
    damageHealth(&health, INT_MAX);
    check("large damage saturates without overflow", health == 0);
    healHealth(&health, -50);
    check("negative healing is ignored", health == 0);
}

// This checks the first step on a route and what happens when a route is blocked.
static void testPathfinding(void) {
    int nextX = -9;
    int nextY = -9;
    check("BFS avoids pillar and uses the doorway",
          shortestPath(12, 3, 14, 3, &nextX, &nextY) == 6 &&
          nextX == 12 && nextY == 4);
    check("BFS returns current position for same tile",
          shortestPath(1, 1, 1, 1, &nextX, &nextY) == 0 &&
          nextX == 1 && nextY == 1);
    check("BFS handles an adjacent destination",
          shortestPath(1, 1, 2, 1, &nextX, &nextY) == 1 &&
          nextX == 2 && nextY == 1);
    check("BFS rejects wall endpoints",
          shortestPath(12, 3, 13, 3, &nextX, &nextY) == -1 &&
          nextX == 2 && nextY == 1);
    check("BFS rejects out-of-bounds endpoints",
          shortestPath(INT_MIN, 1, 2, 1, NULL, NULL) == -1 &&
          shortestPath(1, 1, COLS, ROWS, NULL, NULL) == -1);
    check("BFS can report distance without a next step",
          shortestPath(1, 1, 2, 2, NULL, NULL) == 2);
    check("floor pattern varies with the frame",
          floorChar(1, 1, 0) != floorChar(1, 1, 1));
}

// This checks that history keeps the ten latest commands in order.
static void testHistory(void) {
    CommandHistory history = {0};
    char entry[HISTORY_ENTRY_SIZE];
    int correctOrder = 1;
    check("empty history has no entry", historyAt(&history, 0) == NULL);
    // Add more than ten commands so the list has to wrap.
    for (int i = 0; i < 12; i++) {
        snprintf(entry, sizeof entry, "command %d", i);
        addHistory(&history, entry);
    }
    for (size_t i = 0; i < 10; i++) {
        const char *actual = historyAt(&history, i);
        snprintf(entry, sizeof entry, "command %zu", i + 2);
        if (actual == NULL || strcmp(entry, actual) != 0) correctOrder = 0;
    }
    check("history rolls over and recalls last ten in order",
          correctOrder && historyAt(&history, 10) == NULL);
    addHistory(&history, "");
    const char *last = historyAt(&history, 9);
    check("blank input does not displace history", last != NULL && strcmp(last, "command 11") == 0);
    memset(entry, 'n', sizeof entry - 1);
    entry[sizeof entry - 1] = '\0';
    addHistory(&history, entry);
    last = historyAt(&history, 9);
    check("history keeps the full length of an accepted command", last != NULL && strcmp(last, entry) == 0);
    printHistory(&history);
}

// This checks valid commands, bad input, and the end of the stream.
static void testCommandInput(void) {
    const char input[] = " \tW \r\n\nabcdefghijk\na\0b\n\033d\nq\nz";
    char line[8];
    FILE *file = tmpfile();
    if (file == NULL) {
        check("open a temporary command input stream", 0);
        return;
    }
    check("write command input fixture", fwrite(input, 1, sizeof input - 1, file) == sizeof input - 1);
    rewind(file);
    check("zero-sized input buffer is rejected", readInputLine(file, line, 0) == INPUT_INVALID);
    check("command reader trims whitespace and CRLF",
          readInputLine(file, line, sizeof line) == INPUT_OK && strcmp(line, "W") == 0);
    check("blank input line is distinct from EOF",
          readInputLine(file, line, sizeof line) == INPUT_OK && line[0] == '\0');
    check("oversized input line is rejected", readInputLine(file, line, sizeof line) == INPUT_INVALID);
    check("input with embedded NUL is rejected", readInputLine(file, line, sizeof line) == INPUT_INVALID);
    check("input with terminal escape control byte is rejected",
          readInputLine(file, line, sizeof line) == INPUT_INVALID);
    check("invalid lines do not consume the next command",
          readInputLine(file, line, sizeof line) == INPUT_OK && strcmp(line, "q") == 0);
    check("final command can omit trailing newline",
          readInputLine(file, line, sizeof line) == INPUT_OK && strcmp(line, "z") == 0);
    check("command reader reports end of stream", readInputLine(file, line, sizeof line) == INPUT_END);
    fclose(file);
}

// This checks that chat keeps the latest six messages for one game.
static void testChatState(void) {
    ChatState chat = {0};
    ChatState other = {0};
    char message[160];
    memset(message, 'x', sizeof message - 1);
    message[sizeof message - 1] = '\0';
    chatLogLine(&chat, "very long name", message);
    check("chat log bounds and terminates oversized fields",
          chat.count == 1 && chat.who[0][sizeof chat.who[0] - 1] == '\0' &&
          chat.text[0][sizeof chat.text[0] - 1] == '\0');
    for (size_t i = 0; i < 7; i++) {
        snprintf(message, sizeof message, "message %zu", i);
        chatLogLine(&chat, "you", message);
    }
    check("chat log retains the most recent six lines",
          chat.count == 6 && strcmp(chat.text[0], "message 1") == 0 &&
          strcmp(chat.text[5], "message 6") == 0);
    check("chat logs belong to individual games", other.count == 0);
}

// This writes test text to the save file.
static int writeSaveText(const char *text) {
    FILE *file = fopen("save.txt", "w");
    if (file == NULL) return 0;
    int wrote = fputs(text, file) >= 0;
    return fclose(file) == 0 && wrote;
}

// This reads the whole save into a test buffer.
static int readSaveText(char *text, size_t capacity) {
    FILE *file = fopen("save.txt", "r");
    if (file == NULL) return 0;
    size_t length = fread(text, 1, capacity - 1, file);
    int ended = fgetc(file) == EOF && !ferror(file);
    text[length] = '\0';
    return fclose(file) == 0 && ended;
}

// This replaces one line so we can test a damaged save.
static int replaceSaveLine(const char *snapshot, const char *tag, const char *line) {
    const char *begin = snapshot;
    size_t tagLength = strlen(tag);
    while (strncmp(begin, tag, tagLength) != 0) {
        begin = strchr(begin, '\n');
        if (begin == NULL) return 0;
        begin++;
    }
    const char *end = strchr(begin, '\n');
    if (end == NULL) return 0;
    FILE *file = fopen("save.txt", "w");
    if (file == NULL) return 0;
    size_t prefixLength = (size_t)(begin - snapshot);
    int wrote = fwrite(snapshot, 1, prefixLength, file) == prefixLength &&
                fputs(line, file) >= 0 && fputs(end, file) >= 0;
    return fclose(file) == 0 && wrote;
}

// This writes the older save format to check how the loader handles it.
static int writeLegacySave(const GameState *game) {
    FILE *file = fopen("save.txt", "w");
    if (file == NULL) return 0;
    fprintf(file, "player %d %d %d %d\n", game->player.x, game->player.y,
            game->player.health, game->player.torch);
    for (int i = 0; i < NPC_COUNT; i++) {
        const Npc *bee = &game->swarm[i];
        fprintf(file, "npc %d %d %d %d %d\n", bee->x, bee->y, bee->health,
                bee->mood, bee->alive);
    }
    for (int i = 0; i < game->objectCount; i++) {
        const Dictionary3D *object = &game->objects[i];
        fprintf(file, "obj %d %d %d\n", object->x, object->y, object->alive);
    }
    int wrote = !ferror(file);
    return fclose(file) == 0 && wrote;
}

// This checks that a save restores the game and a bad save leaves it alone.
static void testPersistence(void) {
    char directory[] = "/tmp/bitscene-tests-XXXXXX";
    char snapshot[8192] = "";
    char fileContents[8192];
    // Use a separate folder so these checks leave existing saves alone.
    int originalDir = open(".", O_RDONLY);
    if (originalDir == -1) {
        check("open original working directory", 0);
        return;
    }
    if (mkdtemp(directory) == NULL) {
        check("create isolated save test directory", 0);
        close(originalDir);
        return;
    }
    if (chdir(directory) != 0) {
        check("enter isolated save test directory", 0);
        close(originalDir);
        rmdir(directory);
        return;
    }

    GameState saved;
    GameState loaded;
    GameState before;
    gameInit(&saved);
    gameInit(&loaded);
    check("loading a missing file leaves game initialized",
          loadGame(&loaded) == 0 && loaded.player.health == 100);
    // Change several game values so the load has something to restore.
    saved.player.x = 3;
    saved.player.y = 4;
    saved.player.health = 77;
    saved.player.torch = 1;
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
    saved.objects[0].alive = 0;
    saved.stars[0].x = 16;
    saved.stars[0].y = 5;
    saved.stars[0].vy = -1;
    saved.stars[0].frame = 2;
    saved.turn = 42;
    gameRandom(&saved);
    gameRandom(&saved);
    addHistory(&saved.history, "north");
    addHistory(&saved.history, "attack");
    chatLogLine(&saved.chat, "you", "hello world");
    chatLogLine(&saved.chat, "bot", "hello again");
    saved.scenario.available = 1;
    memset(saved.scenario.image, '+', sizeof saved.scenario.image);

    check("save file written", saveGame(&saved) == 1);
    check("load reads the file back", loadGame(&loaded) == 1);
    check("load restores player", loaded.player.x == 3 && loaded.player.y == 4 &&
          loaded.player.health == 77 && loaded.player.torch == 1);
    check("load restores bee position, goal and motion",
          loaded.swarm[0].x == 9 && loaded.swarm[0].y == 9 &&
          loaded.swarm[0].dx == -1 && loaded.swarm[0].health == 7 &&
          loaded.swarm[0].goal == GOAL_FLEE && loaded.swarm[0].frame == 1);
    check("load preserves exact bee movement floats",
          loaded.swarm[0].state == saved.swarm[0].state &&
          loaded.swarm[0].target == saved.swarm[0].target);
    check("load preserves defeated bees", loaded.swarm[1].alive == 0 && loaded.swarm[1].health == 0);
    check("load restores consumed objects",
          loaded.objectCount == saved.objectCount && loaded.objects[0].alive == 0 &&
          strcmp(loaded.objects[0].word, "chest") == 0);
    check("load restores animated stars",
          loaded.stars[0].x == 16 && loaded.stars[0].y == 5 &&
          loaded.stars[0].vy == -1 && loaded.stars[0].frame == 2 &&
          memcmp(loaded.stars[0].frames, saved.stars[0].frames, sizeof loaded.stars[0].frames) == 0);
    check("load restores the turn and next random draw",
          loaded.turn == 42 && loaded.randomState == saved.randomState &&
          gameRandom(&loaded) == gameRandom(&saved));
    const char *first = historyAt(&loaded.history, 0);
    const char *second = historyAt(&loaded.history, 1);
    check("load restores command history",
          first != NULL && second != NULL && strcmp(first, "north") == 0 &&
          strcmp(second, "attack") == 0 && historyAt(&loaded.history, 2) == NULL);
    check("load restores the chat transcript",
          loaded.chat.count == 2 && strcmp(loaded.chat.who[1], "bot") == 0 &&
          strcmp(loaded.chat.text[0], "hello world") == 0);
    check("load restores the prior scenario image",
          loaded.scenario.available &&
          memcmp(loaded.scenario.image, saved.scenario.image, sizeof loaded.scenario.image) == 0);

    // Keep a good copy before trying older formats and damaged records.
    check("read successful save for failure fixtures", readSaveText(snapshot, sizeof snapshot));
    check("complete plain-text save accepts earlier six-place npc floats",
          replaceSaveLine(snapshot, "npc ", "npc 9 9 7 0 1 -1 0 1 1 0.123457 0.876543") &&
          loadGame(&loaded) == 1 && loaded.swarm[0].state == 0.123457f &&
          loaded.swarm[0].target == 0.876543f);
    check("restore original snapshot for write failure test", writeSaveText(snapshot));
    saved.player.x = 0;
    check("invalid new snapshot preserves the existing file",
          saveGame(&saved) == 0 && readSaveText(fileContents, sizeof fileContents) &&
          strcmp(fileContents, snapshot) == 0);
    saved.player.x = 3;
    memcpy(&before, &loaded, sizeof before);
    check("truncated npc record leaves live state intact",
          writeSaveText("player 10 5 1 1\nnpc 8 5 30 0 1 0 0 3 0 0.25\n") &&
          loadGame(&loaded) == 0 && memcmp(&before, &loaded, sizeof loaded) == 0);
    size_t snapshotLength = strlen(snapshot);
    if (snapshotLength > 2) {
        memcpy(fileContents, snapshot, snapshotLength + 1);
        fileContents[snapshotLength - 2] = '\0';
    }
    check("truncated final scenario row leaves live state intact",
          snapshotLength > 2 && writeSaveText(fileContents) &&
          loadGame(&loaded) == 0 && memcmp(&before, &loaded, sizeof loaded) == 0);
    int prefixedLength = snprintf(fileContents, sizeof fileContents, "BITSCENE 1\n%s", snapshot);
    check("unsupported BITSCENE 1 header leaves live state intact",
          prefixedLength >= 0 && (size_t)prefixedLength < sizeof fileContents &&
          writeSaveText(fileContents) &&
          loadGame(&loaded) == 0 && memcmp(&before, &loaded, sizeof loaded) == 0);
    check("invalid coordinate rejects the entire snapshot",
          replaceSaveLine(snapshot, "player ", "player 2147483647 4 77 1") &&
          loadGame(&loaded) == 0 && memcmp(&before, &loaded, sizeof loaded) == 0);
    check("invalid history size leaves live state intact",
          replaceSaveLine(snapshot, "history ", "history 11 2") &&
          loadGame(&loaded) == 0 && memcmp(&before, &loaded, sizeof loaded) == 0);
    check("malformed scenario payload leaves live state intact",
          replaceSaveLine(snapshot, "++++", "gh") &&
          loadGame(&loaded) == 0 && memcmp(&before, &loaded, sizeof loaded) == 0);
    check("unsupported five-field npc save leaves live state intact",
          writeLegacySave(&saved) &&
          loadGame(&loaded) == 0 && memcmp(&before, &loaded, sizeof loaded) == 0);
    // Put a directory at the save path to make replacement fail.
    check("create directory in place of save file",
          remove("save.txt") == 0 && mkdir("save.txt", 0700) == 0);
    check("failed save leaves existing target intact",
          saveGame(&saved) == 0 && rmdir("save.txt") == 0);
    check("remove temporary chat transcript", remove("chatlog.txt") == 0);
    check("return to original working directory", fchdir(originalDir) == 0);
    close(originalDir);
    check("failed save leaves no temporary file", rmdir(directory) == 0);
}

// This runs the main checks for the map, characters, and animations.
static void runTests(void) {
    char grid[ROWS][COLS];
    ChatState chat = {0};
    ScenarioMemory scenario = {0};

    // Start with the canvas edges and the brightness range.
    wipeCanvas(grid);
    stampChar(grid, ROWS - 1, COLS - 1, '@');
    check("stamp at last square works", grid[ROWS - 1][COLS - 1] == '@');
    stampChar(grid, -1, -1, 'X');
    check("stamp at -1,-1 refused (boundary)", grid[0][0] == ' ');
    stampChar(grid, ROWS, COLS, 'X');
    check("stamp at ROWS,COLS refused (invalid)", grid[ROWS - 1][COLS - 1] == '@');

    check("intensity 0 -> '@'", intensityToChar(0) == '@');
    check("intensity 255 -> ' '", intensityToChar(255) == ' ');
    check("intensity -50 clamped (invalid)", intensityToChar(-50) == '@');
    check("intensity 999 clamped (invalid)", intensityToChar(999) == ' ');

    {
        int hp = 30;
        damageHealth(&hp, 10);
        check("damage via pointer: 30 -> 20", hp == 20);
        damageHealth(&hp, 50);
        check("damage clamps at 0 (boundary)", hp == 0);
        healHealth(&hp, 200);
        check("heal clamps at 100 (invalid)", hp == 100);
    }

    // Check the walls and make sure every floor tile can be reached.
    check("corner (0,0) is wall", isWall(0, 0) == 1);
    check("corner (COLS-1,ROWS-1) is wall", isWall(COLS - 1, ROWS - 1) == 1);
    check("(5,5) is floor", isWall(5, 5) == 0);
    check("pillar column keeps pillars", isWall(13, 3) == 1);
    check("doorway at (13,5) is floor", isWall(13, 5) == 0);
    {
        int connected = 1;
        for (int x = 1; x < COLS - 1 && connected; x++)
            for (int y = 1; y < ROWS - 1 && connected; y++)
                if (!isWall(x, y) && shortestPath(2, 2, x, y, NULL, NULL) < 0)
                    connected = 0;
        check("all floor tiles are reachable from the starting tile", connected);
    }

    testPathfinding();
    testPlayer();

    check("hash deterministic", hashWord("bee") == hashWord("bee"));
    check("hash differs per word", hashWord("bee") != hashWord("ant"));

    // Use a fresh dictionary to check where objects appear and can be picked up.
    {
        Dictionary3D dict[DICT_MAX];
        int count = 0, i;
        initDictionary(dict, &count);
        check("dictionary fills its capacity", count == DICT_MAX);
        for (i = 0; i < count; i++) {
            Dictionary3D *hit = lookupObject(dict, count, dict[i].x, dict[i].y);
            if (i == 0) check("lookup finds object at its x,y", hit != NULL);
        }
        check("lookup returns NULL off-object", lookupObject(dict, count, 1, 1) == NULL);
        check("chest encounter spans its visible footprint", lookupObject(dict, count, 7, 4) == &dict[0]);
        check("wall is excluded from goblin footprint", lookupObject(dict, count, 13, 9) == NULL);
        wipeCanvas(grid);
        stampObject(grid, &dict[0]);
        check("chest stamps its full footprint", grid[3][6] == '#' && grid[4][7] == '#');
        stampObject(grid, &dict[3]);
        check("goblin stamps visible floor only", grid[9][12] == 'g' && grid[9][13] == ' ');
        dict[0].alive = 0;
        check("collected object cannot trigger again", lookupObject(dict, count, 6, 3) == NULL);
        wipeCanvas(grid);
        stampObject(grid, &dict[0]);
        check("open chest stays visible across its footprint",
              grid[3][6] == '(' && grid[3][7] == ')' &&
              grid[4][6] == '(' && grid[4][7] == ')');
        stampObject(grid, &dict[2]);
        check("torch starts as a pickup", grid[8][30] == 't');
        dict[2].alive = 0;
        wipeCanvas(grid);
        stampObject(grid, &dict[2]);
        check("collected torch keeps its t marker without another pickup",
              grid[8][30] == 't' && lookupObject(dict, count, 30, 8) == NULL);
    }

    // Try different bee moods and distances before checking how they move.
    {
        Npc b;
        npcInit(&b, 10, 10, 0);

        check("close player -> GOAL_CHASE",
              npcChooseGoal(&b, 12, 10, 0) == GOAL_CHASE);

        check("torch nearby -> GOAL_FLEE",
              npcChooseGoal(&b, 12, 10, 1) == GOAL_FLEE);

        b.health = 10;
        check("hurt bee -> GOAL_FLEE",
              npcChooseGoal(&b, 12, 10, 0) == GOAL_FLEE);
        b.health = 30;

        b.mood = 1;
        check("mid-range player, coward -> GOAL_GUARD",
              npcChooseGoal(&b, 18, 10, 0) == GOAL_GUARD);

        b.mood = 2;
        check("far player, wanderer -> GOAL_WANDER",
              npcChooseGoal(&b, 35, 10, 0) == GOAL_WANDER);

        npcThink(&b, 35, 10, 0);
        check("talk is deterministic",
              npcTalk(&b, 7) == npcTalk(&b, 7));
        check("talk never returns NULL", npcTalk(&b, 0) != NULL);
        check("goal has a name", npcGoalName(GOAL_CHASE) != NULL);
        npcInit(&b, 12, 3, 0);
        npcThink(&b, 14, 3, 0);
        npcMove(&b);
        check("chasing bee takes cardinal detour", b.x == 12 && b.y == 4);
        npcInit(&b, 30, 8, 0);
        b.state = 0.5f;
        npcThink(&b, 30, 8, 1);
        npcMove(&b);
        check("fleeing bee leaves a shared tile", b.goal == GOAL_FLEE &&
              (b.x != 30 || b.y != 8) && !isWall(b.x, b.y));
        npcInit(&b, 12, 3, 0);
        b.state = 0.5f;
        npcThink(&b, 11, 3, 1);
        npcMove(&b);
        check("fleeing bee finds a retreat around a wall", b.goal == GOAL_FLEE &&
              b.x == 12 && b.y != 3 && !isWall(b.x, b.y));
        {
            Npc swarm[3];
            npcInit(&swarm[0], 8, 8, 0);
            npcInit(&swarm[1], 9, 9, 0);
            npcInit(&swarm[2], 8, 7, 0);
            swarm[2].alive = 0;
            check("adjacency includes diagonal living bees",
                  npcCountAdjacent(swarm, 3, 8, 8) == 2);
        }
        check("distant bee uses far symbol", npcSymbol(&b, 35, 10) == ':');
    }

    // Check that a sprite repeats with the same seed and bounces off the floor.
    {
        Sprite sp;
        char r1[3][6], r2[3][6];
        int sc;

        genSprite(42, r1);
        genSprite(42, r2);
        check("sprite generator deterministic", strcmp(r1[0], r2[0]) == 0 && strcmp(r1[2], r2[2]) == 0);
        check("sprite is mirror symmetric", r1[1][0] == r1[1][4] && r1[0][1] == r1[0][3]);
        genSprite(7, r2);
        check("different seed = different bitmap", strcmp(r1[0], r2[0]) != 0 || strcmp(r1[1], r2[1]) != 0);

        sc = criticScore(r1);
        check("critic score in range 0..12", sc >= 0 && sc <= 12);

        spriteInit(&sp, 99, 10);
        sp.y = ROWS - 3;
        sp.vy = 3;
        spritePhysics(&sp);
        wipeCanvas(grid);
        stampSprite(grid, &sp, sp.x, sp.y);
        int drawn = 0;
        for (int row = 0; row < ROWS; row++)
            for (int col = 0; col < COLS; col++)
                if (grid[row][col] != ' ') drawn++;
        check("near sprite is drawn", drawn > 1);
        check("physics: floor bounce flips speed up", sp.vy < 0);

        // Try a few general chat topics and a message with no match.
        check("chat routes 'torch' to torch topic", strstr(chatBot("where is the torch?"), "torch") != NULL);
        check("chat routes 'hello' to greeting", strstr(chatBot("hello there"), "hello") != NULL);
        check("chat routes 'goblin' to goblin topic", strstr(chatBot("is the goblin nice"), "goblin") != NULL);
        check("chat is deterministic", chatBot("tell me about the bees") == chatBot("tell me about the bees"));
        check("chat survives gibberish (fallback)", chatBot("zzzqqq") != NULL);

        check("tracer: torch sentence -> topic 0", chatBotTopic("where is the torch?") == 0);
        check("tracer: goblin sentence -> topic 3", chatBotTopic("is the goblin nice") == 3);
        check("tracer: gibberish -> -1 (honest)", chatBotTopic("zzzqqq") == -1);
        dreamPicture("test the dream picture");
    }

    // Run the separate checks for input, history, chat, and saving.
    testHistory();
    testCommandInput();
    testChatState();
    testPersistence();

    // Check bee replies and print a sample panel.
    {
        Npc bee;
        const char *r;
        npcInit(&bee, 5, 5, 0);
        r = npcReply(&bee, "i have a torch", 3);
        check("npc panics at torch talk", strstr(r, "torch") != NULL || strstr(r, "fire") != NULL);
        check("npc normal reply never NULL", npcReply(&bee, "nice weather", 3) != NULL);
        check("npc reply deterministic", npcReply(&bee, "hello bee", 4) == npcReply(&bee, "hello bee", 4));
        check("Torch reply is contained and handles max turn",
              npcReply(&bee, "TORCH", UINT_MAX) != NULL);
        check("mood has a name", npcMoodName(0) != NULL && npcMoodName(2) != NULL);
        check("angry mood named", strcmp(npcMoodName(0), "angry") == 0);
        panelTop("SMOKE"); panelLine("panel line test"); panelBot();
        chatLogLine(&chat, "test", "chat log write test");
        chatShowRecent(&chat);
        chatBotShow("hello");
    }

    // Check the still picture made from the words.
    {
        char b1[5][12], b2[5][12], b3[5][12];
        int i, stars = 0;
        wordBitmap("hello bee", b1);
        wordBitmap("hello bee", b2);
        wordBitmap("torch torch", b3);
        check("word bitmap deterministic", memcmp(b1, b2, sizeof b1) == 0);
        check("word bitmap changes per sentence", memcmp(b1, b3, sizeof b1) != 0);
        check("word bitmap rows sealed", strlen(b1[0]) == 11 && strlen(b1[4]) == 11);
        for (i = 0; i < 5; i++) {
            const char *p;
            for (p = b1[i]; *p != '\0'; p++)
                if (*p == '*') stars++;
        }
        check("word bitmap has stars", stars > 0);
        check("bitmap object has a name", wordBitmapName("hello bee") != NULL);
        check("bitmap object name deterministic", wordBitmapName("hello bee") == wordBitmapName("hello bee"));
        wordBitmapShow("hello bee");
    }

    // Compare one video frame with a later frame and a different sentence.
    {
        char f0a[5][12], f0b[5][12], f1[5][12], other[5][12];
        int i, valid = 1, ink = 0;
        wordBitmapFrame("hello bee", 0, f0a);
        wordBitmapFrame("hello bee", 0, f0b);
        wordBitmapFrame("hello bee", 1, f1);
        wordBitmapFrame("torch torch", 0, other);
        check("video frame deterministic", memcmp(f0a, f0b, sizeof f0a) == 0);
        check("video frame moves over time", memcmp(f0a, f1, sizeof f0a) != 0);
        check("video sentence changes frame", memcmp(f0a, other, sizeof f0a) != 0);
        check("video frame rows sealed", strlen(f0a[0]) == 11 && strlen(f0a[4]) == 11);
        for (i = 0; i < 5; i++) {
            const char *p;
            for (p = f0a[i]; *p != '\0'; p++) {
                if (*p != '*' && *p != '+' && *p != '.' && *p != ' ') valid = 0;
                if (*p != ' ') ink++;
            }
        }
        check("video pixels use text palette", valid == 1);
        check("video frame has visible ink", ink > 0);
        chatVideoShow(&chat);
    }

    // Check the action templates and where their molds appear on the map.
    {
        int count = -1;
        Dictionary3D molds[DICT_MAX];
        int dcount = 0, i, r, c, moldsOk = 1;
        const Action3D *adict = actionDictionary(&count);
        const Action3D *beeEncounter = actionById(ACTION_BEE_ENCOUNTER);
        const Action3D *beeTalk = actionById(ACTION_BEE_TALK);
        check("action dictionary has the declared number of templates", count == ACTION_COUNT);
        check("bee encounter template has its own action id",
              beeEncounter != NULL && beeEncounter->id == ACTION_BEE_ENCOUNTER &&
              strcmp(beeEncounter->name, "bee encounter") == 0);
        check("bee talk template has its own action id",
              beeTalk != NULL && beeTalk->id == ACTION_BEE_TALK &&
              strcmp(beeTalk->name, "bee talk") == 0);
        initDictionary(molds, &dcount);
        for (i = 4; i < dcount && moldsOk; i++)
            for (r = 0; r < molds[i].height && moldsOk; r++)
                for (c = 0; c < molds[i].width && moldsOk; c++)
                    if (isWall(molds[i].x + c, molds[i].y + r)) moldsOk = 0;
        check("action molds stand on floor", moldsOk == 1);
        check("action id fence refuses outside ids",
              actionById(-1) == NULL && actionById(ACTION_COUNT) == NULL);
        check("combat picker deterministic",
              actionChooseCombat("player attack", 0) == actionChooseCombat("player attack", 0));
        check("combat picker stays slash/stab",
              actionChooseCombat("player attack", 0) == ACTION_SLASH ||
              actionChooseCombat("player attack", 0) == ACTION_STAB);
        check("sentence maps to action templates",
              actionForSentence("please slash", 0) == ACTION_SLASH &&
              actionForSentence("bee sting", 0) == ACTION_STING &&
              actionForSentence("nice weather", 0) == -1);
        check("action reply deterministic",
              actionReply(ACTION_STING, 2) == actionReply(ACTION_STING, 2));
        actionShow(ACTION_SLASH, 0);
        check("action lookup names the same dictionary entry",
              actionById(ACTION_SLASH) == &adict[ACTION_SLASH]);
        check("action scoring depends on seed",
              actionLiquidScore(adict, 42, 1) != actionLiquidScore(adict, 43, 1));
        check("missing action and sentence are handled",
              actionLiquidScore(NULL, 42, 1) == -1 && actionForSentence(NULL, 0) == -1);
        check("action choice returns a defined entry", actionById(actionChoose("slash", 1)) != NULL);
    }

    // Check how a sentence picks a scene and how the picture changes.
    {
        int scount = -1, ok;
        char a[SCEN_ROWS][SCEN_COLS], b[SCEN_ROWS][SCEN_COLS];
        char m[SCEN_ROWS][SCEN_COLS];
        const Scenario3D *sd = scenarioDictionary(&scount);
        check("scenario dictionary has 8 templates", scount == SCEN_COUNT);
        check("scenario id fence refuses outside ids",
              scenarioById(-1) == NULL && scenarioById(SCEN_COUNT) == NULL);
        check("keywords pick the matching scenario",
              scenarioForSentence("i attack the goblin", 1)->id == SCEN_BATTLE &&
              scenarioForSentence("please heal me", 1)->id == SCEN_HEAL);
        check("unmatched words still get a scenario (adaptive)",
              scenarioForSentence("xyzzy nothing matches", 1) != NULL);
        memset(a, ' ', sizeof a);
        check("scenario critic scores an empty image", scenarioCritic(a) == 40);
        scenarioGenerate(sd, hashWord("hello there"), 0, a);
        int initialScore = scenarioCritic(a);
        scenarioGenerateBest(sd, hashWord("hello there"), 0, a);
        check("scenario ranking keeps a highest scoring candidate",
              scenarioCritic(a) >= initialScore);
        scenarioGenerateBest(sd, hashWord("hello there"), 0, b);
        ok = memcmp(a, b, sizeof a) == 0;
        check("scenario generator deterministic", ok);
        memset(a, '#', sizeof a);
        memset(b, '.', sizeof b);
        scenarioMorph(a, b, 0, 3, m);
        check("scenario transition starts at the previous image", memcmp(m, a, sizeof m) == 0);
        scenarioMorph(a, b, 1, 0, m);
        check("zero-step transition uses target directly", memcmp(m, b, sizeof m) == 0);
        scenarioMorph(a, b, 3, 3, m);
        ok = memcmp(m, b, sizeof m) == 0;
        check("liquid morph lands exactly on target", ok);
        scenarioVideoShow(&scenario, "the goblin attacks", 1);
    }

    printCanvas(grid);
}

// This runs the suite in a temporary folder and reports the final result.
int main(void) {
    char directory[] = "/tmp/bitscene-suite-XXXXXX";
    int originalDir = open(".", O_RDONLY);

    if (originalDir == -1) {
        perror("open test launch directory");
        return 1;
    }
    if (mkdtemp(directory) == NULL) {
        perror("create test directory");
        close(originalDir);
        return 1;
    }
    if (chdir(directory) != 0) {
        perror("enter test directory");
        close(originalDir);
        rmdir(directory);
        return 1;
    }

    runTests();
    check("remove test chat transcript", remove("chatlog.txt") == 0);
    check("restore test launch directory", fchdir(originalDir) == 0);
    close(originalDir);
    check("remove isolated test directory", rmdir(directory) == 0);

    printf("%d/%d checks passed.\n", checks - failures, checks);
    return failures == 0 ? 0 : 1;
}
