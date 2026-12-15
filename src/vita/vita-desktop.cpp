/*
** vita-desktop.cpp
**
** See vita-desktop.h.
*/

#include "vita-desktop.h"

#include <SDL_mutex.h>

namespace
{
	SDL_mutex *mutex = 0;

	bool g_wallpaperSet = false;
	std::string g_wallpaperName;
	int g_wallpaperColor = 0;

	std::string g_journalPage;
	std::string g_journalLang;
	bool g_journalOpened = false;

	int g_nikoState = VitaDesktop::NIKO_NONE;

	struct Lock
	{
		Lock()  { SDL_LockMutex(mutex); }
		~Lock() { SDL_UnlockMutex(mutex); }
	};
}

namespace VitaDesktop
{

void init()
{
	if (!mutex)
		mutex = SDL_CreateMutex();
}

void setWallpaper(const std::string &name, int color)
{
	Lock l;
	g_wallpaperSet = true;
	g_wallpaperName = name;
	g_wallpaperColor = color;
}

void resetWallpaper()
{
	Lock l;
	g_wallpaperSet = false;
	g_wallpaperName.clear();
	g_wallpaperColor = 0;
}

bool wallpaper(std::string &name, int &color)
{
	Lock l;
	name = g_wallpaperName;
	color = g_wallpaperColor;
	return g_wallpaperSet;
}

void setJournalPage(const std::string &page)
{
	Lock l;
	g_journalPage = page;
}

std::string journalPage()
{
	Lock l;
	return g_journalPage;
}

void setJournalLang(const std::string &lang)
{
	Lock l;
	g_journalLang = lang;
}

std::string journalLang()
{
	Lock l;
	return g_journalLang;
}

std::string journalImagePath(const std::string &page, const std::string &lang)
{
	if (lang.empty() || lang == "en")
		return "Journal/" + page + ".png";

	std::string dir = lang;
	for (size_t i = 0; i < dir.size(); ++i)
		if (dir[i] >= 'a' && dir[i] <= 'z')
			dir[i] = dir[i] - 'a' + 'A';
	return "Journal/" + dir + "/" + page + ".png";
}

void setJournalOpened(bool opened)
{
	Lock l;
	g_journalOpened = opened;
}

bool journalOpened()
{
	Lock l;
	return g_journalOpened;
}

void setNikoState(int state)
{
	Lock l;
	g_nikoState = state;
}

int nikoState()
{
	Lock l;
	return g_nikoState;
}

}
