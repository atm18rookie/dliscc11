#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "actionAnimation.h"
#include "canvasCode.h"
#include "gen.h"
#include "saveGame.h"

// These sizes leave room for the health bar and the status text around it.
enum { HEALTH_BAR_WIDTH = 20, HUD_LINE_SIZE = 48 };

// This keeps the chest and torch handy for the map and the status display.
typedef struct Landmarks {
    const Dictionary3D *chest;
    const Dictionary3D *torch;
} Landmarks;

// This finds the chest and torch records so we can show their current state.
static Landmarks gameLandmarks(const GameState *game) {
    Landmarks landmarks = {NULL, NULL};

    for (int i = 0; i < game->objectCount; i++) {
        const Dictionary3D *object = &game->objects[i];
        if (strcmp(object->word, "chest") == 0)
            landmarks.chest = object;
        else if (strcmp(object->word, "torch") == 0)
            landmarks.torch = object;
    }
    return landmarks;
}

// This makes a health bar with one slot for every five points of health.
static void formatHealthBar(int health, char line[HUD_LINE_SIZE]) {
    char bar[HEALTH_BAR_WIDTH + 1];
    // Round up so a player with one point of health still sees one filled slot.
    int filled = (health + 4) / 5;

    for (int i = 0; i < HEALTH_BAR_WIDTH; i++)
        bar[i] = i < filled ? '#' : '.';
    bar[HEALTH_BAR_WIDTH] = '\0';
    snprintf(line, HUD_LINE_SIZE, "Health [%s] %d/100", bar, health);
}

// This shows the goblins, player health, chest and torch above the prompt.
static void showHud(const GameState *game) {
    Landmarks landmarks = gameLandmarks(game);
    char health[HUD_LINE_SIZE];
    int goblin = 0;

    for (int i = 0; i < game->objectCount; i++) {
        const Dictionary3D *object = &game->objects[i];
        if (objectIsGoblin(object))
            printf("Goblin %d: %s\n", ++goblin,
                   object->health == 0 ? "defeated" :
                   object->alive ? "waiting" : "encountered");
    }
    formatHealthBar(game->player.health, health);
    puts(health);
    if (landmarks.chest != NULL) {
        const Dictionary3D *chest = landmarks.chest;
        printf("Chest: %s\n", chest->alive ? "closed" : "open");
    }
    if (landmarks.torch != NULL) {
        const Dictionary3D *torch = landmarks.torch;
        printf("t Torch: %s\n", torch->alive ? "available" : "collected");
    }
}

// This prints the prompt and makes sure it appears before we wait for input.
static void showPrompt(const GameState *game, const char *prompt) {
    putchar('\n');
    showHud(game);
    fputs(prompt, stdout);
    fflush(stdout);
}

// This plays an action with the current health, items and any line someone says.
static void playScene(const GameState *game, int action, const char *speaker,
                      const char *line, char opponent) {
    Landmarks landmarks = gameLandmarks(game);
    char health[HUD_LINE_SIZE], items[HUD_LINE_SIZE];

    formatHealthBar(game->player.health, health);
    snprintf(items, sizeof items, "Chest %s | t Torch %s",
             landmarks.chest != NULL && !landmarks.chest->alive ? "open" : "closed",
             landmarks.torch != NULL && !landmarks.torch->alive ? "collected" : "available");
    const ActionScene scene = {
        .speaker = speaker, .line = line, .health = health, .items = items, .opponent = opponent
    };
    actionPlayScene(action, game->turn, &scene);
}

// This keeps track of who was nearby when we checked for encounters.
typedef struct EncounterView {
    // Each bee gets one bit so we can spot a bee that just came into range.
    unsigned nearbyBees;
    // These indexes are -1 when there is no bee or goblin in reach.
    int nearestBee;
    int goblin;
} EncounterView;

