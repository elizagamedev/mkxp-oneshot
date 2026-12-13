/*
** vita-platform.h
**
** PS Vita platform layer for mkxp-oneshot.
**
** Game data lives in VITA_DATA_DIR (the user copies their own copy of
** OneShot there). Saves and the files the game writes "to your desktop"
** live in subfolders of it.
*/

#ifndef VITA_PLATFORM_H
#define VITA_PLATFORM_H

#ifdef __vita__

#include <string>

#define VITA_DATA_DIR "ux0:data/oneshot"

/* Call first thing in main(): clocks, working directory, folders. */
void vitaPlatformInit();

/* Absolute paths, without trailing slash. */
std::string vitaDataPath();  /* game files: ux0:data/oneshot */
std::string vitaSavePath();  /* saves:      ux0:data/oneshot/save */
std::string vitaDocsPath();  /* stands in for the user's Documents folder */

/* System settings */
std::string vitaUserName();  /* PSN online ID / system username */
std::string vitaLanguage();  /* POSIX-style code, e.g. "en_US", "ja_JP" */

/* File name the scripts use for the Journal (see vitaPlatformInit). */
const char *vitaJournalName();

#endif /* __vita__ */

#endif /* VITA_PLATFORM_H */
