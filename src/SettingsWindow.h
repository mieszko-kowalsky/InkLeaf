#ifndef SETTINGS_WINDOW_H
#define SETTINGS_WINDOW_H

#include <CheckBox.h>
#include <MenuField.h>
#include <Messenger.h>
#include <Window.h>

const uint32 kMsgApplySettings = 'apst';

class SettingsWindow : public BWindow {
public:
	SettingsWindow(BMessenger target, int32 theme, int32 family,
		float fontSize, float extraLeading, float marginX, bool spread,
		bool autoOpenLast = false, const char* uiLang = "");
	virtual void MessageReceived(BMessage* message);

private:
	void _SendCurrent();

	BMessenger fTarget;
	BMenuField* fThemeField;
	BMenuField* fFamilyField;
	BMenuField* fSizeField;
	BMenuField* fLeadField;
	BMenuField* fMarginField;
	BMenuField* fLangField;
	BString fLastLang;
	BCheckBox* fSpreadBox;
	BCheckBox* fAutoOpenBox;
};

#endif
