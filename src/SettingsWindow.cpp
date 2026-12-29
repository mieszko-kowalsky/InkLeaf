#include "SettingsWindow.h"
#include "AppLocale.h"

#include <Alert.h>
#include <Button.h>
#include <LayoutBuilder.h>
#include <MenuItem.h>
#include <PopUpMenu.h>

static const uint32 kMsgSettingChanged = 'stch';

static BMenuField*
MakeChoice(const char* label, const char* const* items, int32 count, int32 active)
{
	BPopUpMenu* menu = new BPopUpMenu(label);
	for (int32 i = 0; i < count; ++i) {
		BMenuItem* item = new BMenuItem(items[i], new BMessage(kMsgSettingChanged));
		if (i == active)
			item->SetMarked(true);
		menu->AddItem(item);
	}
	return new BMenuField(label, menu);
}

SettingsWindow::SettingsWindow(BMessenger target, int32 theme, int32 family,
	float fontSize, float extraLeading, float marginX, bool spread,
	bool autoOpenLast, const char* uiLang)
	:
	BWindow(BRect(220, 160, 560, 420), Tr("Ustawienia", "Settings"),
		B_TITLED_WINDOW, B_NOT_RESIZABLE | B_NOT_ZOOMABLE
		| B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE),
	fTarget(target)
{
	const char* themes[3] = {
		Tr("Kremowy", "Cream"), Tr("Sepia", "Sepia"), Tr("Nocny", "Night")
	};
	const char* families[3] = { "Noto Serif", "Noto Sans", "Noto Sans Mono" };
	const char* sizes[5] = { "12 pt", "14 pt", "15 pt", "18 pt", "21 pt" };
	int32 szIdx = fontSize < 13.5f ? 0 : (fontSize < 14.6f ? 1 : (fontSize < 16.6f ? 2 : (fontSize < 19.6f ? 3 : 4)));
	const char* leads[3] = { Tr("Zwarta", "Compact"), Tr("Normalna", "Normal"), Tr("Luźna", "Relaxed") };
	int32 ldIdx = extraLeading < 5.0f ? 0 : (extraLeading < 9.0f ? 1 : 2);
	const char* margins[3] = { Tr("Wąskie", "Narrow"), Tr("Średnie", "Medium"), Tr("Szerokie", "Wide") };
	int32 mgIdx = marginX < 30.0f ? 0 : (marginX < 50.0f ? 1 : 2);

	fThemeField = MakeChoice(Tr("Motyw papieru:", "Paper theme:"), themes, 3, theme);
	fFamilyField = MakeChoice(Tr("Krój czcionki:", "Font family:"), families, 3, family);
	fSizeField = MakeChoice(Tr("Rozmiar czcionki:", "Font size:"), sizes, 5, szIdx);
	fLeadField = MakeChoice(Tr("Interlinia:", "Line spacing:"), leads, 3, ldIdx);
	fMarginField = MakeChoice(Tr("Marginesy:", "Margins:"), margins, 3, mgIdx);
	static const char* kLangCodes[10] = {
		"", "en", "pl", "de", "fr", "it", "ro", "el", "es", "pt"
	};
	const char* langNames[10] = {
		"System", "English", "Polski", "Deutsch", "Français",
		"Italiano", "Română", "Ελληνικά", "Español", "Português"
	};
	int32 lgIdx = 0;
	BString curLang(uiLang != NULL ? uiLang : "");
	fLastLang = curLang;
	for (int32 i = 0; i < 10; ++i) {
		if (curLang == kLangCodes[i]) { lgIdx = i; break; }
	}
	fLangField = MakeChoice(Tr("Język:", "Language:"), langNames, 10, lgIdx);
	fSpreadBox = new BCheckBox("spreadBox",
		Tr("Widok dwóch stron obok siebie", "Two-page spread view"),
		new BMessage(kMsgSettingChanged));
	fSpreadBox->SetValue(spread ? B_CONTROL_ON : B_CONTROL_OFF);
	fAutoOpenBox = new BCheckBox("autoOpenBox",
		Tr("Otwieraj ostatnią książkę przy starcie", "Reopen last book on startup"),
		new BMessage(kMsgSettingChanged));
	fAutoOpenBox->SetValue(autoOpenLast ? B_CONTROL_ON : B_CONTROL_OFF);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 8)
		.SetInsets(14)
		.AddGrid(8.0f, 6.0f)
			.Add(fThemeField->CreateLabelLayoutItem(), 0, 0)
			.Add(fThemeField->CreateMenuBarLayoutItem(), 1, 0)
			.Add(fFamilyField->CreateLabelLayoutItem(), 0, 1)
			.Add(fFamilyField->CreateMenuBarLayoutItem(), 1, 1)
			.Add(fSizeField->CreateLabelLayoutItem(), 0, 2)
			.Add(fSizeField->CreateMenuBarLayoutItem(), 1, 2)
			.Add(fLeadField->CreateLabelLayoutItem(), 0, 3)
			.Add(fLeadField->CreateMenuBarLayoutItem(), 1, 3)
			.Add(fMarginField->CreateLabelLayoutItem(), 0, 4)
			.Add(fMarginField->CreateMenuBarLayoutItem(), 1, 4)
			.Add(fLangField->CreateLabelLayoutItem(), 0, 5)
			.Add(fLangField->CreateMenuBarLayoutItem(), 1, 5)
		.End()
		.Add(fSpreadBox)
		.Add(fAutoOpenBox)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(new BButton("closeBtn", Tr("Zamknij", "Close"),
				new BMessage(B_QUIT_REQUESTED)))
		.End();
}

