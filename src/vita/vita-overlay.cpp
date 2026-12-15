/*
** vita-overlay.cpp
**
** The in-game Desktop for the PS Vita build of OneShot. See vita-overlay.h.
*/

#include "vita-overlay.h"
#include "vita-desktop.h"
#include "vita-platform.h"

#include "sharedstate.h"
#include "graphics.h"
#include "bitmap.h"
#include "font.h"
#include "etc.h"
#include "etc-internal.h"
#include "eventthread.h"
#include "oneshot.h"
#include "exception.h"
#include "debugwriter.h"

#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <psp2/io/dirent.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>

#include <SDL_image.h>

#include <algorithm>
#include <cstdlib>
#include <strings.h>
#include <string>
#include <vector>
#include <stdio.h>
#include <string.h>

namespace
{

/* ------------------------------------------------------------------ Layout */

const int SCREEN_W = 960;
const int SCREEN_H = 544;
const int BAR_H    = 44;   /* tab bar */
const int HINT_H   = 36;   /* button hints */
const int CONTENT_Y = BAR_H;
const int CONTENT_H = SCREEN_H - BAR_H - HINT_H;
const int ROW_H    = 30;
const int MARGIN   = 20;

/* The game window is 640x480; the Vita screen is the "desktop" */
const int GAME_W = 640;
const int GAME_H = 480;
const int WIN_CENTER_X = (SCREEN_W - GAME_W) / 2;
const int WIN_CENTER_Y = (SCREEN_H - GAME_H) / 2;
const int WIN_KEEP_VISIBLE = 40; /* like a title bar, some of it stays on screen */

Vec4 rgb(int r, int g, int b, int a = 255)
{
	return Vec4(r / 255.f, g / 255.f, b / 255.f, a / 255.f);
}

const Vec4 COL_BG       = rgb(22, 18, 32);
const Vec4 COL_BAR      = rgb(42, 34, 60);
const Vec4 COL_TAB_ON   = rgb(236, 186, 64);
const Vec4 COL_SELECT   = rgb(78, 62, 108);
const Vec4 COL_PANEL    = rgb(32, 26, 46);

enum Tab
{
	TAB_FILES,
	TAB_JOURNAL,
	TAB_WALLPAPER,
	TAB_WINDOW,
	TAB_CLOSE,
	TAB_COUNT
};

const char *const TAB_NAMES[TAB_COUNT] =
{
	"Files", "Journal", "Wallpaper", "Window", "Close game"
};

/* ------------------------------------------------------------------- Input */

struct Input
{
	uint32_t buttons = 0, prev = 0;
	int lx = 128, ly = 128;
	int repeatFrames = 0;

	/* Front touch, in screen pixels */
	bool touching = false, wasTouching = false;
	int tx = 0, ty = 0, startX = 0, startY = 0, lastX = 0, lastY = 0;
	bool tap = false;   /* touch released close to where it began */

	void poll()
	{
		SceCtrlData pad;
		memset(&pad, 0, sizeof(pad));
		sceCtrlPeekBufferPositive(0, &pad, 1);
		prev = buttons;
		buttons = pad.buttons;
		lx = pad.lx;
		ly = pad.ly;

		if (buttons & (SCE_CTRL_UP | SCE_CTRL_DOWN))
			++repeatFrames;
		else
			repeatFrames = 0;

		SceTouchData t;
		memset(&t, 0, sizeof(t));
		sceTouchPeek(SCE_TOUCH_PORT_FRONT, &t, 1);
		wasTouching = touching;
		touching = t.reportNum > 0;
		tap = false;
		lastX = tx;
		lastY = ty;
		if (touching)
		{
			tx = t.report[0].x / 2;
			ty = t.report[0].y / 2;
			if (!wasTouching)
			{
				startX = lastX = tx;
				startY = lastY = ty;
			}
		}
		else if (wasTouching)
		{
			tap = std::abs(tx - startX) < 24 && std::abs(ty - startY) < 24;
		}
	}

	bool pressed(uint32_t b) const { return (buttons & b) && !(prev & b); }
	bool held(uint32_t b) const { return (buttons & b) != 0; }

	/* Press, then auto-repeat while held (for list navigation) */
	bool repeat(uint32_t b) const
	{
		if (pressed(b))
			return true;
		return held(b) && repeatFrames > 18 && (repeatFrames % 4) == 0;
	}

