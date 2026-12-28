#ifndef APP_LOCALE_H
#define APP_LOCALE_H

#include <LocaleRoster.h>
#include <Message.h>
#include <String.h>
#include <cstdlib>

inline bool
IsPolishLocale()
{
	static int cached = -1;
	if (cached >= 0)
		return cached == 1;
	const char* env = std::getenv("LC_ALL");
	if (env == NULL || env[0] == '\0')
		env = std::getenv("LANG");
	if (env != NULL && env[0] != '\0') {
		BString e(env);
		e.ToLower();
		cached = e.StartsWith("pl") ? 1 : 0;
		return cached == 1;
	}
	cached = 0;
	BMessage langs;
	if (BLocaleRoster::Default()->GetPreferredLanguages(&langs) == B_OK) {
		BString first;
		if (langs.FindString("language", 0, &first) == B_OK) {
			first.ToLower();
			if (first.StartsWith("pl"))
				cached = 1;
		}
	}
	return cached == 1;
}

inline const char*
Tr(const char* pl, const char* en)
{
	return IsPolishLocale() ? pl : en;
}

#endif