// This finds the nearest living bee and a goblin the player can reach.
static EncounterView gameEncounterView(const GameState *game) {
    const Player *player = &game->player;
    // Four tiles squared is 16, so we can compare distances without a square root.
    const int rangeSquared = 16;
    int nearestDistanceSquared = rangeSquared + 1;
    EncounterView view = {
        .nearestBee = -1,
        .goblin = goblinInReach(game->objects, game->objectCount, player->x, player->y)
    };

    for (int index = 0; index < NPC_COUNT; index++) {
        const Npc *bee = &game->swarm[index];
        int dx = player->x - bee->x;
        int dy = player->y - bee->y;
        int distanceSquared = dx * dx + dy * dy;

        if (!bee->alive || distanceSquared > rangeSquared) continue;

        view.nearbyBees |= 1u << index;
        if (distanceSquared < nearestDistanceSquared) {
            nearestDistanceSquared = distanceSquared;
            view.nearestBee = index;
        }
    }
    return view;
}

// This applies a goblin bite and halves its damage when the player has the torch.
static int goblinBite(GameState *game, const Dictionary3D *goblin) {
    Player *player = &game->player;
    int damage = player->torch ? goblin->effect / 2 : goblin->effect;

    damageHealth(&player->health, damage);
    playScene(game, ACTION_BITE, "goblin",
              player->torch ? "The torch weakens my bite!" : "I strike!", '\0');
    return damage;
}

// This applies the effect of the object on the player's current tile.
static void applyEncounter(GameState *game) {
    Player *player = &game->player;
    Dictionary3D *object = lookupObject(game->objects, game->objectCount,
                                        player->x, player->y);

    if (object == NULL) {
        return;
    }
    // Use up the tile effect so it does not trigger every time we step here.
    object->alive = 0;

    if (strcmp(object->relation, "heal") == 0) {
        // Keep the old health so we can show the actual gain after the cap.
        int before = player->health;
        actionShow(ACTION_HEAL, game->turn);
        healHealth(&player->health, object->effect);
        printf("The chest heals you (+%d).\n", player->health - before);
    } else if (objectIsGoblin(object)) {
        printf("A goblin bites you (-%d).\n", goblinBite(game, object));
    } else if (strcmp(object->relation, "torch") == 0) {
        player->torch = 1;
        playScene(game, ACTION_TORCH, NULL, NULL, '\0');
        puts("You pick up the torch. The swarm fears it!");
    } else if (strcmp(object->relation, "action") == 0) {
        actionShow(object->effect, game->turn);
        printf("The %s shows you its action.\n", object->word);
    }
}

// This runs one turn of tile effects, bee movement and falling stars.
static void gameAdvance(GameState *game) {
    Player *player = &game->player;
    int index;
    int adjacentBees;

    game->turn++;
    if (player->health <= 0) {
        return;
    }
    // Take the torch before the bees choose what to do on this turn.
    applyEncounter(game);
    if (player->health <= 0) {
        return;
    }

    // Let each bee pick a plan before counting how many can sting the player.
    for (index = 0; index < NPC_COUNT; index++) {
        npcThink(&game->swarm[index], player->x, player->y, player->torch);
        npcMove(&game->swarm[index]);
    }
    adjacentBees = npcCountAdjacent(game->swarm, NPC_COUNT, player->x, player->y);
    if (adjacentBees > 0) {
        // Each living bee on or beside the player adds five damage to the sting.
        int damage = 5 * adjacentBees;
        damageHealth(&player->health, damage);
        playScene(game, ACTION_STING, "swarm", "We sting together!", '\0');
        printf("The swarm stings you for %d (5 x %d bees)!\n", damage, adjacentBees);
    }
    if (player->health <= 0) {
        return;
    }

    // Move the stars and send any caught star back to the top.
    for (index = 0; index < STAR_COUNT; index++) {
        Sprite *star = &game->stars[index];
        int dx;
        int dy;

        spritePhysics(star);
        dx = star->x - player->x;
        dy = star->y - player->y;
        if (dx >= -2 && dx <= 2 && dy >= -1 && dy <= 1) {
            int before = player->health;
            healHealth(&player->health, 5);
            printf("You catch a falling star (+%d health).\n", player->health - before);
            star->y = 1;
            star->vy = 0;
            star->x = (star->x * 7 + 3) % (COLS - 2) + 1;
        }
    }
}

// This gives a normal hit of 10 or a critical hit of 20 when the remainder is zero.
static int attackDamage(GameState *game) {
    return gameRandom(game) % 5u == 0u ? 20 : 10;
}