	bool anyHeld() const { return buttons != 0 || touching; }
};

bool inRect(int x, int y, const IntRect &r)
{
	return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

/* --------------------------------------------------------------- Files etc */

struct Entry
{
	std::string name;
	bool dir;
};

bool entryLess(const Entry &a, const Entry &b)
{
	if (a.dir != b.dir)
		return a.dir;
	return strcasecmp(a.name.c_str(), b.name.c_str()) < 0;
}

std::vector<Entry> listDir(const std::string &path)
{
	std::vector<Entry> out;
	SceUID d = sceIoDopen(path.c_str());
	if (d < 0)
		return out;

	SceIoDirent ent;
	memset(&ent, 0, sizeof(ent));
	while (sceIoDread(d, &ent) > 0)
	{
		std::string name(ent.d_name);
		if (name != "." && name != "..")
		{
			Entry e;
			e.name = name;
			e.dir = SCE_S_ISDIR(ent.d_stat.st_mode);
			out.push_back(e);
		}
		memset(&ent, 0, sizeof(ent));
	}
	sceIoDclose(d);

	std::sort(out.begin(), out.end(), entryLess);
	return out;
}

bool pathExists(const std::string &path)
{
	SceIoStat st;
	return sceIoGetstat(path.c_str(), &st) >= 0;
}

bool readFile(const std::string &path, std::string &out)
{
	FILE *f = fopen(path.c_str(), "rb");
	if (!f)
		return false;
	char buf[4096];
	size_t n;
	out.clear();
	while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
	{
		out.append(buf, n);
		if (out.size() > 256 * 1024)
			break;
	}
	fclose(f);
	return true;
}

std::string lowerExt(const std::string &name)
{
	size_t dot = name.rfind('.');
	if (dot == std::string::npos)
		return std::string();
	std::string ext = name.substr(dot + 1);
	for (size_t i = 0; i < ext.size(); ++i)
		ext[i] = tolower(static_cast<unsigned char>(ext[i]));
	return ext;
}

std::string baseName(const std::string &path)
{
	size_t slash = path.rfind('/');
	return slash == std::string::npos ? path : path.substr(slash + 1);
}

std::string parentDir(const std::string &path)
{
	size_t slash = path.rfind('/');
	return slash == std::string::npos ? path : path.substr(0, slash);
}

/* Load an image file as a Bitmap no larger than maxW x maxH. 0 on failure. */
Bitmap *loadImage(const std::string &path, int maxW = 1024, int maxH = 1024)
{
	SDL_Surface *s = IMG_Load(path.c_str());
	if (!s)
		return 0;

	if (s->w > maxW || s->h > maxH)
	{
		float k = std::min(maxW / (float)s->w, maxH / (float)s->h);
		int w = std::max(1, (int)(s->w * k));
		int h = std::max(1, (int)(s->h * k));

		SDL_Surface *conv = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_ABGR8888, 0);
		SDL_FreeSurface(s);
		if (!conv)
			return 0;
		SDL_Surface *scaled = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ABGR8888);
		if (!scaled)
		{
			SDL_FreeSurface(conv);
			return 0;
		}
		SDL_SetSurfaceBlendMode(conv, SDL_BLENDMODE_NONE);
		SDL_BlitScaled(conv, 0, scaled, 0);
		SDL_FreeSurface(conv);
		s = scaled;
	}

	try
	{
		return new Bitmap(s);
	}
	catch (const Exception &e)
	{
		Debug() << "Desktop: cannot load" << path << ":" << e.msg;
		return 0;
	}
}

/* Largest rect with the image's aspect ratio that fits in box, centered.
 * Small images are enlarged at most 2x. */
IntRect fitRect(int w, int h, const IntRect &box)
{
	float k = std::min(box.w / (float)w, box.h / (float)h);
	k = std::min(k, 2.0f);
	int dw = std::max(1, (int)(w * k));
	int dh = std::max(1, (int)(h * k));
	return IntRect(box.x + (box.w - dw) / 2, box.y + (box.h - dh) / 2, dw, dh);
}

/* Length in bytes of the UTF-8 sequence starting with byte c */
size_t utf8Len(unsigned char c)
{
	if (c < 0x80) return 1;
	if ((c >> 5) == 0x6) return 2;
	if ((c >> 4) == 0xE) return 3;
	if ((c >> 3) == 0x1E) return 4;
	return 1;
}

/* ----------------------------------------------------------------- Overlay */

class Overlay
{
public:
	Overlay();
	~Overlay();

	void run();

private:
	Graphics &gfx;
	Bitmap *canvas;
	Font *font;
	Font *smallFont;
	Input in;
	bool dirty;
	Tab tab;

	/* Files */
	std::string root, cwd;
	std::vector<Entry> entries;
	int sel, scroll;
	std::string held;            /* path picked up to move; "" if none */
	enum { VIEW_LIST, VIEW_TEXT, VIEW_IMAGE } view;
	std::string viewName;
	std::vector<std::string> textLines;
	int textScroll;
	Bitmap *viewImage;
	std::string status;

	/* Journal / Wallpaper */
	Bitmap *journalImg;
	std::string journalLoaded;
	Bitmap *wallImg;
	std::string wallLoaded;
	int wallColor;
	bool wallSet;

	/* Window */
	int winX, winY;
	bool winMoved;

	/* Helpers */
	void text(const IntRect &r, const std::string &s, int align = Bitmap::Left, bool small = false);
	void setStatus(const std::string &s) { status = s; dirty = true; }

	/* Files */
	void refreshDir();
	void openSelected();
	void goUp();
	void pickUp();
	void putHere();
	void closeViewer();
	void wrapText(const std::string &s, int maxW);
	bool updateFiles();
	void drawFiles();