void
SettingsWindow::_SendCurrent()
{
	static const float kSizes[5] = { 12.0f, 14.0f, 15.0f, 18.0f, 21.0f };
	static const float kLeads[3] = { 3.0f, 6.0f, 10.0f };
	static const float kMargins[3] = { 22.0f, 38.0f, 58.0f };
	int32 t = fThemeField->Menu()->IndexOf(fThemeField->Menu()->FindMarked());
	int32 f = fFamilyField->Menu()->IndexOf(fFamilyField->Menu()->FindMarked());
	int32 s = fSizeField->Menu()->IndexOf(fSizeField->Menu()->FindMarked());
	int32 l = fLeadField->Menu()->IndexOf(fLeadField->Menu()->FindMarked());
	int32 m = fMarginField->Menu()->IndexOf(fMarginField->Menu()->FindMarked());
	BMessage msg(kMsgApplySettings);
	msg.AddInt32("theme", t >= 0 ? t : 0);
	msg.AddInt32("family", f >= 0 ? f : 0);
	msg.AddFloat("fontSize", (s >= 0 && s < 5) ? kSizes[s] : 15.0f);
	msg.AddFloat("extraLeading", (l >= 0 && l < 3) ? kLeads[l] : 6.0f);
	msg.AddFloat("marginX", (m >= 0 && m < 3) ? kMargins[m] : 38.0f);
	msg.AddBool("spread", fSpreadBox->Value() == B_CONTROL_ON);
	msg.AddBool("autoOpenLast", fAutoOpenBox->Value() == B_CONTROL_ON);
	static const char* kCodes[10] = {
		"", "en", "pl", "de", "fr", "it", "ro", "el", "es", "pt"
	};
	int32 lg = fLangField->Menu()->IndexOf(fLangField->Menu()->FindMarked());
	BString picked((lg >= 0 && lg < 10) ? kCodes[lg] : "");
	msg.AddString("uiLang", picked.String());
	fTarget.SendMessage(&msg);
	if (picked != fLastLang) {
		fLastLang = picked;
		Hide();
		Sync();
		(new BAlert("InkLeaf",
			Tr("Uruchom ponownie InkLeaf, aby zastosować język.",
				"Restart InkLeaf to apply the selected language."),
			"OK"))->Go();
		Show();
		Activate(true);
	}
}

void
SettingsWindow::MessageReceived(BMessage* message)
{
	if (message->what == kMsgSettingChanged) {
		_SendCurrent();
		return;
	}
	BWindow::MessageReceived(message);
}
