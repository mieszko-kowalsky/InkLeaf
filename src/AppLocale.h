#ifndef APP_LOCALE_H
#define APP_LOCALE_H

#include <Catalog.h>
#include <InterfaceDefs.h>
#include <String.h>
#include <cstdlib>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "InkLeaf"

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
	(void)pl;
	return B_TRANSLATE_NOCOLLECT(en);
}

inline BString
TipWithKey(const char* pl, const char* en, const char* key)
{
	BString out;
	out.SetToFormat("%s (%s+%s)", Tr(pl, en), CmdKeyName(), key);
	return out;
}

#endif
