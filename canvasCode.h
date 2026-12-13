#ifndef CANVASCODE_H
#define CANVASCODE_H

#define ROWS 12
#define COLS 40

void wipeCanvas(char grid[ROWS][COLS]);

void printCanvas(const char grid[ROWS][COLS]);

void stampChar(char grid[ROWS][COLS], int row, int col, char symbol);

char intensityToChar(int intensity);

#endif