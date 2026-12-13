#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "actionAnimation.h"
#include "canvasCode.h"
#include "gen.h"
#include "saveGame.h"

// These names keep the health, damage and distance settings together.
enum {
    HEALTH_BAR_WIDTH = 20,  // Each mark on the bar stands for 5 health points
    HUD_LINE_SIZE = 48,     // Space for one line of text and the last zero
    TALK_RADIUS = 4,        // How far away a bee can hear the player
    STING_DAMAGE = 5,       // Health lost from one sting
    STAR_HEALTH = 5,        // How much health a falling star gives back
    NORMAL_DAMAGE = 10,     // Damage from a normal hit
    CRITICAL_DAMAGE = 20    // Damage from a critical hit
};

// This keeps track of the chest and the torch even after the player uses them.
typedef struct Landmarks {
    const Dictionary3D *chest;  // The chest on the map
    const Dictionary3D *torch;  // The torch on the map
} Landmarks;

// This finds the chest and the torch by name so we can show their status.
static Landmarks gameLandmarks(const GameState *game) {
    Landmarks landmarks = {NULL, NULL};  // We haven't found either item yet

    for (int i = 0; i < game->objectCount; i++) {
        const Dictionary3D *object = &game->objects[i];  // The item we are checking
        if (strcmp(object->word, "chest") == 0)
            landmarks.chest = object;
        else if (strcmp(object->word, "torch") == 0)
            landmarks.torch = object;
    }
    return landmarks;
}

// This draws a bar to show how much health the player has left.
static void formatHealthBar(int health, char line[HUD_LINE_SIZE]) {
    char bar[HEALTH_BAR_WIDTH + 1];  // Space for the bar and its ending zero

    // We round up so the bar still shows one mark if the player has only 1 HP.
    int filled = (health * HEALTH_BAR_WIDTH + PLAYER_MAX_HEALTH - 1) / PLAYER_MAX_HEALTH;

    for (int i = 0; i < HEALTH_BAR_WIDTH; i++)
        bar[i] = i < filled ? '#' : '.';
    bar[HEALTH_BAR_WIDTH] = '\0';
    snprintf(line, HUD_LINE_SIZE, "Health [%s] %d/%d", bar, health, PLAYER_MAX_HEALTH);
}

// This shows the player's health, the items and how each goblin is doing.
static void showHud(const GameState *game) {
    Landmarks landmarks = gameLandmarks(game);  // The chest and torch for this game
    char health[HUD_LINE_SIZE];  // The health bar and the number beside it
    int goblin = 0;  // How many goblins we have shown so far

    for (int i = 0; i < game->objectCount; i++) {
        const Dictionary3D *object = &game->objects[i];  // Check if this object is a goblin
        if (objectIsGoblin(object))
            printf("Goblin %d: %s\n", ++goblin,
                   object->health == 0 ? "defeated" :
                   object->alive ? "waiting" : "encountered");
    }
    formatHealthBar(game->player.health, health);
    puts(health);
    if (landmarks.chest != NULL) {
        const Dictionary3D *chest = landmarks.chest;  // We check if the chest is still closed
        printf("Chest: %s\n", chest->alive ? "closed" : "open");
    }
    if (landmarks.torch != NULL) {
        const Dictionary3D *torch = landmarks.torch;  // We check if the torch is still there
        printf("t Torch: %s\n", torch->alive ? "available" : "collected");
    }
}

// This shows the player's details and asks what they want to do next.
static void showPrompt(const GameState *game, const char *prompt) {
    putchar('\n');
    showHud(game);
    fputs(prompt, stdout);
    // Show the prompt before we wait for the player to type.
    fflush(stdout);
}

// This adds the player's health and items to all three pictures in the animation.
static void playScene(const GameState *game, int action, const char *speaker,
                      const char *line, char opponent) {
    Landmarks landmarks = gameLandmarks(game);  // Which items the player has found
    char health[HUD_LINE_SIZE], items[HUD_LINE_SIZE];  // The two lines below the picture

    formatHealthBar(game->player.health, health);
    snprintf(items, sizeof items, "Chest %s | t Torch %s",
             landmarks.chest != NULL && !landmarks.chest->alive ? "open" : "closed",
             landmarks.torch != NULL && !landmarks.torch->alive ? "collected" : "available");
    // We put the words, the health bar and the item details together for this scene.
    const ActionScene scene = {
        .speaker = speaker, .line = line, .health = health, .items = items, .opponent = opponent
    };
    actionPlayScene(action, game->turn, &scene);
}