	/* Journal / Wallpaper */
	void refreshJournal();
	void refreshWallpaper();
	void drawJournal();
	void drawWallpaper();

	/* Window */
	void moveWindow(int dx, int dy);
	void updateWindow();
	void drawWindowTab();

	/* Close */
	bool updateClose();
	void drawClose();

	void drawFrame();
	void drawCanvas();
	void waitForRelease();
};

Overlay::Overlay()
	: gfx(shState->graphics()),
	  canvas(0), font(0), smallFont(0),
	  dirty(true), tab(TAB_FILES),
	  sel(0), scroll(0), view(VIEW_LIST), textScroll(0), viewImage(0),
	  journalImg(0), wallImg(0), wallColor(0), wallSet(false),
	  winX(WIN_CENTER_X), winY(WIN_CENTER_Y), winMoved(false)
{
	canvas = new Bitmap(SCREEN_W, SCREEN_H);

	Color white(255, 255, 255, 255);
	font = new Font(0, 20);
	font->setColor(white);
	font->setOutline(false);
	font->setShadow(false);
	smallFont = new Font(0, 16);
	smallFont->setColor(white);
	smallFont->setOutline(false);
	smallFont->setShadow(false);
	canvas->setInitFont(font);

	root = vitaDocsPath();
	cwd = root;
	refreshDir();

	/* Show what changed most recently, like the desktop would */
	if (!VitaDesktop::journalPage().empty())
		tab = TAB_JOURNAL;
}

Overlay::~Overlay()
{
	delete viewImage;
	delete journalImg;
	delete wallImg;
	delete canvas;
	delete font;
	delete smallFont;
}

void Overlay::text(const IntRect &r, const std::string &s, int align, bool small)
{
	if (s.empty())
		return;
	canvas->setInitFont(small ? smallFont : font);
	canvas->drawText(r, s.c_str(), align);
	canvas->setInitFont(font);
}

/* ----------------------------------------------------------------- Files */

void Overlay::refreshDir()
{
	entries = listDir(cwd);
	if (cwd != root)
	{
		Entry up;
		up.name = "..";
		up.dir = true;
		entries.insert(entries.begin(), up);
	}
	sel = std::min(sel, std::max(0, (int)entries.size() - 1));
	scroll = std::min(scroll, sel);
	dirty = true;
}

void Overlay::goUp()
{
	if (cwd == root)
		return;
	std::string from = baseName(cwd);
	cwd = parentDir(cwd);
	sel = 0;
	scroll = 0;
	refreshDir();
	for (size_t i = 0; i < entries.size(); ++i)
		if (entries[i].name == from)
			sel = i;
}

void Overlay::wrapText(const std::string &s, int maxW)
{
	textLines.clear();
	canvas->setInitFont(font);

	std::string line;
	size_t lastSpace = std::string::npos; /* in line */
	size_t i = 0;
	while (i < s.size())
	{
		unsigned char c = s[i];
		if (c == '\r') { ++i; continue; }
		if (c == '\t') c = ' ';
		if (c == '\n')
		{
			textLines.push_back(line);
			line.clear();
			lastSpace = std::string::npos;
			++i;
			continue;
		}

		size_t n = std::min(utf8Len(c), s.size() - i);
		std::string ch = (c == ' ') ? std::string(" ") : s.substr(i, n);
		std::string candidate = line + ch;

		if (!line.empty() && canvas->textSize(candidate.c_str()).w > maxW)
		{
			if (lastSpace != std::string::npos && ch != " ")
			{
				/* Break at the last space */
				textLines.push_back(line.substr(0, lastSpace));
				line = line.substr(lastSpace + 1) + ch;
			}
			else
			{
				textLines.push_back(line);
				line = (ch == " ") ? std::string() : ch;
			}
			lastSpace = std::string::npos;
		}
		else
		{
			if (ch == " ")
				lastSpace = line.size();
			line = candidate;
		}
		i += n;
	}
	if (!line.empty())
		textLines.push_back(line);
}

void Overlay::openSelected()
{
	if (entries.empty())
		return;
	const Entry &e = entries[sel];

	if (e.name == "..")
	{
		goUp();
		return;
	}

	std::string path = cwd + "/" + e.name;

	if (e.dir)
	{
		cwd = path;
		sel = 0;
		scroll = 0;
		refreshDir();
		return;
	}

	std::string ext = lowerExt(e.name);
	if (ext == "png" || ext == "bmp" || ext == "jpg" || ext == "jpeg")
	{
		delete viewImage;
		viewImage = loadImage(path);
		if (!viewImage)
		{
			setStatus("Can't open this image.");
			return;
		}
		view = VIEW_IMAGE;
		viewName = e.name;
		dirty = true;
		return;
	}

	if (ext == "txt" || ext == "oneshot" || ext == "md" || ext == "ini" || ext.empty())
	{
		std::string data;
		if (!readFile(path, data))
		{
			setStatus("Can't open this file.");
			return;
		}
		/* Skip a UTF-8 byte order mark */
		if (data.size() >= 3 && (unsigned char)data[0] == 0xEF
		    && (unsigned char)data[1] == 0xBB && (unsigned char)data[2] == 0xBF)
			data.erase(0, 3);
		wrapText(data, SCREEN_W - 2 * MARGIN);
		view = VIEW_TEXT;
		viewName = e.name;
		textScroll = 0;
		dirty = true;
		return;
	}

	setStatus("This file can't be opened here.");
}

