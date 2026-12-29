#ifndef APP_LOCALE_H
#define APP_LOCALE_H

#include <Catalog.h>
#include <File.h>
#include <FindDirectory.h>
#include <InterfaceDefs.h>
#include <LocaleRoster.h>
#include <Message.h>
#include <Application.h>
#include <Path.h>
#include <Roster.h>
#include <String.h>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <string>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "InkLeaf"

inline BString
ConfiguredUiLang()
{
	BString lang;
	BPath p;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &p) == B_OK) {
		p.Append("InkLeaf_settings");
		BFile f(p.Path(), B_READ_ONLY);
		BMessage m;
		if (f.InitCheck() == B_OK && m.Unflatten(&f) == B_OK)
			m.FindString("uiLang", &lang);
	}
	return lang;
}

inline bool
IsPolishLocale()
{
	BString cfg = ConfiguredUiLang();
	if (!cfg.IsEmpty())
		return cfg == "pl";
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
	static bool loaded = false;
	static BString forced;
	static std::map<std::string, std::string> table;
	if (!loaded) {
		loaded = true;
		forced = ConfiguredUiLang();
		if (!forced.IsEmpty() && forced != "en") {
			BString catPath;
			catPath.SetToFormat("locales/%s.catkeys", forced.String());
			std::ifstream in(catPath.String());
			app_info ai;
			if (!in && be_app != NULL && be_app->GetAppInfo(&ai) == B_OK) {
				BPath d1(&ai.ref);
				d1.GetParent(&d1);
				BPath p1(d1);
				p1.Append(catPath.String());
				in.open(p1.Path());
				if (!in) {
					d1.GetParent(&d1);
					d1.Append(catPath.String());
					in.open(d1.Path());
				}
			}
			auto unesc = [](const std::string& s) {
				std::string r;
				for (size_t i = 0; i < s.size(); ++i) {
					if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == 'n') {
						r.push_back('\n'); ++i;
					} else if (s[i] != '\r') {
						r.push_back(s[i]);
					}
				}
				return r;
			};
			std::string ln;
			bool first = true;
			while (std::getline(in, ln)) {
				if (first) { first = false; continue; }
				size_t t1 = ln.find('\t');
				if (t1 == std::string::npos) continue;
				size_t t2 = ln.find('\t', t1 + 1);
				if (t2 == std::string::npos) continue;
				size_t t3 = ln.find('\t', t2 + 1);
				if (t3 != std::string::npos)
					table[unesc(ln.substr(0, t1))] = unesc(ln.substr(t3 + 1));
			}
		}
	}
	if (!forced.IsEmpty()) {
		if (forced == "en") return en;
		auto it = table.find(en);
		if (it != table.end() && !it->second.empty()) return it->second.c_str();
		if (forced == "pl") return pl;
	}
	BCatalog* catalog = BLocaleRoster::Default()->GetCatalog();
	if (catalog != NULL) {
		const char* tr = catalog->GetString(en, B_TRANSLATION_CONTEXT);
		if (tr != NULL && std::strcmp(tr, en) != 0) return tr;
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