// This fights the reachable goblin and tells us if the fight used a turn.
static int gameFightGoblin(GameState *game) {
    int index = goblinInReach(game->objects, game->objectCount,
                              game->player.x, game->player.y);
    if (index < 0) {
        puts("No goblin is in reach.");
        return 0;
    }

    Dictionary3D *goblin = &game->objects[index];
    // Choose how the hit looks and roll its damage as two separate steps.
    int action = actionChooseCombat("player attack", game->turn);
    int damage = attackDamage(game);
    char result[HUD_LINE_SIZE];
    // The first bite encounter is used up. The goblin's health still controls the fight.
    goblin->alive = 0;

    damageHealth(&goblin->health, damage);
    snprintf(result, sizeof result, "Goblin HP %d/%d after %d damage.",
             goblin->health, GOBLIN_MAX_HEALTH, damage);
    playScene(game, action, "you", result, 'g');
    printf("You %s the goblin with a %s for %d!\n",
           damage == 20 ? "CRIT" : "hit", actionById(action)->name, damage);
    printf("Goblin health: %d/%d.\n", goblin->health, GOBLIN_MAX_HEALTH);
    if (goblin->health == 0) {
        puts("Goblin defeated.");
    } else {
        printf("The goblin bites back (-%d).\n", goblinBite(game, goblin));
        if (game->player.torch) puts("Your torch weakens the bite.");
    }
    return 1;
}

// This swings at living bees on the player's tile and the eight tiles around it.
static void gameAttack(GameState *game) {
    int index;
    int hit = 0;
    int action;

    if (game->player.health == 0) {
        return;
    }
    action = actionChooseCombat("player attack", game->turn);
    playScene(game, action, "you", "I swing at the nearby bees.", '\0');
    for (index = 0; index < NPC_COUNT; index++) {
        Npc *bee = &game->swarm[index];
        int dx = bee->x - game->player.x;
        int dy = bee->y - game->player.y;

        if (bee->alive && dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1) {
            int damage = attackDamage(game);
            hit = 1;
            damageHealth(&bee->health, damage);
            printf("You %s the bee with a %s for %d!\n",
                   damage == 20 ? "CRIT" : "hit", actionById(action)->name, damage);
            if (bee->health == 0) {
                bee->alive = 0;
                puts("Bee squashed!");
            }
        }
    }
    if (!hit) {
        printf("Your %s cuts empty air.\n", actionById(action)->name);
    }
}

// This lists the open directions from the player's tile.
static void showExits(const Player *player) {
    static const struct {
        int dx, dy;
        const char *label;
    } directions[] = {
        {0, -1, "north (w)"},
        {-1, 0, "west (a)"},
        {0, 1, "south (s)"},
        {1, 0, "east (d)"}
    };
    int available = 0;

    fputs("Exits:", stdout);
    for (size_t i = 0; i < sizeof directions / sizeof directions[0]; i++) {
        if (!isWall(player->x + directions[i].dx, player->y + directions[i].dy)) {
            printf("%s%s", available == 0 ? " " : ", ", directions[i].label);
            available++;
        }
    }
    if (available == 0) fputs(" none", stdout);
    puts(".");
}