void Overlay::closeViewer()
{
	view = VIEW_LIST;
	delete viewImage;
	viewImage = 0;
	textLines.clear();
	dirty = true;
}

void Overlay::pickUp()
{
	if (entries.empty() || entries[sel].name == "..")
		return;
	held = cwd + "/" + entries[sel].name;
	setStatus("Picked up " + entries[sel].name + ". Go to a folder and press Square to put it there.");
}

void Overlay::putHere()
{
	if (held.empty())
	{
		setStatus("Nothing to put here. Pick up a file or folder with Triangle first.");
		return;
	}

	std::string name = baseName(held);
	std::string dest = cwd + "/" + name;

	if (!pathExists(held))
	{
		held.clear();
		setStatus(name + " isn't there any more.");
		return;
	}
	if (parentDir(held) == cwd)
	{
		setStatus(name + " is already in this folder.");
		return;
	}
	/* A folder can't go inside itself */
	if (cwd == held || cwd.compare(0, held.size() + 1, held + "/") == 0)
	{
		setStatus("A folder can't be moved into itself.");
		return;
	}
	if (pathExists(dest))
	{
		setStatus("This folder already has something called " + name + ".");
		return;
	}

	int r = sceIoRename(held.c_str(), dest.c_str());
	if (r < 0)
	{
		char buf[96];
		snprintf(buf, sizeof(buf), "Couldn't move %s (error 0x%08X).", name.c_str(), (unsigned)r);
		setStatus(buf);
		return;
	}

	held.clear();
	refreshDir();
	for (size_t i = 0; i < entries.size(); ++i)
		if (entries[i].name == name)
			sel = i;
	setStatus("Moved " + name + " here.");
}

/* Returns true if the overlay should close */
bool Overlay::updateFiles()
{
	const int listTop = CONTENT_Y + ROW_H + 6;
	const int rows = (CONTENT_H - ROW_H - 12) / ROW_H;

	if (view == VIEW_TEXT)
	{
		const int textRows = (CONTENT_H - ROW_H - 12) / ROW_H;
		int maxScroll = std::max(0, (int)textLines.size() - textRows);
		if (in.repeat(SCE_CTRL_DOWN) && textScroll < maxScroll) { ++textScroll; dirty = true; }
		if (in.repeat(SCE_CTRL_UP) && textScroll > 0) { --textScroll; dirty = true; }
		if (in.touching && in.wasTouching && inRect(in.tx, in.ty, IntRect(0, CONTENT_Y, SCREEN_W, CONTENT_H)))
		{
			int d = (in.lastY - in.ty) / 8;
			if (d)
			{
				textScroll = std::max(0, std::min(maxScroll, textScroll + d));
				dirty = true;
			}
		}
		if (in.pressed(SCE_CTRL_CIRCLE) || in.pressed(SCE_CTRL_CROSS))
			closeViewer();
		return false;
	}

	if (view == VIEW_IMAGE)
	{
		if (in.pressed(SCE_CTRL_CIRCLE) || in.pressed(SCE_CTRL_CROSS) || in.tap)
			closeViewer();
		return false;
	}

	if (!entries.empty())
	{
		if (in.repeat(SCE_CTRL_DOWN)) { sel = (sel + 1) % entries.size(); dirty = true; }
		if (in.repeat(SCE_CTRL_UP)) { sel = (sel + entries.size() - 1) % entries.size(); dirty = true; }
	}
	if (sel < scroll) scroll = sel;
	if (sel >= scroll + rows) scroll = sel - rows + 1;

	if (in.pressed(SCE_CTRL_CROSS))
		openSelected();
	else if (in.pressed(SCE_CTRL_TRIANGLE))
		pickUp();
	else if (in.pressed(SCE_CTRL_SQUARE))
		putHere();
	else if (in.pressed(SCE_CTRL_CIRCLE))
	{
		if (cwd == root)
			return true;
		goUp();
	}

	/* Touch: tap a row to select it, tap the selected row to open it */
	if (in.tap && in.ty >= listTop && in.ty < listTop + rows * ROW_H)
	{
		int row = scroll + (in.ty - listTop) / ROW_H;
		if (row < (int)entries.size())
		{
			if (row == sel)
				openSelected();
			else
				sel = row;
			dirty = true;
		}
	}
	return false;
}

