// make.h: makes the game from the player's WAD, in a thread of its own (make.c).
#pragma once
#include <SDL3/SDL.h>
#include <stdbool.h>

#define FOLDER_MAX 2048
#define PATH_SIZE 4096

extern char kit[FOLDER_MAX], home[FOLDER_MAX]; // the package's kit folder (read only), the game's folder

// The WAD is Cubello (USA): true, else why not in `why`.
bool wad_check(const char *file, char *why, size_t size);
// The first Cubello WAD in a folder; `why` is left alone if there is no WAD at all.
bool wad_find(const char *folder, char *file, size_t size, char *why, size_t why_size);
bool data_whole(void); // home/game has all of the game's files, unharmed

enum { MAKE_BUSY, MAKE_DONE, MAKE_FAILED };
void make_start(const char *wad); // "" : from home/game
int make_state(int *percent, char *said, size_t size);
void make_stop(void); // stops its programs and waits for it
