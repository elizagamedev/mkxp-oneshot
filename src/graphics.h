/*
** graphics.h
**
** This file is part of mkxp.
**
** Copyright (C) 2013 Jonas Kulla <Nyocurio@gmail.com>
**
** mkxp is free software: you can redistribute it and/or modify
** it under the terms of the GNU General Public License as published by
** the Free Software Foundation, either version 2 of the License, or
** (at your option) any later version.
**
** mkxp is distributed in the hope that it will be useful,
** but WITHOUT ANY WARRANTY; without even the implied warranty of
** MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
** GNU General Public License for more details.
**
** You should have received a copy of the GNU General Public License
** along with mkxp.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef GRAPHICS_H
#define GRAPHICS_H

#include "util.h"
#include "gl-util.h"

class Scene;
class Bitmap;
class Disposable;
struct RGSSThreadData;
struct GraphicsPrivate;
struct AtomicFlag;

class Graphics
{
public:
	void update(bool limitFps = true);
	void freeze();
	void transition(int duration = 8,
	                const char *filename = "",
	                int vague = 40);
	void frameReset();

	DECL_ATTR( FrameRate,  int )
	DECL_ATTR( FrameCount, int )
	DECL_ATTR( Brightness, int )

	void wait(int duration);
	void fadeout(int duration);
	void fadein(int duration);

	Bitmap *snapToBitmap();

	int width() const;
	int height() const;
	void resizeScreen(int width, int height);
	void playMovie(const char *filename);

	void reset();

	/* Non-standard extension */
	DECL_ATTR( Fullscreen, bool )
	DECL_ATTR( ShowCursor, bool )
	DECL_ATTR( Smooth,     bool )
	DECL_ATTR( Frameskip,  bool )

	/* <internal> */
	Scene *getScreen() const;
	/* Repaint screen with static image until exitCond
	 * is set. Observes reset flag on top of shutdown
	 * if "checkReset" */
#ifdef __vita__
	/* Keep showing the last frame while a system dialog (message box,
	 * keyboard) draws over it. Loops until keepGoing(data) returns false. */
	void repaintForSystemDialog(bool (*keepGoing)(void *data), void *data);

	/* Drawing primitives for the Vita Desktop overlay (src/vita/vita-overlay).
	 * Rectangles are in screen pixels, origin top-left. Drawing is opaque. */
	Vec2i vitaScreenSize() const;
	IntRect vitaGameRect() const;       /* where the game is normally shown */
	void vitaRecomposite();             /* re-render the paused scene */
	void vitaBeginFrame();              /* clear the screen to black */
	void vitaDrawGame(const IntRect &dst);
	void vitaDrawBitmap(Bitmap &bmp, const IntRect &src, const IntRect &dst,
	                    bool smooth);
	void vitaEndFrame();                /* present */
	bool vitaShutdownRequested() const;
	/* drawn frames, skipped frames, draw calls, and microseconds spent
	 * composing, presenting and idling since the last call */
	void vitaTakePerf(unsigned out[6]);
#endif

	void repaintWait(const AtomicFlag &exitCond,
	                 bool checkReset = true);

	const TEX::ID &obscuredTex() const;

private:
	Graphics(RGSSThreadData *data);
	~Graphics();

	void addDisposable(Disposable *);
	void remDisposable(Disposable *);

	friend struct SharedStatePrivate;
	friend class Disposable;

	GraphicsPrivate *p;
};

#endif // GRAPHICS_H