void Overlay::drawFiles()
{
	std::string shown = "Documents" + cwd.substr(root.size());

	if (view == VIEW_TEXT)
	{
		text(IntRect(MARGIN, CONTENT_Y + 4, SCREEN_W - 2 * MARGIN, ROW_H), shown + "/" + viewName);
		const int rows = (CONTENT_H - ROW_H - 12) / ROW_H;
		for (int i = 0; i < rows && textScroll + i < (int)textLines.size(); ++i)
			text(IntRect(MARGIN, CONTENT_Y + ROW_H + 6 + i * ROW_H, SCREEN_W - 2 * MARGIN, ROW_H),
			     textLines[textScroll + i]);
		return;
	}

	if (view == VIEW_IMAGE && viewImage)
	{
		text(IntRect(MARGIN, CONTENT_Y + 4, SCREEN_W - 2 * MARGIN, ROW_H), shown + "/" + viewName);
		IntRect box(MARGIN, CONTENT_Y + ROW_H + 6, SCREEN_W - 2 * MARGIN, CONTENT_H - ROW_H - 12);
		canvas->fillRect(box, COL_PANEL);
		canvas->stretchBlt(fitRect(viewImage->width(), viewImage->height(), box),
		                   *viewImage, viewImage->rect());
		return;
	}

	text(IntRect(MARGIN, CONTENT_Y + 4, SCREEN_W - 2 * MARGIN, ROW_H), shown);

	const int listTop = CONTENT_Y + ROW_H + 6;
	const int rows = (CONTENT_H - ROW_H - 12) / ROW_H;

	if (entries.empty())
	{
		text(IntRect(MARGIN, listTop, SCREEN_W - 2 * MARGIN, ROW_H), "(empty)");
	}

	for (int i = 0; i < rows && scroll + i < (int)entries.size(); ++i)
	{
		const Entry &e = entries[scroll + i];
		IntRect row(MARGIN, listTop + i * ROW_H, SCREEN_W - 2 * MARGIN, ROW_H);
		if (scroll + i == sel)
			canvas->fillRect(row, COL_SELECT);

		std::string label = e.name == ".." ? "..  (up)" : (e.dir ? "[" + e.name + "]" : e.name);
		if (!held.empty() && cwd + "/" + e.name == held)
			label += "   (picked up)";
		text(IntRect(row.x + 10, row.y + 3, row.w - 20, ROW_H - 4), label);
	}
}

/* --------------------------------------------------- Journal and wallpaper */

void Overlay::refreshJournal()
{
	std::string page = VitaDesktop::journalPage();
	std::string lang = VitaDesktop::journalLang();

	/* With no page set, the Journal opens on its default page, or on the
	 * "you've been here before" page if a past playthrough left a save */
	if (page.empty())
	{
		page = "default";
		std::string save = vitaDocsPath() + "/Oneshot/save_progress.oneshot";
		std::string data;
		if (readFile(save, data) && data.size() >= 8)
		{
			std::string tail = data.substr(data.size() - 8);
			size_t a = tail.find('['), b = tail.find(']');
			if (a != std::string::npos && b != std::string::npos && b > a)
			{
				page = "save";
				lang = tail.substr(a + 1, b - a - 1);
				if (lang == "en_US")
					lang = "en";
			}
		}
	}

	std::string key = page + "|" + lang;
	if (key == journalLoaded)
		return;
	journalLoaded = key;
	dirty = true;

	delete journalImg;
	journalImg = loadImage(vitaDataPath() + "/" + VitaDesktop::journalImagePath(page, lang));
	if (!journalImg)
		journalImg = loadImage(vitaDataPath() + "/" + VitaDesktop::journalImagePath(page, ""));
}

void Overlay::refreshWallpaper()
{
	std::string name;
	int color = 0;
	bool set = VitaDesktop::wallpaper(name, color);

	std::string key = set ? name : std::string();
	if (set == wallSet && key == wallLoaded && color == wallColor)
		return;
	wallSet = set;
	wallLoaded = key;
	wallColor = color;
	dirty = true;

	delete wallImg;
	wallImg = 0;
	if (!set)
		return;

	/* Windows builds use Wallpaper/<name>.bmp; Linux and macOS use .png and
	 * swap a trailing "w32" for "unix". Accept whichever the game files have. */
	std::string unixName = name;
	size_t w32 = unixName.find("w32");
	if (w32 != std::string::npos)
		unixName.replace(unixName.size() - 3, 3, "unix");

	const std::string dir = vitaDataPath() + "/Wallpaper/";
	const std::string candidates[] = {
		dir + name + ".png", dir + unixName + ".png", dir + name + ".bmp"
	};
	for (size_t i = 0; i < 3 && !wallImg; ++i)
		wallImg = loadImage(candidates[i]);
}

void Overlay::drawJournal()
{
	IntRect box(MARGIN, CONTENT_Y + 6, SCREEN_W - 2 * MARGIN, CONTENT_H - 12);
	if (!journalImg)
	{
		text(IntRect(MARGIN, CONTENT_Y + 40, SCREEN_W - 2 * MARGIN, ROW_H),
		     "The Journal's pages weren't found.", Bitmap::Center);
		text(IntRect(MARGIN, CONTENT_Y + 40 + ROW_H, SCREEN_W - 2 * MARGIN, ROW_H),
		     "Copy them to ux0:data/oneshot/Journal (see the README).", Bitmap::Center);
		return;
	}
	canvas->fillRect(box, COL_PANEL);
	canvas->stretchBlt(fitRect(journalImg->width(), journalImg->height(), box),
	                   *journalImg, journalImg->rect());
}