// This plays new encounter scenes, then draws the map and its legend.
static void gameRender(const GameState *game, EncounterView before) {
    char grid[ROWS][COLS];
    const Player *player = &game->player;
    const Dictionary3D *torch = gameLandmarks(game).torch;
    EncounterView view = gameEncounterView(game);
    int goals[4] = {0};
    char playerSymbol = player->symbol;

    if (player->health > 0) {
        // Keep only the bee bits that were off before. Staying near the same bees is one encounter.
        if ((view.nearbyBees & ~before.nearbyBees) != 0) {
            const Npc *bee = &game->swarm[view.nearestBee];
            puts("Bee encounter! Enter t to talk or j to attack.");
            playScene(game, ACTION_BEE_ENCOUNTER, "bee", npcTalk(bee, game->turn), '\0');
        }
        if (view.goblin >= 0 && view.goblin != before.goblin) {
            const Dictionary3D *goblin = &game->objects[view.goblin];
            puts("Goblin encounter! Enter g to talk or f to fight.");
            playScene(game, ACTION_GOBLIN_ENCOUNTER, "goblin",
                      goblinReply(goblin, NULL, player->torch), '\0');
        }
    }

    // Fill the map with walls and floor before putting anything on top.
    for (int row = 0; row < ROWS; row++) {
        for (int column = 0; column < COLS; column++) {
            grid[row][column] = isWall(column, row)
                ? '#' : floorChar(column, row, (int)(game->turn % 2));
        }
    }
    for (int i = 0; i < game->objectCount; i++) {
        const Dictionary3D *object = &game->objects[i];
        if (strcmp(object->relation, "action") == 0) stampObject(grid, object);
    }

    // Draw the moving stars and bees before the important room objects.
    for (int i = 0; i < STAR_COUNT; i++)
        stampSprite(grid, &game->stars[i], player->x, player->y);
    for (int i = 0; i < NPC_COUNT; i++) {
        const Npc *bee = &game->swarm[i];
        if (bee->alive) {
            stampChar(grid, bee->y, bee->x, npcSymbol(bee, player->x, player->y));
            goals[bee->goal]++;
        }
    }
    // Draw the chest, torch and goblins over the stars and bees so they stay visible.
    for (int i = 0; i < game->objectCount; i++) {
        const Dictionary3D *object = &game->objects[i];
        if (strcmp(object->relation, "action") != 0) stampObject(grid, object);
    }
    // Use a different player symbol while standing on the torch spot.
    if (torch != NULL && player->x == torch->x && player->y == torch->y)
        playerSymbol = '&';
    stampChar(grid, player->y, player->x, playerSymbol);

    putchar('\n');
    printCanvas(grid);
    puts("Map: @ you  # wall  ## closed chest  () open chest  g goblin");
    puts("     t torch spot  & you at the torch  * + : swarm and stars");
    puts("     G defeated goblin");
    printf("Turn: %u\n", game->turn);
    showExits(player);
    printf("Swarm: %d chase, %d flee, %d guard, %d wander\n",
           goals[GOAL_CHASE], goals[GOAL_FLEE], goals[GOAL_GUARD], goals[GOAL_WANDER]);

    if (view.nearestBee >= 0) {
        const Npc *bee = &game->swarm[view.nearestBee];
        printf("A bee says: \"%s\" (%s)\n",
               npcTalk(bee, game->turn), npcGoalName(bee->goal));
    }
    if (player->health > 0 && view.goblin >= 0)
        printf("A goblin is in reach with %d/%d health. Enter f to fight or g to talk.\n",
               game->objects[view.goblin].health, GOBLIN_MAX_HEALTH);
}

// This shows the shortest route to an unused chest or torch.
static void gameShowHint(const GameState *game) {
    const Player *player = &game->player;
    const Dictionary3D *nearest = NULL;
    int bestDistance = ROWS * COLS;
    int bestX = player->x;
    int bestY = player->y;
    int index;

    for (index = 0; index < game->objectCount; index++) {
        const Dictionary3D *object = &game->objects[index];
        int row;
        int column;

        if (!object->alive ||
            (strcmp(object->relation, "heal") != 0 &&
             strcmp(object->relation, "torch") != 0)) {
            continue;
        }
        // Try every visible square of the object and keep the shortest reachable route.
        for (row = 0; row < object->height; row++) {
            for (column = 0; column < object->width; column++) {
                int nextX;
                int nextY;
                int distance;

                if (object->stamp[row][column] == ' ') {
                    continue;
                }
                distance = shortestPath(player->x, player->y, object->x + column,
                                        object->y + row, &nextX, &nextY);
                if (distance >= 0 && distance < bestDistance) {
                    nearest = object;
                    bestDistance = distance;
                    bestX = nextX;
                    bestY = nextY;
                }
            }
        }
    }

    if (nearest == NULL) {
        puts("No reachable chest or torch remains.");
    } else if (bestDistance == 0) {
        printf("You are at the %s. Enter its tile to collect it.\n", nearest->word);
    } else {
        const char *direction;

        if (bestY < player->y) {
            direction = "north (w)";
        } else if (bestY > player->y) {
            direction = "south (s)";
        } else if (bestX < player->x) {
            direction = "west (a)";
        } else {
            direction = "east (d)";
        }
        printf("Shortest route to the %s: %d steps. First move: %s.\n",
               nearest->word, bestDistance, direction);
    }
}

