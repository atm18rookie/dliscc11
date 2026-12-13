#ifndef CANVASCODE_H
#define CANVASCODE_H

// The top left corner is row 0, column 0.
#define ROWS 12    // The number of map rows
#define COLS 40    // The number of spaces in each row

// Clear the map by filling it with spaces.
void wipeCanvas(char grid[ROWS][COLS]);

// Print each row on its own line.
void printCanvas(const char grid[ROWS][COLS]);

// Draw a symbol if its row and column are on the map.
void stampChar(char grid[ROWS][COLS], int row, int col, char symbol);

// Choose a symbol for a brightness level from 0 to 255.
char intensityToChar(int intensity);

#endif

