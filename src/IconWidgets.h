#ifndef ICON_WIDGETS_H
#define ICON_WIDGETS_H

#include <Bitmap.h>
#include <Control.h>
#include <MenuItem.h>

enum class InkIcon {
	kOpen,
	kToc,
	kSpread,
	kFontSmaller,
	kFontLarger,
	kTheme,
	kPrev,
	kNext,
	kQuit,
	kSearch,
	kBookmark,
	kBookmarkNext,
	kFocus,
	kRecent,
	kInfo,
	kFontFamily,
	kLineSpacing,
	kMargins
};

BBitmap* CreateInkIcon(InkIcon icon, float size, rgb_color color);

class IconButton : public BControl {
public:
	IconButton(const char* name, InkIcon icon, const char* tooltip,
		BMessage* message, float size = 28.0f);
	virtual ~IconButton();

	virtual void Draw(BRect updateRect);
	virtual void MouseDown(BPoint where);
	virtual void MouseUp(BPoint where);
	virtual void MouseMoved(BPoint where, uint32 transit,
		const BMessage* dragMessage);
	virtual BSize MinSize();
	virtual BSize MaxSize();
	virtual BSize PreferredSize();

	void SetActive(bool active);
	void SetIcon(InkIcon icon);

private:
	void _RebuildBitmap();

	InkIcon fIcon;
	float fSize;
	bool fHover;
	bool fPressed;
	bool fActive;
	BBitmap* fBitmap;
};

class IconMenuItem : public BMenuItem {
public:
	IconMenuItem(const char* label, InkIcon icon, BMessage* message,
		char shortcut = 0, uint32 modifiers = 0);
	IconMenuItem(BMenu* submenu, InkIcon icon);
	virtual ~IconMenuItem();

	virtual void GetContentSize(float* width, float* height);
	virtual void DrawContent();

private:
	BBitmap* fIconBitmap;
};

#endif
