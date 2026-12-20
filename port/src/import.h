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
void import_clear(const char *dst);                                     /* removes a copy that was not completed */
#endif
