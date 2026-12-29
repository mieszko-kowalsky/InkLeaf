#ifndef BOOK_WINDOW_H
#define BOOK_WINDOW_H

#include <FilePanel.h>
#include <ListView.h>
#include <Menu.h>
#include <vector>
#include <Slider.h>
#include <SplitView.h>
#include <String.h>
#include <StringView.h>
#include <TextControl.h>
#include <OS.h>
#include <Window.h>

#include "BookLoader.h"
#include "IconWidgets.h"
#include "PageView.h"

enum {
	kMsgOpenBook = 'opnb',
	kMsgSelectChapter = 'selc',
	kMsgPrevPage = 'prev',
	kMsgNextPage = 'next',
	kMsgToggleToc = 'ttoc',
	kMsgToggleSpread = 'tspr',
	kMsgFontSmaller = 'fnt-',
	kMsgFontLarger = 'fnt+',
	kMsgCycleTheme = 'thme',
	kMsgToggleFind = 'tfnd',
	kMsgDoFind = 'dfnd',
	kMsgToggleBookmark = 'tbmk',
	kMsgNextBookmark = 'nbmk',
	kMsgToggleFocus = 'tfoc',
	kMsgOpenRecent = 'oprc',
	kMsgClearRecent = 'clrc'
};

class BookWindow : public BWindow {
public:
	BookWindow();
	virtual ~BookWindow();
	virtual void DispatchMessage(BMessage* message, BHandler* handler);
	virtual void MessageReceived(BMessage* message);
	virtual bool QuitRequested();
	void OpenPath(const char* path);

private:
	void _BuildUI();
	void _DisplayChapter(int32 index, int32 initialPage);
	int32 _LoadAttrInt(const char* path, const char* attrName);
	void _SaveAttrInt(const char* path, const char* attrName, int32 value);
	void _UpdatePageBar();
	void _LoadSettings();
	void _SaveSettings();
	void _CloseBook();
	void _FindNext();
	void _SyncBookmarkVisual();
	void _ToggleBookmark(int32 pageOffset = 0);
	void _JumpNextBookmark();
	void _ToggleFocusMode();
	void _AddRecent(const char* path);
	void _RebuildRecentMenu();

	BSplitView* fSplitView;
	BView* fMenuBar;
	BView* fToolBar;
	BMenu* fRecentMenu;
	std::vector<BString> fRecentPaths;
	std::vector<std::pair<int32, int32>> fNavHistory;
	BView* fTocPane;
	bool fFocusMode;
	bool fAutoOpenLast;
	BRect fSavedWindowFrame;
	BListView* fTocView;
	PageView* fPageView;
	IconButton* fTocButton;
	IconButton* fSpreadButton;
	IconButton* fBookmarkButton;
	IconButton* fPrevButton;
	IconButton* fNextButton;
	BStringView* fPageLabel;
	BSlider* fPageSlider;
	BView* fFindBar;
	BTextControl* fFindInput;
	BFilePanel* fOpenPanel;
	BString fCurrentPath;
	BString fUiLang;
	int32 fCurrentChapter;
	int32 fPendingPage;
	int32 fLoadToken;
	static int32 _LoadThreadEntry(void* data);
	BookDocument fCurrentBook;
};

#endif