// These names give each kind of command one value to use in the game loop.
typedef enum Command {
    NORTH, SOUTH, WEST, EAST,
    ATTACK, FIGHT, NPC_CHAT, GOBLIN_CHAT, CHAT, VIDEO,
    SAVE, LOAD, HISTORY, HINT, HELP, QUIT
} Command;

// This joins a short key and a full word to the same command.
typedef struct CommandName {
    char key;
    const char *word;
    Command command;
} CommandName;

// These are the keys and names the player can use on the map.
static const CommandName commands[] = {
    {'w', "north", NORTH},
    {'s', "south", SOUTH},
    {'a', "west", WEST},
    {'d', "east", EAST},
    {'j', "attack", ATTACK},
    {'f', "fight", FIGHT},
    {'t', "talk", NPC_CHAT},
    {'g', "talk goblin", GOBLIN_CHAT},
    {'c', "chat", CHAT},
    {'v', "video", VIDEO},
    {'o', "save", SAVE},
    {'l', "load", LOAD},
    {'h', "history", HISTORY},
    {'m', "hint", HINT},
    {'?', "help", HELP},
    {'q', "quit", QUIT}
};

// This matches a whole command after making the letters lowercase.
static int readCommand(const char *input, Command *command) {
    char lowered[COMMAND_LINE_SIZE];
    size_t index;

    for (index = 0; input[index] != '\0'; index++) {
        lowered[index] = (char)tolower((unsigned char)input[index]);
    }
    lowered[index] = '\0';

    for (index = 0; index < sizeof commands / sizeof commands[0]; index++) {
        if ((lowered[0] == commands[index].key && lowered[1] == '\0') ||
            strcmp(lowered, commands[index].word) == 0) {
            *command = commands[index].command;
            return 1;
        }
    }
    return 0;
}

// This prints the map controls and explains which commands use a turn.
static void showHelp(void) {
    puts("Move: w north, a west, s south, d east. j attack bees.");
    puts("f fight or g talk to a goblin on your tile or one step away.");
    puts("m shortest route to a chest or torch. t talk to a bee. c general chat.");
    puts("v replay chat. o save. l load. h last 10 commands. ? help. q quit.");
    puts("Enter one command per line. Only movement, attacks, and fights advance time.");
}

// This tries to save the game and shows whether it worked.
static void saveProgress(const GameState *game) {
    if (saveGame(game)) {
        puts("Saved to save.txt.");
    } else {
        puts("Save failed. Check that the game folder is writable and has free space.");
    }
}

// This loads the world and keeps any commands already typed in this session.
static int loadProgress(GameState *game, const char *command) {
    CommandHistory sessionHistory = game->history;
    int loaded = loadGame(game);

    if (loaded) {
        if (sessionHistory.count > 0) {
            game->history = sessionHistory;
        }
        puts("Loaded from save.txt.");
    } else {
        puts("Load failed. save.txt is missing, unreadable, or invalid.");
    }
    // Record the load command after deciding which history to keep.
    addHistory(&game->history, command);
    return loaded;
}

// These values tell us which chat prompt and reply rules to use.
typedef enum ChatKind {
    GENERAL_CHAT, BEE_DIALOGUE, GOBLIN_DIALOGUE
} ChatKind;

// This value means we will choose a talking clip once we know who is speaking.
enum { NPC_TALK_ACTION = -1 };

// This groups what one bee or goblin keyword says and shows.
typedef struct NpcWord {
    const char *keyword;
    // Allow up to six other ways to type this keyword.
    const char *aliases[6];
    int action;
    int scenario;
    // A missing line means we ask that character for a reply based on the game state.
    const char *beeReply;
    const char *goblinReply;
} NpcWord;