void Overlay::drawWallpaper()
{
	IntRect box(MARGIN, CONTENT_Y + 6, SCREEN_W - 2 * MARGIN, CONTENT_H - 12);

	if (!wallSet)
	{
		canvas->fillRect(box, COL_PANEL);
		text(IntRect(box.x, box.y + box.h / 2 - ROW_H / 2, box.w, ROW_H),
		     "Your usual wallpaper.", Bitmap::Center);
		return;
	}

	/* The background colour around the picture, 0xRRGGBB */
	canvas->fillRect(box, rgb((wallColor >> 16) & 0xFF, (wallColor >> 8) & 0xFF, wallColor & 0xFF));

	if (!wallImg)
	{
		text(IntRect(box.x, box.y + box.h / 2 - ROW_H / 2, box.w, ROW_H),
		     "Wallpaper image " + wallLoaded + " not found in Wallpaper/.", Bitmap::Center);
		return;
	}
	/* Desktops stretch the wallpaper to fill the screen */
	IntRect fit = fitRect(wallImg->width(), wallImg->height(), box);
	canvas->stretchBlt(fit, *wallImg, wallImg->rect());
}

/* ------------------------------------------------------------------ Window */

void Overlay::moveWindow(int dx, int dy)
{
	if (!dx && !dy)
		return;
	winX = std::max(WIN_KEEP_VISIBLE - GAME_W, std::min(SCREEN_W - WIN_KEEP_VISIBLE, winX + dx));
	winY = std::max(WIN_KEEP_VISIBLE - GAME_H, std::min(SCREEN_H - WIN_KEEP_VISIBLE, winY + dy));
	winMoved = true;
	shState->oneshot().setWindowPos(winX, winY);
}

void Overlay::updateWindow()
{
	int dx = 0, dy = 0;
	const int step = 6;
	if (in.held(SCE_CTRL_LEFT))  dx -= step;
	if (in.held(SCE_CTRL_RIGHT)) dx += step;
	if (in.held(SCE_CTRL_UP))    dy -= step;
	if (in.held(SCE_CTRL_DOWN))  dy += step;

	/* Left stick, with a dead zone */
	if (std::abs(in.lx - 128) > 24) dx += (in.lx - 128) / 12;
	if (std::abs(in.ly - 128) > 24) dy += (in.ly - 128) / 12;

	/* Drag the window with a finger */
	if (in.touching && in.wasTouching && inRect(in.lastX, in.lastY, IntRect(winX, winY, GAME_W, GAME_H)))
	{
		dx += in.tx - in.lastX;
		dy += in.ty - in.lastY;
	}

	if (in.pressed(SCE_CTRL_CROSS))
	{
		dx = WIN_CENTER_X - winX;
		dy = WIN_CENTER_Y - winY;
	}

	moveWindow(dx, dy);
}

void Overlay::drawWindowTab()
{
	text(IntRect(MARGIN, SCREEN_H - HINT_H - ROW_H - 8, SCREEN_W - 2 * MARGIN, ROW_H),
	     "Move the window with the D-pad, the left stick or your finger.", Bitmap::Center);
}

/* ------------------------------------------------------------------- Close */

bool Overlay::updateClose()
{
	if (in.pressed(SCE_CTRL_CROSS)
	    || (in.tap && inRect(in.tx, in.ty, IntRect(SCREEN_W / 2 - 150, CONTENT_Y + 200, 300, 50))))
	{
		/* Exactly what closing the window does on a PC: the game decides
		 * whether it is allowed (and may have something to say about it) */
		shState->rtData().ethread->requestTerminate();
		return true;
	}
	return false;
}

void Overlay::drawClose()
{
	text(IntRect(MARGIN, CONTENT_Y + 120, SCREEN_W - 2 * MARGIN, ROW_H),
	     "Close OneShot?", Bitmap::Center);
	IntRect button(SCREEN_W / 2 - 150, CONTENT_Y + 200, 300, 50);
	canvas->fillRect(button, COL_SELECT);
	text(IntRect(button.x, button.y + 12, button.w, ROW_H), "Close the game  (Cross)", Bitmap::Center);
}

/* ------------------------------------------------------------- Main parts */

