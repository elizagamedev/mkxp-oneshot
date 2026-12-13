/*
** vita-platform.cpp
**
** PS Vita platform layer for mkxp-oneshot. See vita-platform.h.
*/

#include "vita-platform.h"

#include <psp2/apputil.h>
#include <psp2/kernel/clib.h>
#include <psp2/io/stat.h>
#include <psp2/power.h>
#include <psp2/system_param.h>

#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* Memory and stack budgets read by the Vita's C runtime at startup.
 * The main thread only runs SDL's event loop (Ruby has its own thread,
 * see VITA_RGSS_STACK_SIZE in main.cpp). Images are decoded into the
 * newlib heap before upload to vitaGL, which manages video memory itself. */
extern "C" {
unsigned int sceUserMainThreadStackSize = 2 * 1024 * 1024;
int _newlib_heap_size_user = 192 * 1024 * 1024;
}

/* Name of the Journal "program" the scripts copy into Documents/Oneshot.
 * On the Vita the Journal is built into the game (see vita-desktop.h);
 * this file only exists so the scripts' copy succeeds. */
#define VITA_JOURNAL_NAME "_______.journal"

static std::string s_userName;
static std::string s_language = "en_US";

static void makeDir(const std::string &path)
{
	/* Fails harmlessly if it already exists */
	sceIoMkdir(path.c_str(), 0777);
}

static bool fileExists(const std::string &path)
{
	SceIoStat st;
	return sceIoGetstat(path.c_str(), &st) >= 0;
}

static const char *languageCode(int lang)
{
	switch (lang)
	{
	case SCE_SYSTEM_PARAM_LANG_JAPANESE:      return "ja_JP";
	case SCE_SYSTEM_PARAM_LANG_ENGLISH_US:    return "en_US";
	case SCE_SYSTEM_PARAM_LANG_FRENCH:        return "fr_FR";
	case SCE_SYSTEM_PARAM_LANG_SPANISH:       return "es_ES";
	case SCE_SYSTEM_PARAM_LANG_GERMAN:        return "de_DE";
	case SCE_SYSTEM_PARAM_LANG_ITALIAN:       return "it_IT";
	case SCE_SYSTEM_PARAM_LANG_DUTCH:         return "nl_NL";
	case SCE_SYSTEM_PARAM_LANG_PORTUGUESE_PT: return "pt_PT";
	case SCE_SYSTEM_PARAM_LANG_RUSSIAN:       return "ru_RU";
	case SCE_SYSTEM_PARAM_LANG_KOREAN:        return "ko_KR";
	case SCE_SYSTEM_PARAM_LANG_CHINESE_T:     return "zh_TW";
	case SCE_SYSTEM_PARAM_LANG_CHINESE_S:     return "zh_CN";
	case SCE_SYSTEM_PARAM_LANG_FINNISH:       return "fi_FI";
	case SCE_SYSTEM_PARAM_LANG_SWEDISH:       return "sv_SE";
	case SCE_SYSTEM_PARAM_LANG_DANISH:        return "da_DK";
	case SCE_SYSTEM_PARAM_LANG_NORWEGIAN:     return "no_NO";
	case SCE_SYSTEM_PARAM_LANG_POLISH:        return "pl_PL";
	case SCE_SYSTEM_PARAM_LANG_PORTUGUESE_BR: return "pt_BR";
	case SCE_SYSTEM_PARAM_LANG_ENGLISH_GB:    return "en_GB";
	case SCE_SYSTEM_PARAM_LANG_TURKISH:       return "tr_TR";
	default:                                  return "en_US";
	}
}

void vitaPlatformInit()
{
	/* Run at full speed; RGSS games are CPU-bound in Ruby */
	scePowerSetArmClockFrequency(444);
	scePowerSetBusClockFrequency(222);
	scePowerSetGpuClockFrequency(222);
	scePowerSetGpuXbarClockFrequency(166);

	SceAppUtilInitParam initParam;
	SceAppUtilBootParam bootParam;
	memset(&initParam, 0, sizeof(initParam));
	memset(&bootParam, 0, sizeof(bootParam));
	sceAppUtilInit(&initParam, &bootParam);

	char name[SCE_SYSTEM_PARAM_USERNAME_MAXSIZE];
	memset(name, 0, sizeof(name));
	if (sceAppUtilSystemParamGetString(SCE_SYSTEM_PARAM_ID_USERNAME,
	                                   (SceChar8 *)name, sizeof(name)) >= 0)
		s_userName = name;
	if (s_userName.empty())
		s_userName = "Player";

	int lang = SCE_SYSTEM_PARAM_LANG_ENGLISH_US;
	if (sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_LANG, &lang) >= 0)
		s_language = languageCode(lang);

	/* Folders the game expects to exist */
	makeDir(vitaDataPath());
	makeDir(vitaSavePath());
	makeDir(vitaDocsPath());

	/* All relative paths (Data/, Graphics/, Audio/, ...) resolve here */
	chdir(VITA_DATA_DIR "/");

	/* See VITA_JOURNAL_NAME */
	std::string journal = vitaDataPath() + "/" VITA_JOURNAL_NAME;
	if (!fileExists(journal))
	{
		FILE *f = fopen(journal.c_str(), "wb");
		if (f)
		{
			fputs("The Journal is built into OneShot on the PS Vita.\n"
			      "Open it from the in-game Desktop: tap a black bar beside the\n"
			      "game, double-tap the rear touchpad, or hold L+R for a second.\n", f);
			fclose(f);
		}
	}
}

std::string vitaDataPath()
{
	return VITA_DATA_DIR;
}

std::string vitaSavePath()
{
	return VITA_DATA_DIR "/save";
}

std::string vitaDocsPath()
{
	return VITA_DATA_DIR "/Documents";
}

std::string vitaUserName()
{
	return s_userName;
}

std::string vitaLanguage()
{
	return s_language;
}

const char *vitaJournalName()
{
	return VITA_JOURNAL_NAME;
}