// This table tells us what to show when a bee or goblin hears a known word.
static const NpcWord npcWords[] = {
    {"hello", {"talk", "talking", "hi", "hey"}, NPC_TALK_ACTION, SCEN_TALK, NULL, NULL},
    {"move", {"walk"}, ACTION_FLEE, SCEN_EXPLORE,
     "Bzz. Take the open path around our hive.", "Follow the open path by my corner."},
    {"attack", {"fight"}, ACTION_SLASH, SCEN_BATTLE,
     "Bzz! Put the blade down, please.", NULL},
    {"charm", {"charms"}, ACTION_CHARM, SCEN_TALK,
     "Bzz. Your charm makes me smile.", "A kind charm? I can listen."},
    {"spell", {"spells", "magic", "luma", "spark", "cast", "cast luma"}, ACTION_SPELL, SCEN_MYSTERY,
     "Bzz! Luma looks like a firefly.", "Luma. A soft light for the cave."},
    {"negotiate", {"truce", "peace"}, NPC_TALK_ACTION, SCEN_TALK,
     "Bzz. Leave our hive in peace, please.", "Fine. Words before teeth."},
    {"torch", {"fire"}, ACTION_TORCH, SCEN_DANGER, NULL, NULL},
    {"chest", {"heal"}, ACTION_HEAL, SCEN_HEAL, "Bzz. The chest can heal you.", NULL},
    {"guard", {"block"}, ACTION_GUARD, SCEN_TALK,
     "Bzz. We guard our hive.", "I'll guard this corner."},
    {"flee", {"run"}, ACTION_FLEE, SCEN_ESCAPE,
     "Bzz! Give the swarm some room.", "Go on. Take the open path."},
    {"slash", {NULL}, ACTION_SLASH, SCEN_BATTLE,
     "Bzz! Watch that swing.", "Careful where you swing."},
    {"stab", {"thrust"}, ACTION_STAB, SCEN_BATTLE,
     "Bzz! Point that away from the hive.", "Keep that point away from me."},
    {"sting", {"bee", "bees", "swarm"}, ACTION_STING, SCEN_DANGER,
     "Bzz. We sting when we're crowded.", "Give the bees room."},
    {"bite", {"goblin"}, ACTION_BITE, SCEN_DANGER,
     "Bzz. Look out for goblin teeth.", "My bite is sharp. Let's talk."}
};

// This cleans the message and looks for a matching word or alias.
static const NpcWord *findNpcWord(const char *line) {
    char word[COMMAND_LINE_SIZE];
    size_t length = strlen(line);
    size_t index;

    // Remove punctuation at the end so a word like Luma! still works.
    while (length > 0 && (strchr(".!?", line[length - 1]) != NULL ||
                           isspace((unsigned char)line[length - 1]))) {
        length--;
    }
    if (length >= sizeof word) return NULL;
    for (index = 0; index < length; index++) {
        word[index] = (char)tolower((unsigned char)line[index]);
    }
    word[length] = '\0';

    // Compare the whole line so a word inside a longer sentence does not match.
    for (index = 0; index < sizeof npcWords / sizeof npcWords[0]; index++) {
        const NpcWord *topic = &npcWords[index];
        if (strcmp(word, topic->keyword) == 0) return topic;
        for (size_t alias = 0; alias < sizeof topic->aliases / sizeof topic->aliases[0] &&
                               topic->aliases[alias] != NULL; alias++) {
            if (strcmp(word, topic->aliases[alias]) == 0) return topic;
        }
    }
    return NULL;
}

// This tells the player which words the bee and goblin chats understand.
static void showNpcWords(void) {
    panelLine("Words: move attack charm spell talk");
    panelLine("negotiate  |  Magic word: luma");
    panelLine("Also: torch, chest, guard, flee.");
    panelLine("Chat plays scenes. /quit for map actions.");
}

// This asks the chosen bee or goblin for a greeting or a reply.
static const char *npcChatReply(const GameState *game, ChatKind kind, int index,
                                const char *line) {
    if (kind == BEE_DIALOGUE) {
        const Npc *bee = &game->swarm[index];
        return line == NULL ? npcTalk(bee, game->turn) : npcReply(bee, line, game->turn);
    }
    return goblinReply(&game->objects[index], line, game->player.torch);
}

// This opens the right chat panel and shows its available commands.
static void describeChat(const GameState *game, ChatKind kind, int index,
                         const char *greeting) {
    if (kind == BEE_DIALOGUE) {
        const Npc *bee = &game->swarm[index];
        panelTop("NPC ENCOUNTER");
        printf("A %s bee is nearby and plans to %s.\n",
               npcMoodName(bee->mood), npcGoalName(bee->goal));
        printf("bee: \"%s\"\n", greeting);
    } else if (kind == GOBLIN_DIALOGUE) {
        panelTop("GOBLIN CHAT");
        printf("The goblin has %d/%d health.\n", game->objects[index].health, GOBLIN_MAX_HEALTH);
        printf("goblin: \"%s\"\n", greeting);
    } else {
        panelTop("GENERAL CHAT");
        chatShowRecent(&game->chat);
    }
    if (kind != GENERAL_CHAT)
        showNpcWords();
    panelLine("/help  /history  /save  /load  /video");
    panelLine("/quit returns to exploration.");
    panelBot();
}

