/*
** vita-overlay.h
**
** The in-game "Desktop" for the PS Vita build of OneShot.
**
** OneShot's puzzles reach outside the game window: files appear in your
** Documents folder, clues are set as your wallpaper, the Journal is a
** separate program, and one puzzle has you drag the game window off the
** edge of the screen. The Vita has no desktop, so this overlay provides
** one. It opens when the player taps either black bar beside the game
** (or double-taps the rear touchpad, or holds L+R for a second), pauses
** the game, and offers:
**
**   Files      browse Documents, read .txt files, view images, and move
**              files and folders between folders
**   Journal    the Journal's current page (Journal.active? becomes true)
**   Wallpaper  the current wallpaper
**   Window     move the game window, partly off the screen if you like
**   Close      close OneShot, as closing its window would on a PC
**
** Everything runs on the RGSS thread, inside Graphics::update.
*/

#ifndef VITA_OVERLAY_H
#define VITA_OVERLAY_H

namespace VitaOverlay
{
	/* Poll touch input; true when the player asked for the Desktop */
	bool requested();

	/* Show the Desktop until the player returns to the game */
	void run();

	/* Niko walking off the bottom of the screen, after Niko.do_your_thing,
	 * shown once the game has closed (as on a PC desktop) */
	void playNikoExit();
}

#endif /* VITA_OVERLAY_H */