// This structure keeps track of which bees and goblins are close to the player.
typedef struct EncounterView {
    unsigned nearbyBees;  // Each bit tells us if one bee can hear the player
    int nearestBee;  // The closest bee, or -1 if none can hear the player
    int arrival;  // The nearest new bee, or -1 if there isn't one
    int goblin;  // The goblin we can reach, or -1 if there isn't one
} EncounterView;

_Static_assert(NPC_COUNT <= sizeof(unsigned) * CHAR_BIT, "One bit is needed per bee");

// This checks which bees can hear the player and which goblin is in reach.
static EncounterView gameEncounterView(const GameState *game, unsigned previousBees) {
    const Player *player = &game->player;  // We measure from the player's position

    const int rangeSquared = TALK_RADIUS * TALK_RADIUS;  // The hearing distance squared
    int nearestDistanceSquared = rangeSquared + 1;  // Start just outside the hearing distance
    int arrivalDistance = rangeSquared + 1;  // We check new bees separately
    // First check for a goblin. We haven't looked for any bees yet.
    EncounterView view = {
        .nearestBee = -1, .arrival = -1,
        .goblin = goblinInReach(game->objects, game->objectCount, player->x, player->y)
    };

    for (int index = 0; index < NPC_COUNT; index++) {
        const Npc *bee = &game->swarm[index];  // The bee we are checking
        int dx = player->x - bee->x;  // How many columns apart they are
        int dy = player->y - bee->y;  // How many rows apart they are
        int distanceSquared = dx * dx + dy * dy;  // The distance squared

        if (!bee->alive || distanceSquared > rangeSquared) continue;

        // Each bee has its own bit. We check the same bit from last time to spot a new bee.
        view.nearbyBees |= 1u << index;
        if (!(previousBees & (1u << index)) && distanceSquared < arrivalDistance) {
            arrivalDistance = distanceSquared;
            view.arrival = index;
        }
        if (distanceSquared < nearestDistanceSquared) {
            nearestDistanceSquared = distanceSquared;
            view.nearestBee = index;
        }
    }
    return view;
}

// This takes health away when a goblin bites. The torch halves the damage.
static int goblinBite(GameState *game, const Dictionary3D *goblin) {
    Player *player = &game->player;  // The player who was bitten
    int damage = player->torch ? goblin->effect / 2 : goblin->effect;  // The damage from this bite

    damageHealth(&player->health, damage);
    playScene(game, ACTION_BITE, "goblin",
              player->torch ? "The torch weakens my bite!" : "I strike!", '\0');
    return damage;
}

// This checks what happens when the player lands on an object.
static void applyEncounter(GameState *game) {
    Player *player = &game->player;  // We use the player's current position

    // If two pictures share a space, we use the last one that still has an effect.
    Dictionary3D *object = lookupObject(game->objects, game->objectCount,
                                        player->x, player->y);

    if (object == NULL) {
        return;
    }

    // This stops the same object from giving the player its effect twice.
    object->alive = 0;

    if (strcmp(object->relation, "heal") == 0) {
        int before = player->health;  // How much health the player had before opening the chest
        healHealth(&player->health, object->effect);
        playScene(game, ACTION_HEAL, NULL, NULL, '\0');
        printf("The chest heals you (+%d).\n", player->health - before);
    } else if (objectIsGoblin(object)) {
        printf("A goblin bites you (-%d).\n", goblinBite(game, object));
    } else if (strcmp(object->relation, "torch") == 0) {
        player->torch = 1;
        playScene(game, ACTION_TORCH, NULL, NULL, '\0');
        puts("You pick up the torch. It repels nearby bees and halves goblin bites.");
    } else if (strcmp(object->relation, "action") == 0) {
        // The torch picture here only plays an animation. The real torch is a separate item.
        actionShow(object->effect, game->turn);
        printf("The %s shows you its action.\n", object->word);
    }
}

// This moves the falling stars and gives the player health for each one they catch.
static void moveStars(GameState *game) {
    Player *player = &game->player;  // The player who can catch a star

    for (int index = 0; index < STAR_COUNT; index++) {
        Sprite *star = &game->stars[index];  // The star we are moving
        int dx;  // How far across the star is from the player
        int dy;  // How far up or down it is from the player

        spritePhysics(star);
        dx = star->x - player->x;
        dy = star->y - player->y;
        if (dx >= -2 && dx <= 2 && dy >= -1 && dy <= 1) {
            int before = player->health;  // Health before catching the star
            healHealth(&player->health, STAR_HEALTH);
            printf("You catch a falling star (+%d health).\n", player->health - before);
            // Put the star back at the top so the player can catch it again later.
            star->y = 1;
            star->vy = 0;
            star->x = (star->x * 7 + 3) % (COLS - 2) + 1;
        }
    }
}