void Overlay::drawCanvas()
{
	canvas->fillRect(IntRect(0, 0, SCREEN_W, SCREEN_H), COL_BG);

	/* Tab bar */
	canvas->fillRect(IntRect(0, 0, SCREEN_W, BAR_H), COL_BAR);
	const int tabW = 150;
	for (int i = 0; i < TAB_COUNT; ++i)
	{
		IntRect r(10 + i * (tabW + 6), 6, tabW, BAR_H - 12);
		if (i == tab)
			canvas->fillRect(r, COL_TAB_ON);
		text(IntRect(r.x, r.y + 5, r.w, r.h), TAB_NAMES[i], Bitmap::Center);
	}
	text(IntRect(SCREEN_W - 160, 12, 150, BAR_H), "Back to game", Bitmap::Center, true);

	switch (tab)
	{
	case TAB_FILES:     drawFiles(); break;
	case TAB_JOURNAL:   drawJournal(); break;
	case TAB_WALLPAPER: drawWallpaper(); break;
	case TAB_WINDOW:    drawWindowTab(); break;
	case TAB_CLOSE:     drawClose(); break;
	default: break;
	}

	/* Hints, or the latest status message */
	canvas->fillRect(IntRect(0, SCREEN_H - HINT_H, SCREEN_W, HINT_H), COL_BAR);
	std::string hint;
	if (!status.empty())
		hint = status;
	else switch (tab)
	{
	case TAB_FILES:
		if (view == VIEW_TEXT)
			hint = "Up/Down: scroll    Circle: back";
		else if (view == VIEW_IMAGE)
			hint = "Circle: back";
		else
			hint = "Cross: open    Circle: back    Triangle: pick up    Square: put here    L/R: tabs    START: game";
		break;
	case TAB_WINDOW:
		hint = "Cross: put the window back    L/R: tabs    START: back to the game";
		break;
	default:
		hint = "L/R: switch tabs    START or Circle: back to the game";
		break;
	}
	text(IntRect(MARGIN, SCREEN_H - HINT_H + 9, SCREEN_W - 2 * MARGIN, HINT_H), hint, Bitmap::Left, true);
}

void Overlay::drawFrame()
{
	if (dirty)
	{
		drawCanvas();
		dirty = false;
	}

	gfx.vitaBeginFrame();
	gfx.vitaDrawBitmap(*canvas, IntRect(0, 0, SCREEN_W, SCREEN_H),
	                   IntRect(0, 0, SCREEN_W, SCREEN_H), false);

	if (tab == TAB_WINDOW)
	{
		/* The game itself, 1:1, wherever the player moved it */
		gfx.vitaRecomposite();
		gfx.vitaDrawGame(IntRect(winX, winY, GAME_W, GAME_H));
	}

	gfx.vitaEndFrame();
}

void Overlay::waitForRelease()
{
	/* Don't let the button or touch that closed the Desktop reach the game */
	for (int i = 0; i < 120; ++i)
	{
		in.poll();
		if (!in.anyHeld())
			break;
		drawFrame();
	}
}

void Overlay::run()
{
	refreshJournal();
	refreshWallpaper();

	/* The touch or L+R hold that opened the Desktop is not input for it:
	 * show the Desktop and wait for it to be released before reading input */
	in.poll();
	for (int i = 0; i < 300 && (in.touching || (in.buttons & (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER))); ++i)
	{
		drawFrame();
		in.poll();
	}
	in.poll();
	in.tap = false;

	for (;;)
	{
		if (gfx.vitaShutdownRequested())
			break;

		in.poll();

		if (!status.empty() && (in.pressed(~0u) || in.tap))
		{
			status.clear();
			dirty = true;
		}

		if (in.pressed(SCE_CTRL_START))
			break;

		/* Tabs: L/R or touch */
		Tab before = tab;
		if (in.pressed(SCE_CTRL_LTRIGGER))
			tab = (Tab)((tab + TAB_COUNT - 1) % TAB_COUNT);
		if (in.pressed(SCE_CTRL_RTRIGGER))
			tab = (Tab)((tab + 1) % TAB_COUNT);
		if (in.tap && in.ty < BAR_H)
		{
			if (in.tx >= SCREEN_W - 160)
				break; /* "Back to game" */
			int t = (in.tx - 10) / 156;
			if (t >= 0 && t < TAB_COUNT)
				tab = (Tab)t;
		}
		if (tab != before)
		{
			dirty = true;
			if (before == TAB_FILES && view != VIEW_LIST)
				closeViewer();
			continue;
		}

		bool leave = false;
		switch (tab)
		{
		case TAB_FILES:
			leave = updateFiles();
			break;
		case TAB_JOURNAL:
			/* Journal.active? is true once the Journal has been looked at,
			 * as it is once the Journal program runs on a PC */
			VitaDesktop::setJournalOpened(true);
			refreshJournal();
			leave = in.pressed(SCE_CTRL_CIRCLE);
			break;
		case TAB_WALLPAPER:
			refreshWallpaper();
			leave = in.pressed(SCE_CTRL_CIRCLE);
			break;
		case TAB_WINDOW:
			updateWindow();
			leave = in.pressed(SCE_CTRL_CIRCLE);
			break;
		case TAB_CLOSE:
			leave = updateClose() || in.pressed(SCE_CTRL_CIRCLE);
			break;
		default:
			break;
		}
		if (leave)
			break;

		drawFrame();
	}

	waitForRelease();

	/* Back in the game, the window is where it always is */
	if (winMoved)
		shState->oneshot().setWindowPos(WIN_CENTER_X, WIN_CENTER_Y);
}