// This replies to a known NPC word and plays the two scenes from its table entry.
static void replyToNpc(GameState *game, ChatKind kind, int index,
                       const char *speaker, const char *line) {
    const NpcWord *topic = findNpcWord(line);
    if (topic == NULL) {
        printf("%s: \"Try one of these magic words.\"\n", speaker);
        showNpcWords();
        return;
    }

    // Use the fixed reply if there is one. Otherwise let the character answer.
    int action = topic->action;
    const char *reply = kind == BEE_DIALOGUE ? topic->beeReply : topic->goblinReply;
    if (reply == NULL)
        reply = npcChatReply(game, kind, index, topic->keyword);
    if (action == NPC_TALK_ACTION)
        action = kind == BEE_DIALOGUE ? ACTION_BEE_TALK : ACTION_GOBLIN_TALK;

    // Keep the typed message for replay and use the main keyword to set up the scene.
    chatLogLine(&game->chat, "you", line);
    printf("%s: \"%s\"\n", speaker, reply);
    chatLogLine(&game->chat, speaker, reply);
    playScene(game, action, speaker, reply, kind == GOBLIN_DIALOGUE ? 'g' : '\0');
    scenarioVideoShowById(&game->scenario, topic->scenario, topic->keyword, game->turn);
}

// This lets the general bot answer a sentence and show a matching picture.
static void replyToChat(GameState *game, const char *speaker, const char *line) {
    int action = actionForSentence(line, game->turn);
    chatLogLine(&game->chat, "you", line);
    const char *reply = chatBot(line);
    chatBotShow(line);
    chatLogLine(&game->chat, speaker, reply);
    if (action >= 0)
        actionShow(action, game->turn);
    scenarioVideoShow(&game->scenario, line, game->turn);
}

// This keeps reading chat messages and slash commands until we leave the chat.
static void runChat(GameState *game, ChatKind kind, int index) {
    char line[COMMAND_LINE_SIZE];
    const char *speaker = kind == BEE_DIALOGUE ? "bee" : kind == GOBLIN_DIALOGUE ? "goblin" : "bot";
    const char *prompt = kind == BEE_DIALOGUE ? "npc> " : kind == GOBLIN_DIALOGUE ? "goblin> " : "chat> ";
    const char *greeting = kind == GENERAL_CHAT ? NULL : npcChatReply(game, kind, index, NULL);

    // Show and save a greeting when we start talking to an actual character.
    describeChat(game, kind, index, greeting);
    if (greeting != NULL) {
        int action = kind == BEE_DIALOGUE ? ACTION_BEE_TALK : ACTION_GOBLIN_TALK;
        chatLogLine(&game->chat, speaker, greeting);
        playScene(game, action, speaker, greeting, '\0');
    }

    for (;;) {
        InputResult result;
        Command action;

        showPrompt(game, prompt);
        result = readInputLine(stdin, line, sizeof line);
        if (result == INPUT_END) {
            return;
        }
        if (result == INPUT_INVALID) {
            addHistory(&game->history, "(invalid input)");
            printf("Invalid input. Use at most %d printable bytes per line.\n",
                   COMMAND_LINE_SIZE - 1);
            continue;
        }
        if (line[0] == '\0') {
            continue;
        }
        // Treat lines without a slash as messages to the character or general bot.
        if (line[0] != '/') {
            if (kind == GENERAL_CHAT)
                replyToChat(game, speaker, line);
            else
                replyToNpc(game, kind, index, speaker, line);
            continue;
        }

        if (!readCommand(line + 1, &action)) {
            addHistory(&game->history, line);
            puts("Enter /help for chat commands.");
            continue;
        }
        if (action == HISTORY) {
            printHistory(&game->history);
        }
        // A successful load takes us back to the map so we use the new world.
        if (action == LOAD) {
            EncounterView before = gameEncounterView(game);
            if (loadProgress(game, line)) {
                gameRender(game, before);
                return;
            }
            continue;
        }
        addHistory(&game->history, line);

        switch (action) {
        case QUIT:
            return;
        case SAVE:
            saveProgress(game);
            break;
        case VIDEO:
            chatVideoShow(&game->chat);
            break;
        case HELP:
            if (kind == GENERAL_CHAT)
                puts("Type a message. /history recalls commands, /video replays chat.");
            else {
                showNpcWords();
                puts("/history recalls commands. /video replays chat.");
            }
            puts("/save and /load use save.txt. /quit returns to exploration.");
            break;
        case HISTORY:
            break;
        default:
            puts("Enter /help for chat commands.");
            break;
        }
    }
}