// This checks the player's space, moves the bees and then moves the stars.
static void gameAdvance(GameState *game) {
    Player *player = &game->player;  // We check the player's health throughout the turn

    game->turn++;

    // If a goblin already took the last health point, the turn ends here.
    if (player->health <= 0) return;
    applyEncounter(game);
    if (player->health <= 0) {
        return;
    }

    // Picking up the torch can change what the bees do on this same turn.
    for (int index = 0; index < NPC_COUNT; index++) {
        npcThink(&game->swarm[index], player->x, player->y, player->torch);
        npcMove(&game->swarm[index]);
    }
    // We count how many bees can sting the player after they have all moved.
    int adjacentBees = npcCountAdjacent(game->swarm, NPC_COUNT, player->x, player->y);
    if (adjacentBees > 0) {
        int damage = STING_DAMAGE * adjacentBees;  // Damage from all the stings together
        damageHealth(&player->health, damage);
        playScene(game, ACTION_STING, "swarm", "We sting together!", '\0');
        printf("The swarm stings you for %d (%d x %d bees)!\n",
               damage, STING_DAMAGE, adjacentBees);
    }
    if (player->health <= 0) {
        return;
    }

    moveStars(game);
}

// This doubles the damage when the random number divides evenly by five.
static int attackDamage(GameState *game) {
    return gameRandom(game) % 5u == 0u ? CRITICAL_DAMAGE : NORMAL_DAMAGE;
}

// This lets the player fight a nearby goblin. If it survives, it bites back.
static int gameFightGoblin(GameState *game, int index) {
    if (index < 0) {
        puts("No goblin is in reach.");
        return 0;
    }

    Dictionary3D *goblin = &game->objects[index];  // The goblin the player is fighting

    int action = actionChooseCombat("player attack", game->turn);  // Which attack to show
    int damage = attackDamage(game);  // Health this hit takes off the goblin
    char result[HUD_LINE_SIZE];  // The message showing the goblin's health

    // This uses up the goblin's first bite. It can still fight while it has health left.
    goblin->alive = 0;

    damageHealth(&goblin->health, damage);
    snprintf(result, sizeof result, "Goblin HP %d/%d after %d damage.",
             goblin->health, GOBLIN_MAX_HEALTH, damage);
    playScene(game, action, "you", result, 'g');
    printf("You %s the goblin with a %s for %d!\n",
           damage == CRITICAL_DAMAGE ? "CRIT" : "hit", actionById(action)->name, damage);
    printf("Goblin health: %d/%d.\n", goblin->health, GOBLIN_MAX_HEALTH);
    if (goblin->health == 0) {
        puts("Goblin defeated.");
    } else {
        printf("The goblin bites back (-%d).\n", goblinBite(game, goblin));
        if (game->player.torch) puts("Your torch weakens the bite.");
    }
    return 1;
}

