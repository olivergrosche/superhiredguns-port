#ifndef HG_IMPORT_H
#define HG_IMPORT_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
bool import_ok(const char *dir);                                        /* is the game there, as far as the port needs it? */
bool import_zip(const char *zip, const char *dst);                      /* a folder of the game in a ZIP, or its disks */
bool import_search(const char *root, const char *dst, int depth);       /* folder, disk images (ADF) or ZIP below root */
bool import_files(const char *const *file, int n, const char *dst);     /* what the player has picked: the disks, a ZIP or any file of the installed game */
bool import_settle(const char *dst, const char *data);                  /* a copy counts only once it is complete: takes the place of the data folder */
typedef struct { uint8_t good, bad; bool alien, packed, unwritable, torn, broken; } ImportWhy;     /* why import_files() found no complete game: disks 1-5 as bits that were read, that are damaged; a disk of something else; a kind of archive nobody can open here; no room or no right to write; a damaged ZIP; everything was there, but the game cannot read it (set by the caller) */
extern ImportWhy import_why;
extern const char *import_skip;                                         /* a folder that is not searched: game files that turned out to be broken */
void import_clear(const char *dst);                                     /* removes a copy that was not completed */
#endif
