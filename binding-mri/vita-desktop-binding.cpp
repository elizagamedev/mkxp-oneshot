/*
** vita-desktop-binding.cpp
**
** PS Vita versions of OneShot's desktop-integration Ruby modules:
** Wallpaper, Journal, Niko, Steam and Chroma.
**
** The Ruby API is identical to the desktop builds (see wallpaper-,
** journal-, niko-, steam- and chroma-binding.cpp), so the game's scripts
** and map events run unchanged. Instead of touching a desktop, each call
** records its effect in VitaDesktop, which the in-game Desktop overlay shows.
*/

#include "binding-util.h"
#include "binding-types.h"
#include "debugwriter.h"
#include "i18n.h"

#include "vita/vita-desktop.h"

#include <string>

/* ---------------------------------------------------------------- Wallpaper */

RB_METHOD(wallpaperSet)
{
	RB_UNUSED_PARAM;
	const char *name;
	int color;
	rb_get_args(argc, argv, "zi", &name, &color RB_ARG_END);

	Debug() << "Wallpaper set:" << name;
	VitaDesktop::setWallpaper(name, color);
	return Qnil;
}

RB_METHOD(wallpaperReset)
{
	RB_UNUSED_PARAM;
	VitaDesktop::resetWallpaper();
	return Qnil;
}

void wallpaperBindingInit()
{
	VitaDesktop::init();

	VALUE module = rb_define_module("Wallpaper");
	_rb_define_module_function(module, "set", wallpaperSet);
	_rb_define_module_function(module, "reset", wallpaperReset);
}

/* ------------------------------------------------------------------ Journal */

RB_METHOD(journalSet)
{
	RB_UNUSED_PARAM;
	const char *name;
	rb_get_args(argc, argv, "z", &name RB_ARG_END);

	/* An empty name closes the Journal */
	Debug() << "Journal page:" << name;
	VitaDesktop::setJournalPage(name);
	return Qnil;
}

RB_METHOD(journalSetLang)
{
	RB_UNUSED_PARAM;
	const char *lang;
	rb_get_args(argc, argv, "z", &lang RB_ARG_END);

	VitaDesktop::setJournalLang(lang);
	loadLocale(lang);
	return Qnil;
}

RB_METHOD(journalActive)
{
	RB_UNUSED_PARAM;
	return VitaDesktop::journalOpened() ? Qtrue : Qfalse;
}

void journalBindingInit()
{
	VitaDesktop::init();

	VALUE module = rb_define_module("Journal");
	_rb_define_module_function(module, "set", journalSet);
	_rb_define_module_function(module, "active?", journalActive);
	_rb_define_module_function(module, "setLang", journalSetLang);
}

/* --------------------------------------------------------------------- Niko */

RB_METHOD(nikoPrepare)
{
	RB_UNUSED_PARAM;
	VitaDesktop::setNikoState(VitaDesktop::NIKO_READY);
	return Qnil;
}

RB_METHOD(nikoStart)
{
	RB_UNUSED_PARAM;
	VitaDesktop::setNikoState(VitaDesktop::NIKO_LEAVING);
	return Qnil;
}

void nikoBindingInit()
{
	VitaDesktop::init();

	VALUE module = rb_define_module("Niko");
	_rb_define_module_function(module, "get_ready", nikoPrepare);
	_rb_define_module_function(module, "do_your_thing", nikoStart);
}

/* -------------------------------------------------------------------- Steam */
/* Same behaviour as the non-Steam desktop build. */

RB_METHOD(steamEnabled)
{
	RB_UNUSED_PARAM;
	return Qfalse;
}

RB_METHOD(steamUnlock)
{
	RB_UNUSED_PARAM;
	const char *name;
	rb_get_args(argc, argv, "z", &name RB_ARG_END);
	(void)name;
	return Qnil;
}

RB_METHOD(steamLock)
{
	RB_UNUSED_PARAM;
	const char *name;
	rb_get_args(argc, argv, "z", &name RB_ARG_END);
	(void)name;
	return Qnil;
}

RB_METHOD(steamUnlocked)
{
	RB_UNUSED_PARAM;
	const char *name;
	rb_get_args(argc, argv, "z", &name RB_ARG_END);
	(void)name;
	return Qfalse;
}

void steamBindingInit()
{
	VALUE module = rb_define_module("Steam");

	rb_const_set(module, rb_intern("USER_NAME"), Qnil);
	rb_const_set(module, rb_intern("LANG"), Qnil);

	_rb_define_module_function(module, "enabled?", steamEnabled);
	_rb_define_module_function(module, "unlock", steamUnlock);
	_rb_define_module_function(module, "lock", steamLock);
	_rb_define_module_function(module, "unlocked?", steamUnlocked);
}

/* ------------------------------------------------------------------- Chroma */
/* Razer keyboard lighting: no such hardware on the Vita. */

RB_METHOD(chromaPlayAnimation)
{
	RB_UNUSED_PARAM;
	(void)argc; (void)argv;
	return Qnil;
}

void chromaBindingInit()
{
	VALUE module = rb_define_module("Chroma");
	_rb_define_module_function(module, "playAnim", chromaPlayAnimation);
}