// This lets the player hit all the bees close enough to reach in one turn.
static void gameAttack(GameState *game) {
    int hit = 0;  // This becomes 1 if we hit at least one bee
    int action = actionChooseCombat("player attack", game->turn);  // Show one swing for the whole attack
    playScene(game, action, "you", "I swing at the nearby bees.", '\0');
    // Two bees can share a space, so we keep checking after the first hit.
    for (int index = 0; index < NPC_COUNT; index++) {
        Npc *bee = &game->swarm[index];  // The bee we might hit
        if (npcInReach(bee, game->player.x, game->player.y)) {
            int damage = attackDamage(game);  // Each bee gets its own damage roll
            hit = 1;
            damageHealth(&bee->health, damage);
            printf("You %s the bee with a %s for %d!\n",
                   damage == CRITICAL_DAMAGE ? "CRIT" : "hit", actionById(action)->name, damage);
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

// These directions are used when we show the exits or give the player a hint.
static const struct {
    int dx;             // Moving east adds 1 to the column
    int dy;             // Moving south adds 1 to the row
    const char *label;  // The direction and the key to press
} directions[] = {
    {0, -1, "north (w)"}, {-1, 0, "west (a)"},
    {0,  1, "south (s)"}, { 1, 0, "east (d)"}
};

// This shows which ways the player can move from this space.
static void showExits(const Player *player) {
    int available = 0;  // How many directions we have printed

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

// This tells the player when a new bee or goblin comes close enough to talk.
static void announceEncounters(const GameState *game, EncounterView before,
                               EncounterView view) {
    const Player *player = &game->player;  // Where the player is and how much health they have
    if (player->health <= 0) return;

    if (view.arrival >= 0) {
        const Npc *bee = &game->swarm[view.arrival];  // The closest bee that just came near
        // A bee can hear us from further away than we can hit it.
        if (npcCountAdjacent(game->swarm, NPC_COUNT, player->x, player->y) > 0) {
            puts("Bee encounter! Enter t to talk or j to attack nearby bees.");
        } else {
            puts("Bee encounter! Enter t to talk. Move closer before attacking.");
        }
        playScene(game, ACTION_BEE_ENCOUNTER, "bee", npcTalk(bee, game->turn), '\0');
    }
    if (view.goblin >= 0 && view.goblin != before.goblin) {
        const Dictionary3D *goblin = &game->objects[view.goblin];  // The goblin now in reach
        puts("Goblin encounter! Enter g to talk or f to fight.");
        playScene(game, ACTION_GOBLIN_ENCOUNTER, "goblin",
                  goblinReply(goblin, NULL, player->torch), '\0');
    }
}

// This draws the map and counts how many bees are following each plan.
static void drawMap(const GameState *game, char grid[ROWS][COLS], int goals[]) {
    const Player *player = &game->player;  // We draw the player last
    const Dictionary3D *torch = gameLandmarks(game).torch;  // Where the torch started
    char playerSymbol = player->symbol;  // The player's usual map symbol

    // We draw the floor first. The items and goblins go over the action pictures.
    for (int row = 0; row < ROWS; row++) {
        for (int column = 0; column < COLS; column++) {
            grid[row][column] = isWall(column, row)
                ? '#' : floorChar(column, row, (int)(game->turn % 2));
        }
    }
    for (int i = 0; i < game->objectCount; i++) {
        const Dictionary3D *object = &game->objects[i];  // Check for an action picture
        if (strcmp(object->relation, "action") == 0) stampObject(grid, object);
    }

    for (int i = 0; i < STAR_COUNT; i++)
        stampSprite(grid, &game->stars[i], player->x, player->y);
    for (int i = 0; i < NPC_COUNT; i++) {
        const Npc *bee = &game->swarm[i];  // Only living bees show up on the map
        if (bee->alive) {
            stampChar(grid, bee->y, bee->x, npcSymbol(bee, player->x, player->y));
            goals[bee->goal]++;
        }
    }

    for (int i = 0; i < game->objectCount; i++) {
        const Dictionary3D *object = &game->objects[i];  // Check for an item or a goblin
        if (strcmp(object->relation, "action") != 0) stampObject(grid, object);
    }

    // Use & so we can tell when the player is standing on the torch space.
    if (torch != NULL && player->x == torch->x && player->y == torch->y)
        playerSymbol = '&';
    stampChar(grid, player->y, player->x, playerSymbol);
}

// This prints the map, the player's position and what the nearby enemies are doing.
static void gameRender(const GameState *game, EncounterView before) {
    char grid[ROWS][COLS];  // This holds one character for each map space
    const Player *player = &game->player;  // We use the player's position to show the exits
    // Check who is nearby now and who was already here.
    EncounterView view = gameEncounterView(game, before.nearbyBees);
    int goals[GOAL_WANDER + 1] = {0};  // A separate count for each bee plan

    announceEncounters(game, before, view);
    drawMap(game, grid, goals);

    putchar('\n');
    printCanvas(grid);
    puts("Map: @ you  # wall  ## closed chest  () open chest  g goblin");
    puts("     t torch spot  & you at the torch  * + : swarm and stars");
    puts("     G defeated goblin  Other patterns preview actions once.");
    printf("Turn: %u   Position: (%d, %d)\n", game->turn, player->x, player->y);
    showExits(player);
    printf("Swarm: %d chase, %d flee, %d guard, %d wander\n",
           goals[GOAL_CHASE], goals[GOAL_FLEE], goals[GOAL_GUARD], goals[GOAL_WANDER]);

    if (player->health > 0 && view.nearestBee >= 0) {
        const Npc *bee = &game->swarm[view.nearestBee];  // The closest bee the player can talk to
        printf("A bee says: \"%s\" (%s)\n",
               npcTalk(bee, game->turn), npcGoalName(bee->goal));
    }
    if (player->health > 0 && view.goblin >= 0)
        printf("A goblin is in reach with %d/%d health. Enter f to fight or g to talk.\n",
               game->objects[view.goblin].health, GOBLIN_MAX_HEALTH);
}

// This structure stores the information we need to give the player a hint.
typedef struct Hint {
    const char *item;       // The name of the closest item we can reach
    const char *direction;  // Which way to move first
    int distance;           // How many steps it takes to get there
} Hint;

// This checks if we can reach an item in fewer steps than the last one.
static void considerPickup(Hint *hint, const Dictionary3D *item, const Player *player) {
    // The chest covers four spaces. We can open it from any one of them.
    for (int row = 0; row < item->height; row++) {
        for (int col = 0; col < item->width; col++) {
            if (item->stamp[row][col] == ' ') continue;

            int nextX, nextY;  // The first space to move to
            // The distance tells us how many steps we need. A value of -1 means there's no path.
            int distance = shortestPath(player->x, player->y, item->x + col,
                                        item->y + row, &nextX, &nextY);
            // If two paths take the same number of steps, keep the first one.
            if (distance < 0 || distance >= hint->distance) continue;

            hint->item = item->word;
            hint->distance = distance;
            hint->direction = NULL;
            // Match the first step to a direction so we can tell the player which key to press.
            for (size_t i = 0; i < sizeof directions / sizeof directions[0]; i++) {
                if (player->x + directions[i].dx == nextX &&
                    player->y + directions[i].dy == nextY) {
                    hint->direction = directions[i].label;
                    break;
                }
            }
        }
    }
}

// This tells the player how to get to the nearest chest or torch without using a turn.
static void gameShowHint(const GameState *game) {
    Hint hint = {NULL, NULL, ROWS * COLS};  // Start with more steps than any path needs
    for (int i = 0; i < game->objectCount; i++) {
        const Dictionary3D *item = &game->objects[i];  // The object we are checking
        if (item->alive && (strcmp(item->relation, "heal") == 0 ||
                            strcmp(item->relation, "torch") == 0)) {
            considerPickup(&hint, item, &game->player);
        }
    }
    if (hint.item == NULL) {
        puts("No reachable chest or torch remains.");
    } else if (hint.distance == 0) {
        printf("You are at the %s.\n", hint.item);
    } else if (hint.direction != NULL) {
        printf("Shortest route to the %s: %d step%s. First move: %s.\n",
               hint.item, hint.distance, hint.distance == 1 ? "" : "s", hint.direction);
    }
}

// These names tell the game what to do with each command.
typedef enum Command {
    UNKNOWN_COMMAND, COMMAND_HANDLED,
    NORTH, SOUTH, WEST, EAST,
    ATTACK, FIGHT, NPC_CHAT, GOBLIN_CHAT, CHAT, VIDEO,
    SAVE, LOAD, HISTORY, HINT, WORDS, HELP, QUIT
} Command;

// This structure lets the player use a single key or type the whole command.
typedef struct CommandName {
    char key;  // The shortcut key
    const char *word;  // The full command
    Command command;  // What the game does for either one
} CommandName;

// For example, typing w or north moves the player the same way.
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
    {'k', "words", WORDS},
    {'?', "help", HELP},
    {'q', "quit", QUIT}
};

// This copies the part of the text we need and changes the letters to lowercase.
static int copyLowercase(char word[COMMAND_LINE_SIZE], const char *text, size_t length) {
    if (length >= COMMAND_LINE_SIZE) return 0;
    for (size_t i = 0; i < length; i++)
        word[i] = (char)tolower((unsigned char)text[i]);
    word[length] = '\0';
    return 1;
}

// This checks if the player typed a shortcut or a full command.
static Command readCommand(const char *input) {
    char word[COMMAND_LINE_SIZE];  // What the player typed in lowercase
    if (!copyLowercase(word, input, strlen(input))) return UNKNOWN_COMMAND;

    for (size_t i = 0; i < sizeof commands / sizeof commands[0]; i++) {
        if ((word[0] == commands[i].key && word[1] == '\0') ||
            strcmp(word, commands[i].word) == 0)
            return commands[i].command;
    }
    return UNKNOWN_COMMAND;
}

// This shows the commands and explains which ones use a turn.
static void showHelp(void) {
    puts("Move: w north, a west, s south, d east. j attack bees.");
    puts("Bees hear you within four tiles. Attacks reach your tile and all eight neighbours.");
    puts("Use f to fight or g to talk to a goblin on this tile or one step away.");
    puts("m shortest route to a chest or torch. t talk to a bee. c general chat.");
    puts("k lists NPC words and aliases. In chat, use /words.");
    puts("v replay chat. o save. l load. h last 10 commands. ? help. q quit.");
    puts("Enter one command per line. Moves, bee swings and fights in reach use a turn.");
    puts("Save includes recent commands and chat. Keep personal details out of the game.");
}

// This tells the player whether the game was saved to the file.
static void saveProgress(const GameState *game) {
    if (saveGame(game)) {
        puts("Saved to save.txt.");
    } else {
        puts("Save failed. Check the folder permissions, file type and free space.");
    }
}

// The player can chat with the bot, a bee or a goblin.
typedef enum ChatKind {
    GENERAL_CHAT, BEE_DIALOGUE, GOBLIN_DIALOGUE
} ChatKind;

// This tells us to use the bee's or goblin's own talking animation.
enum { NPC_TALK_ACTION = -1 };

// This structure stores a word, other ways to say it and how each character answers.
typedef struct NpcWord {
    const char *keyword;  // The main word in the list
    const char *aliases[6];  // Up to six other words or phrases
    int action;  // Which action to show
    int scenario;  // Which scene to play next
    const char *beeReply;  // What the bee can say
    const char *goblinReply;  // What the goblin can say
} NpcWord;

// If a reply is NULL, we let the bee or goblin choose its answer.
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

// This links the words in alphabetical order without moving them in the dictionary.
typedef struct TopicLink {
    const NpcWord *topic;    // The word and other ways to say it
    struct TopicLink *next;  // The next word, or NULL at the end of the list
} TopicLink;

// This puts a new word in the right place in the alphabetical list.
static void insertTopic(TopicLink **place, TopicLink *entry) {
    // We skip the words that come before the new word.
    // We keep track of the link to change in case the new word goes first.
    while (*place != NULL && strcmp((*place)->topic->keyword, entry->topic->keyword) < 0) {
        place = &(*place)->next;
    }
    // Link the new word to the rest of the list before we change the previous link.
    entry->next = *place;
    *place = entry;
}

// This prints the words in alphabetical order with the other phrases we can use.
static void showWordIndex(void) {
    TopicLink links[sizeof npcWords / sizeof npcWords[0]];  // One link for each word in the list
    TopicLink *first = NULL;                              // The list starts empty
    for (size_t i = 0; i < sizeof links / sizeof links[0]; i++) {
        links[i].topic = &npcWords[i];
        insertTopic(&first, &links[i]);
    }

    puts("NPC words and aliases. Type one in bee or goblin chat.");
    for (const TopicLink *p = first; p != NULL; p = p->next) {
        const NpcWord *topic = p->topic;  // The word we are printing
        printf("  %-10s", topic->keyword);
        for (size_t i = 0; i < sizeof topic->aliases / sizeof topic->aliases[0]; i++) {
            if (topic->aliases[i] == NULL) break;
            printf("%s%s", i == 0 ? " " : ", ", topic->aliases[i]);
        }
        putchar('\n');
    }
}

// This records the command and handles the ones we can use on the map and in chat.
static Command processCommand(GameState *game, const char *line, int inChat) {
    Command action = readCommand(inChat ? line + 1 : line);  // Skip the first slash in chat

    if (action == LOAD) {
        CommandHistory previous = game->history;  // Commands we typed before loading
        EncounterView before = gameEncounterView(game, 0);  // Who was nearby before loading
        int loaded = loadGame(game);  // This is 1 if the game loaded

        // If load is our first command, we use the saved history. Otherwise we keep our own.
        if (loaded && previous.count > 0) game->history = previous;
        addHistory(&game->history, line);
        if (!loaded) {
            puts("Load failed. save.txt is missing, unreadable, or invalid.");
            return COMMAND_HANDLED;
        }
        puts("Loaded from save.txt.");
        gameRender(game, before);
        return LOAD;
    }

    // Print the last ten commands before adding this history request to the list.
    if (action == HISTORY) printHistory(&game->history);
    addHistory(&game->history, line);

    switch (action) {
    case HISTORY:
        break;
    case SAVE:
        saveProgress(game);
        break;
    case WORDS:
        showWordIndex();
        break;
    case VIDEO:
        chatVideoShow(&game->chat);
        break;
    case UNKNOWN_COMMAND:
        puts(inChat ? "Enter /help for chat commands." : "Enter ? for help.");
        break;
    default:
        return action;
    }
    return COMMAND_HANDLED;
}

// This looks for the word or phrase the player used when talking to a bee or goblin.
static const NpcWord *findNpcWord(const char *line) {
    char word[COMMAND_LINE_SIZE];  // The words in lowercase
    size_t length = strlen(line);  // How much of the line to check

    // Ignore spaces and punctuation at the end, so "Hello!" also matches "hello".
    while (length > 0 && (strchr(".!?", line[length - 1]) != NULL ||
                           isspace((unsigned char)line[length - 1]))) {
        length--;
    }
    if (!copyLowercase(word, line, length)) return NULL;

    for (size_t index = 0; index < sizeof npcWords / sizeof npcWords[0]; index++) {
        const NpcWord *topic = &npcWords[index];  // The word and phrases we are checking
        if (strcmp(word, topic->keyword) == 0) return topic;
        // All six spaces can be used, so we check the size as well as looking for NULL.
        for (size_t alias = 0; alias < sizeof topic->aliases / sizeof topic->aliases[0] &&
                               topic->aliases[alias] != NULL; alias++) {
            if (strcmp(word, topic->aliases[alias]) == 0) return topic;
        }
    }
    return NULL;
}

// This shows some words the player can try with a bee or goblin.
static void showNpcWords(void) {
    panelLine("Words: move attack charm spell talk");
    panelLine("negotiate  |  Magic word: luma");
    panelLine("Also: torch, chest, guard, flee.");
    panelLine("Try slash, stab, sting or bite.");
    panelLine("Chat plays scenes. /quit for map actions.");
}

// This gets a greeting or an answer from the bee or goblin we are talking to.
static const char *npcChatReply(const GameState *game, ChatKind kind, int index,
                                const char *line) {
    if (kind == BEE_DIALOGUE) {
        const Npc *bee = &game->swarm[index];  // The bee we are talking to
        return line == NULL ? npcTalk(bee, game->turn) : npcReply(bee, line, game->turn);
    }
    return goblinReply(&game->objects[index], line, game->player.torch);
}

// This shows who the player is talking to and which commands work in chat.
static void describeChat(const GameState *game, ChatKind kind, int index,
                         const char *greeting) {
    if (kind == BEE_DIALOGUE) {
        const Npc *bee = &game->swarm[index];  // We show this bee's mood and plan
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
        panelLine("Try torch, bees, goblin or animate.");
    }
    if (kind != GENERAL_CHAT)
        showNpcWords();
    panelLine("/help  /history  /save  /load  /video");
    panelLine("/quit returns to exploration.");
    panelBot();
}

// This saves what the player and the character said and plays the matching scene.
static void replyToNpc(GameState *game, ChatKind kind, int index,
                       const char *speaker, const char *line) {
    const NpcWord *topic = findNpcWord(line);  // The word or phrase we found
    if (topic == NULL) {
        printf("%s: \"Try one of these magic words.\"\n", speaker);
        showNpcWords();
        return;
    }

    int action = topic->action;  // Which animation to play
    // Use the reply in the list if there is one.
    const char *reply = kind == BEE_DIALOGUE ? topic->beeReply : topic->goblinReply;
    if (reply == NULL)
        reply = npcChatReply(game, kind, index, topic->keyword);
    if (action == NPC_TALK_ACTION)
        action = kind == BEE_DIALOGUE ? ACTION_BEE_TALK : ACTION_GOBLIN_TALK;

    chatLogLine(&game->chat, "you", line);
    printf("%s: \"%s\"\n", speaker, reply);
    chatLogLine(&game->chat, speaker, reply);
    playScene(game, action, speaker, reply, kind == GOBLIN_DIALOGUE ? 'g' : '\0');
    scenarioVideoShowById(&game->scenario, topic->scenario, topic->keyword, game->turn);
}

// This gets the bot's answer, saves both messages and shows the pictures.
static void replyToChat(GameState *game, const char *speaker, const char *line) {
    int action = actionForSentence(line, game->turn);  // A matching action, or -1 if there is none
    chatLogLine(&game->chat, "you", line);
    const char *reply = chatBot(line);  // The bot's answer for the replay
    chatBotShow(line);
    chatLogLine(&game->chat, speaker, reply);
    if (action >= 0)
        actionShow(action, game->turn);
    scenarioVideoShow(&game->scenario, line, game->turn);
}

// This keeps asking for input until we get a usable line or the input ends.
static int nextLine(GameState *game, const char *prompt, char line[COMMAND_LINE_SIZE]) {
    for (;;) {
        showPrompt(game, prompt);
        // The result tells us if we got a line, a bad entry or the end of the input.
        InputResult result = readInputLine(stdin, line, COMMAND_LINE_SIZE);
        if (result == INPUT_END) return 0;
        if (result == INPUT_INVALID) {
            addHistory(&game->history, "(invalid input)");
            printf("Invalid input. Use up to %d printable ASCII bytes or tabs.\n",
                   COMMAND_LINE_SIZE - 1);
        } else if (line[0] != '\0') {
            return 1;
        }
    }
}

// This lets the player send messages or use commands while they are in chat.
static void runChat(GameState *game, ChatKind kind, int index) {
    char line[COMMAND_LINE_SIZE];  // What the player just typed

    // We save the speaker's name with their message for the replay.
    const char *speaker = kind == BEE_DIALOGUE ? "bee" : kind == GOBLIN_DIALOGUE ? "goblin" : "bot";
    // This shows the player which chat they are using.
    const char *prompt = kind == BEE_DIALOGUE ? "npc> " :
                         kind == GOBLIN_DIALOGUE ? "goblin> " : "chat> ";

    // The bee or goblin greets the player first. General chat skips this part.
    const char *greeting = kind == GENERAL_CHAT ? NULL : npcChatReply(game, kind, index, NULL);

    describeChat(game, kind, index, greeting);
    if (greeting != NULL) {
        // Choose the talking animation for this character.
        int action = kind == BEE_DIALOGUE ? ACTION_BEE_TALK : ACTION_GOBLIN_TALK;
        chatLogLine(&game->chat, speaker, greeting);
        playScene(game, action, speaker, greeting, '\0');
    }

    while (nextLine(game, prompt, line)) {
        // A slash at the start means the player is giving a command.
        if (line[0] != '/') {
            if (kind == GENERAL_CHAT)
                replyToChat(game, speaker, line);
            else
                replyToNpc(game, kind, index, speaker, line);
            continue;
        }

        switch (processCommand(game, line, 1)) {
        case QUIT:
        case LOAD:
            // The player may be somewhere else after loading. Go back to the map.
            return;
        case COMMAND_HANDLED:
            break;
        case HELP:
            if (kind == GENERAL_CHAT)
                puts("Type a message. /history recalls commands, /video replays chat.");
            else {
                showNpcWords();
                puts("/history recalls commands. /video replays chat.");
            }
            puts("/words lists every NPC topic and alias.");
            puts("/save and /load use save.txt. /quit returns to exploration.");
            break;
        default:
            puts("Enter /help for chat commands.");
            break;
        }
    }
}

// This moves the player one space and tells us if the move worked.
static int move(GameState *game, Command action) {
    Player *player = &game->player;  // The player we are moving
    int x = player->x;  // The column before the move
    int y = player->y;  // The row before the move

    int dx = (action == EAST) - (action == WEST);  // 1 for east, -1 for west, 0 otherwise
    int dy = (action == SOUTH) - (action == NORTH);  // 1 for south, -1 for north, 0 otherwise

    playerMove(player, dx, dy);
    if (player->x == x && player->y == y) {
        puts("A wall blocks the way.");
        return 0;
    }
    return 1;
}

// This handles a map command and returns 1 if the player used a turn.
static int mapCommand(GameState *game, Command action, EncounterView before) {
    switch (action) {
    case NORTH:
    case SOUTH:
    case WEST:
    case EAST:
        return move(game, action);
    case ATTACK:
        gameAttack(game);
        return 1;
    case FIGHT:
        return gameFightGoblin(game, before.goblin);
    case NPC_CHAT:
        if (before.nearestBee < 0) {
            puts("No bee is close enough to hear you.");
        } else {
            runChat(game, BEE_DIALOGUE, before.nearestBee);
        }
        break;
    case GOBLIN_CHAT:
        if (before.goblin < 0) {
            puts("No goblin is close enough to hear you.");
        } else {
            runChat(game, GOBLIN_DIALOGUE, before.goblin);
        }
        break;
    case CHAT:
        runChat(game, GENERAL_CHAT, -1);
        break;
    case HINT:
        gameShowHint(game);
        break;
    case HELP:
        showHelp();
        break;
    default:
        break;
    }
    return 0;
}

// This starts the game and keeps asking the player what to do until the game ends.
int main(void) {
    GameState game;                 // The player's progress in this game
    char line[COMMAND_LINE_SIZE];   // One command at a time

    gameInit(&game);
    puts("BitScene adventure");
    showHelp();
    gameRender(&game, (EncounterView){.nearestBee = -1, .goblin = -1});

    while (game.player.health > 0 && !feof(stdin) && !ferror(stdin)) {
        if (!nextLine(&game, "> ", line)) break;

        Command action = processCommand(&game, line, 0);  // Check the commands that also work in chat
        if (action == QUIT) break;
        if (action == LOAD || action == COMMAND_HANDLED) continue;

        EncounterView before = gameEncounterView(&game, 0);  // Who was close before this turn
        // The bees and stars only move if the player's command used a turn.
        if (mapCommand(&game, action, before)) {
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


