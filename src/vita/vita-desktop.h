/*
** vita-desktop.h
**
** State of OneShot's "outside the game" features on the PS Vita.
**
** On a PC, OneShot changes the desktop wallpaper, talks to a separate
** Journal program and lets Niko walk out onto the desktop. The Vita has no
** desktop, so the Ruby modules (Wallpaper, Journal, Niko) record what they
** were asked to show here, and the in-game Desktop overlay displays it.
**
** All accessors are thread-safe (RGSS thread writes, overlay reads).
*/

#ifndef VITA_DESKTOP_H
#define VITA_DESKTOP_H

#include <string>

namespace VitaDesktop
{
	void init();

	/* Wallpaper.set / Wallpaper.reset. Empty name means the user's own wallpaper. */
	void setWallpaper(const std::string &name, int color);
	void resetWallpaper();
	bool wallpaper(std::string &name, int &color);   /* false when reset */

	/* Journal.set: the page the Journal shows ("" closes it), and the
	 * language last given to Journal.setLang ("" or "en" means English) */
	void setJournalPage(const std::string &page);
	std::string journalPage();
	void setJournalLang(const std::string &lang);
	std::string journalLang();
	/* Path of the page image, relative to the game folder, as the desktop
	 * Journal resolves it: Journal/<page>.png, or Journal/<LANG>/<page>.png */
	std::string journalImagePath(const std::string &page, const std::string &lang);
	/* Journal.active? is true once the player has opened the Journal */
	void setJournalOpened(bool opened);
	bool journalOpened();

	/* Niko.get_ready / Niko.do_your_thing (the ending) */
	void setNikoState(int state);
	int nikoState();
	enum { NIKO_NONE = 0, NIKO_READY = 1, NIKO_LEAVING = 2 };
}

#endif /* VITA_DESKTOP_H */