/* --------------------------------------------------------- Open detection */

bool touchStarted = false;
int prevFront = 0;
int prevBack = 0;
uint64_t lastBackTap = 0;
uint64_t lrHeldSince = 0;

/* Hold time for L+R to open the Desktop (the only way on PSTV, which has no
 * touch screen). Long enough that the game's own use of L or R won't open it. */
const uint64_t LR_HOLD_US = 1000000;

} /* namespace */

namespace VitaOverlay
{

bool requested()
{
	if (!touchStarted)
	{
		sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
		sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_START);
		touchStarted = true;
	}

	bool want = false;
	SceTouchData t;

	/* A new touch on either black bar beside the game */
	memset(&t, 0, sizeof(t));
	if (sceTouchPeek(SCE_TOUCH_PORT_FRONT, &t, 1) >= 0)
	{
		int n = t.reportNum;
		if (n > 0 && prevFront == 0)
		{
			int x = t.report[0].x / 2;
			IntRect g = shState->graphics().vitaGameRect();
			if (x < g.x || x >= g.x + g.w)
				want = true;
		}
		prevFront = n;
	}

	/* Two taps on the rear touchpad within 0.4 s (one alone is too easy
	 * to do by accident while holding the Vita) */
	memset(&t, 0, sizeof(t));
	if (sceTouchPeek(SCE_TOUCH_PORT_BACK, &t, 1) >= 0)
	{
		int n = t.reportNum;
		if (n > 0 && prevBack == 0)
		{
			uint64_t now = sceKernelGetProcessTimeWide();
			if (lastBackTap && now - lastBackTap < 400000)
			{
				want = true;
				lastBackTap = 0;
			}
			else
			{
				lastBackTap = now;
			}
		}
		prevBack = n;
	}

	/* L and R held down together for a second */
	SceCtrlData pad;
	memset(&pad, 0, sizeof(pad));
	sceCtrlPeekBufferPositive(0, &pad, 1);
	const unsigned lr = SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER;
	if ((pad.buttons & lr) == lr)
	{
		uint64_t now = sceKernelGetProcessTimeWide();
		if (!lrHeldSince)
			lrHeldSince = now;
		else if (now - lrHeldSince >= LR_HOLD_US)
		{
			want = true;
			lrHeldSince = 0;
		}
	}
	else
	{
		lrHeldSince = 0;
	}

	return want;
}

void run()
{
	Overlay overlay;
	overlay.run();

	/* The touch that ended the overlay must not reopen it */
	SceTouchData t;
	memset(&t, 0, sizeof(t));
	if (sceTouchPeek(SCE_TOUCH_PORT_FRONT, &t, 1) >= 0)
		prevFront = t.reportNum;
	lrHeldSince = 0;
}

void playNikoExit()
{
	if (VitaDesktop::nikoState() != VitaDesktop::NIKO_LEAVING)
		return;

	Bitmap *frames[3] = { 0, 0, 0 };
	for (int i = 0; i < 3; ++i)
	{
		char name[32];
		snprintf(name, sizeof(name), "/Journal/niko%d.png", i + 1);
		frames[i] = loadImage(vitaDataPath() + name);
	}

	if (frames[0] && frames[1] && frames[2])
	{
		Graphics &gfx = shState->graphics();
		Bitmap canvas(SCREEN_W, SCREEN_H);

		/* Niko appears where the bottom of the game window was, and walks
		 * down off the screen (the desktop Journal does the same) */
		IntRect g = gfx.vitaGameRect();
		float k = g.w / (float)GAME_W;
		const int startY = (13 * 16) * 2;     /* NIKO_Y in niko-binding.cpp */
		const int nikoX = 320 - 16;           /* NIKO_X */
		int y = startY;

		while (g.y + (int)(y * k) < SCREEN_H)
		{
			/* Same frame choice as the Journal program */
			int f;
			if ((y - startY) % 32 >= 16) f = 1;
			else if ((y - startY) % 64 >= 32) f = 0;
			else f = 2;

			Bitmap *b = frames[f];
			canvas.fillRect(IntRect(0, 0, SCREEN_W, SCREEN_H), COL_BG);
			canvas.stretchBlt(IntRect(g.x + (int)(nikoX * k), g.y + (int)(y * k),
			                          (int)(b->width() * k), (int)(b->height() * k)),
			                  *b, b->rect());

			gfx.vitaBeginFrame();
			gfx.vitaDrawBitmap(canvas, IntRect(0, 0, SCREEN_W, SCREEN_H),
			                   IntRect(0, 0, SCREEN_W, SCREEN_H), false);
			gfx.vitaEndFrame();

			y += 2;
		}
	}

	for (int i = 0; i < 3; ++i)
		delete frames[i];

	VitaDesktop::setNikoState(VitaDesktop::NIKO_NONE);
}

} /* namespace VitaOverlay */
