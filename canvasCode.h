#ifndef CANVASCODE_H
#define CANVASCODE_H

// The map has 12 rows.
#define ROWS 12
// Each row has 40 columns.
#define COLS 40

// This clears every map cell.
void wipeCanvas(char grid[ROWS][COLS]);

// This prints the map without changing its cells.
void printCanvas(const char grid[ROWS][COLS]);

// This draws one mark if its row and column are in range.
void stampChar(char grid[ROWS][COLS], int row, int col, char symbol);

// This maps a brightness value to a printable character.
char intensityToChar(int intensity);

#endif