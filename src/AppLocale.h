#ifndef APP_LOCALE_H
#define APP_LOCALE_H

#include <Catalog.h>
#include <InterfaceDefs.h>
#include <LocaleRoster.h>
#include <Message.h>
#include <String.h>
#include <cstdlib>
#include <cstring>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "InkLeaf"

inline bool
IsPolishLocale()
{
	const char* env = std::getenv("LC_ALL");
	if (env == NULL || env[0] == '\0')
		env = std::getenv("LANG");
	if (env != NULL && env[0] != '\0') {
		BString e(env);
		e.ToLower();
		return e.StartsWith("pl");
	}
	BMessage langs;
	if (BLocaleRoster::Default()->GetPreferredLanguages(&langs) == B_OK) {
		BString first;
		if (langs.FindString("language", 0, &first) == B_OK) {
			first.ToLower();
			return first.StartsWith("pl");
		}
	}
	return false;
}

inline const char*
CmdKeyName()
{
	key_map* map = NULL;
	char* chars = NULL;
	get_key_map(&map, &chars);
	bool isCtrl = false;
	if (map != NULL) {
		uint32 cmd = map->left_command_key;
		if (cmd == 0x5C || cmd == 0x60 || cmd == map->left_option_key)
			isCtrl = true;
		if (cmd != 0x5D && cmd != 0x5F)
			isCtrl = true;
	}
	std::free(chars);
	std::free(map);
	return isCtrl ? "Ctrl" : "Alt";
}

inline const char*
Tr(const char* pl, const char* en)
{
	BCatalog* catalog = BLocaleRoster::Default()->GetCatalog();
	if (catalog != NULL) {
		const char* translated = catalog->GetString(en, B_TRANSLATION_CONTEXT);
		if (translated != NULL && std::strcmp(translated, en) != 0)
			return translated;
	}
	return IsPolishLocale() ? pl : en;
}

inline BString
TipWithKey(const char* pl, const char* en, const char* key)
{
	BString out;
	out.SetToFormat("%s (%s+%s)", Tr(pl, en), CmdKeyName(), key);
	return out;
}

#endif