// This moves the player one tile and tells us if a wall stopped the move.
static int move(GameState *game, Command action) {
    Player *player = &game->player;
    int x = player->x;
    int y = player->y;
    // East and west change the column. South and north change the row.
    int dx = (action == EAST) - (action == WEST);
    int dy = (action == SOUTH) - (action == NORTH);

    playerMove(player, dx, dy);
    if (player->x == x && player->y == y) {
        puts("A wall blocks the way.");
        return 0;
    }
    return 1;
}

// This starts the game and keeps reading commands while the player is alive.
int main(void) {
    GameState game;
    char line[COMMAND_LINE_SIZE];

    gameInit(&game);
    puts("BitScene adventure");
    showHelp();
    gameRender(&game, (EncounterView){.nearestBee = -1, .goblin = -1});

    // Read one command each time. The world only moves when a case sets advance.
    while (game.player.health > 0) {
        Command action;
        InputResult result;
        int advance = 0;

        showPrompt(&game, "> ");
        result = readInputLine(stdin, line, sizeof line);
        if (result == INPUT_END) {
            break;
        }
        if (result == INPUT_INVALID) {
            addHistory(&game.history, "(invalid input)");
            printf("Invalid input. Use at most %d printable bytes per line.\n",
                   COMMAND_LINE_SIZE - 1);
            continue;
        }
        if (line[0] == '\0') {
            continue;
        }

        if (!readCommand(line, &action)) {
            addHistory(&game.history, line);
            puts("Enter ? for help.");
            continue;
        }
        // Remember who is nearby before a command can change the world.
        EncounterView before = gameEncounterView(&game);
        if (action == HISTORY) {
            printHistory(&game.history);
        }
        if (action == LOAD) {
            if (loadProgress(&game, line)) {
                gameRender(&game, before);
            }
            continue;
        }

        addHistory(&game.history, line);
        if (action == QUIT) {
            break;
        }

        switch (action) {
        case NORTH:
        case SOUTH:
        case WEST:
        case EAST:
            advance = move(&game, action);
            break;
        case ATTACK:
            gameAttack(&game);
            advance = 1;
            break;
        case FIGHT:
            advance = gameFightGoblin(&game);
            break;
        case NPC_CHAT: {
            int beeIndex = before.nearestBee;
            if (beeIndex < 0) {
                puts("No bee is close enough to hear you.");
            } else {
                runChat(&game, BEE_DIALOGUE, beeIndex);
            }
            break;
        }
        case GOBLIN_CHAT:
            if (before.goblin < 0) {
                puts("No goblin is close enough to hear you.");
            } else {
                runChat(&game, GOBLIN_DIALOGUE, before.goblin);
            }
            break;
        case CHAT:
            runChat(&game, GENERAL_CHAT, -1);
            break;
        case VIDEO:
            chatVideoShow(&game.chat);
            break;
        case SAVE:
            saveProgress(&game);
            break;
        case HINT:
            gameShowHint(&game);
            break;
        case HELP:
            showHelp();
            break;
        case LOAD:
        case HISTORY:
        case QUIT:
            break;
        }

        // Update the world and draw the new map after a command uses a turn.
        if (advance) {
            gameAdvance(&game);
            gameRender(&game, before);
        }
    }

    if (game.player.health == 0) {
        showHud(&game);
        puts("Game over. You ran out of health.");
    }
    puts("Thanks for playing.");
    return ferror(stdin) ? 1 : 0;
}
