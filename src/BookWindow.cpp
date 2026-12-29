#include <cstdio>
#include "BookWindow.h"
#include "SettingsWindow.h"
#include "LibraryWindow.h"
#include "BookmarksWindow.h"
#include "AppLocale.h"

#include <Alert.h>
#include <AppFileInfo.h>
#include <Bitmap.h>
#include <Roster.h>
#include <Application.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <LayoutBuilder.h>
#include <MenuBar.h>
#include <Node.h>
#include <Path.h>
#include <Screen.h>
#include <ScrollView.h>
#include <TypeConstants.h>
#include <cstdlib>
#include <cstring>

static const char* kAttrChapter = "InkLeaf:chapter";
static const char* kAttrPage = "InkLeaf:page";
static const uint32 kMsgPageChanged = 'pgch';
static const uint32 kMsgBookLoaded = 'bkld';
struct BookLoadJob { BMessenger target; BString path; int32 token; };
struct BookLoadResult { BString path; BString error; BookDocument doc; status_t status; int32 token; };

class TocListView : public BListView {
public:
	TocListView(const char* name) : BListView(name) {}

	virtual void MouseMoved(BPoint where, uint32 transit, const BMessage* drag)
	{
		BListView::MouseMoved(where, transit, drag);
		if (transit == B_EXITED_VIEW) {
			SetToolTip((const char*)NULL);
			return;
		}
		int32 idx = IndexOf(where);
		BStringItem* item = idx >= 0
			? dynamic_cast<BStringItem*>(ItemAt(idx)) : NULL;
		SetToolTip(item != NULL ? item->Text() : NULL);
	}
};

class TocItem : public BStringItem {
public:
	TocItem(const char* text) : BStringItem(text) {}

	virtual void DrawItem(BView* owner, BRect frame, bool complete)
	{
		if (IsSelected() || complete) {
			rgb_color bg = IsSelected()
				? ui_color(B_LIST_SELECTED_BACKGROUND_COLOR)
				: owner->ViewColor();
			owner->SetLowColor(bg);
			owner->FillRect(frame, B_SOLID_LOW);
		}
		owner->SetHighColor(IsSelected()
			? ui_color(B_LIST_SELECTED_ITEM_TEXT_COLOR)
			: ui_color(B_LIST_ITEM_TEXT_COLOR));
		BString label(Text());
		owner->TruncateString(&label, B_TRUNCATE_END, frame.Width() - 10.0f);
		font_height fh;
		owner->GetFontHeight(&fh);
		float y = frame.top + (frame.Height() + fh.ascent - fh.descent) * 0.5f;
		owner->DrawString(label.String(), BPoint(frame.left + 4.0f, y));
	}
};

class BookRefFilter : public BRefFilter {
public:
	virtual bool Filter(const entry_ref* ref, BNode* node,
		struct stat_beos* stat, const char* mimeType)
	{
		(void)stat;
		if (node->IsDirectory())
			return true;
		if (mimeType != NULL && (strcmp(mimeType, "application/epub+zip") == 0
			|| strcmp(mimeType, "application/x-mobipocket-ebook") == 0))
			return true;
		BString name(ref->name);
		name.ToLower();
		return name.EndsWith(".epub") || name.EndsWith(".mobi")
			|| name.EndsWith(".prc") || name.EndsWith(".azw3") || name.EndsWith(".fb2")
			|| name.EndsWith(".txt") || name.EndsWith(".md");
	}
};

BookWindow::BookWindow()
	:
	BWindow(BRect(80, 60, 1140, 760), "InkLeaf", B_TITLED_WINDOW,
		B_ASYNCHRONOUS_CONTROLS),
	fSplitView(NULL), fMenuBar(NULL), fToolBar(NULL), fRecentMenu(NULL), fTocPane(NULL), fFocusMode(false), fAutoOpenLast(false), fTocView(NULL), fPageView(NULL),
	fTocButton(NULL), fSpreadButton(NULL), fBookmarkButton(NULL), fPrevButton(NULL),
	fNextButton(NULL), fPageLabel(NULL), fPageSlider(NULL), fFindBar(NULL), fFindInput(NULL), fOpenPanel(NULL),
	fCurrentChapter(-1), fPendingPage(0), fLoadToken(0)
{
	SetSizeLimits(480.0f, 8192.0f, 320.0f, 8192.0f);
	_BuildUI();
}

BookWindow::~BookWindow()
{
	delete fOpenPanel;
}

void
BookWindow::_BuildUI()
{
	BMenuBar* menuBar = new BMenuBar("menuBar");
	fMenuBar = menuBar;
	BMenu* fileMenu = new BMenu(Tr("Plik", "File"));
	fileMenu->AddItem(new IconMenuItem(Tr("Otwórz książkę…", "Open Book…"), InkIcon::kOpen,
		new BMessage(kMsgOpenBook), 'O'));
	fRecentMenu = new BMenu(Tr("Ostatnio otwierane", "Recent Books"));
	fileMenu->AddItem(new IconMenuItem(Tr("Biblioteka…", "Library…"),
		InkIcon::kToc, new BMessage('olib'), 'Y'));
	fileMenu->AddItem(new IconMenuItem(fRecentMenu, InkIcon::kRecent));
	fileMenu->AddItem(new IconMenuItem(Tr("Zamknij książkę", "Close Book"),
		InkIcon::kQuit, new BMessage('clsb'), 'W'));
	fileMenu->AddSeparatorItem();
	fileMenu->AddItem(new IconMenuItem(Tr("O programie InkLeaf…", "About InkLeaf…"), InkIcon::kInfo,
		new BMessage(B_ABOUT_REQUESTED)));
	fileMenu->AddSeparatorItem();
	fileMenu->AddItem(new IconMenuItem(Tr("Zakończ", "Quit"), InkIcon::kQuit,
		new BMessage(B_QUIT_REQUESTED), 'Q'));
	menuBar->AddItem(fileMenu);

	BMenu* viewMenu = new BMenu(Tr("Widok", "View"));
	viewMenu->AddItem(new IconMenuItem(Tr("Spis treści", "Table of Contents"), InkIcon::kToc,
		new BMessage(kMsgToggleToc), 'T'));
	viewMenu->AddItem(new IconMenuItem(Tr("Dwie strony", "Two Pages"), InkIcon::kSpread,
		new BMessage(kMsgToggleSpread), 'D'));
	viewMenu->AddSeparatorItem();
	viewMenu->AddItem(new IconMenuItem(Tr("Mniejsza czcionka", "Smaller Font"), InkIcon::kFontSmaller,
		new BMessage(kMsgFontSmaller), '-'));
	viewMenu->AddItem(new IconMenuItem(Tr("Większa czcionka", "Larger Font"), InkIcon::kFontLarger,
		new BMessage(kMsgFontLarger), '+'));
	viewMenu->AddItem(new IconMenuItem(Tr("Motyw papieru", "Paper Theme"), InkIcon::kTheme,
		new BMessage(kMsgCycleTheme), 'M'));
	viewMenu->AddItem(new IconMenuItem(Tr("Krój czcionki", "Font Family"), InkIcon::kFontFamily,
		new BMessage('cfnt'), 'K'));
	viewMenu->AddItem(new IconMenuItem(Tr("Interlinia", "Line Spacing"), InkIcon::kLineSpacing,
		new BMessage('clsp'), 'L'));
	viewMenu->AddItem(new IconMenuItem(Tr("Marginesy", "Margins"), InkIcon::kMargins,
		new BMessage('cmrg'), 'J'));
	viewMenu->AddSeparatorItem();
	viewMenu->AddItem(new IconMenuItem(Tr("Ustawienia…", "Settings…"), InkIcon::kTheme,
		new BMessage('ostw'), ','));
	viewMenu->AddItem(new IconMenuItem(Tr("Szukaj w książce…", "Find in Book…"), InkIcon::kSearch,
		new BMessage(kMsgToggleFind), 'F'));
	viewMenu->AddItem(new IconMenuItem(Tr("Dodaj / usuń zakładkę", "Toggle Bookmark"), InkIcon::kBookmark,
		new BMessage(kMsgToggleBookmark), 'B'));
	viewMenu->AddItem(new IconMenuItem(Tr("Następna zakładka", "Next Bookmark"), InkIcon::kBookmarkNext,
		new BMessage(kMsgNextBookmark), 'G'));
	viewMenu->AddItem(new IconMenuItem(Tr("Lista zakładek…", "Bookmarks…"), InkIcon::kBookmark,
		new BMessage('obmk'), 'U'));
	viewMenu->AddItem(new IconMenuItem(Tr("Tryb skupienia", "Focus Mode"), InkIcon::kFocus,
		new BMessage(kMsgToggleFocus), B_RETURN));
	menuBar->AddItem(viewMenu);

	IconButton* openBtn = new IconButton("openBtn", InkIcon::kOpen,
		TipWithKey("Otwórz książkę", "Open Book", "O").String(), new BMessage(kMsgOpenBook));
	fTocButton = new IconButton("tocBtn", InkIcon::kToc,
		TipWithKey("Spis treści", "Table of Contents", "T").String(), new BMessage(kMsgToggleToc));
	fTocButton->SetActive(true);
	fSpreadButton = new IconButton("spreadBtn", InkIcon::kSpread,
		TipWithKey("Widok 1 / 2 stron", "1 / 2 Page View", "D").String(), new BMessage(kMsgToggleSpread));
	fSpreadButton->SetActive(true);
	IconButton* fontDownBtn = new IconButton("fontDownBtn", InkIcon::kFontSmaller,
		TipWithKey("Zmniejsz czcionkę", "Smaller Font", "-").String(), new BMessage(kMsgFontSmaller));
	IconButton* fontUpBtn = new IconButton("fontUpBtn", InkIcon::kFontLarger,
		TipWithKey("Powiększ czcionkę", "Larger Font", "+").String(), new BMessage(kMsgFontLarger));
	IconButton* themeBtn = new IconButton("themeBtn", InkIcon::kTheme,
		TipWithKey("Motyw papieru", "Paper Theme", "M").String(), new BMessage(kMsgCycleTheme));

	BView* toolBar = new BView("toolBar", 0);
	fToolBar = toolBar;
	BLayoutBuilder::Group<>(toolBar, B_HORIZONTAL, 4)
		.SetInsets(8, 3, 8, 3)
		.Add(openBtn)
		.Add(new IconButton("backBtn", InkIcon::kPrev,
			TipWithKey("Wstecz", "Back", "←").String(), new BMessage('back')))
		.Add(fTocButton).Add(fSpreadButton)
		.AddStrut(8).Add(fontDownBtn).Add(fontUpBtn).Add(themeBtn).AddStrut(8)
		.Add(new IconButton("findBtn", InkIcon::kSearch,
			TipWithKey("Szukaj w książce", "Find in Book", "F").String(), new BMessage(kMsgToggleFind)))
		.Add((fBookmarkButton = new IconButton("bmkBtn", InkIcon::kBookmark,
			TipWithKey("Dodaj / usuń zakładkę", "Toggle Bookmark", "B").String(), new BMessage(kMsgToggleBookmark))))
		.Add(new IconButton("bmkNextBtn", InkIcon::kBookmarkNext,
			TipWithKey("Następna zakładka", "Next Bookmark", "G").String(), new BMessage(kMsgNextBookmark)))
		.Add(new IconButton("bmkListBtn", InkIcon::kToc,
			TipWithKey("Lista zakładek", "Bookmarks", "U").String(), new BMessage('obmk')))
		.Add(new IconButton("focusBtn", InkIcon::kFocus,
			TipWithKey("Tryb skupienia", "Focus Mode", "Enter").String(), new BMessage(kMsgToggleFocus)))
		.AddGlue();

	fTocView = new TocListView("tocView");
	fTocView->SetSelectionMessage(new BMessage(kMsgSelectChapter));
	fTocPane = new BScrollView("tocScroll", fTocView,
		B_WILL_DRAW | B_FRAME_EVENTS, false, true);

	fPageView = new PageView("pageView");
	fPageView->SetExplicitMinSize(BSize(260.0f, 220.0f));
	fPageView->SetChapterText("InkLeaf", "Start",
		Tr("Witaj w InkLeaf.\n\nKliknij ikonę folderu (Cmd+O), aby otworzyć EPUB lub MOBI.", "Welcome to InkLeaf.\n\nClick the folder icon (Cmd+O) to open an EPUB or MOBI."));

	fPrevButton = new IconButton("prevPage", InkIcon::kPrev,
		Tr("Poprzednia strona (←)", "Previous Page (←)"), new BMessage(kMsgPrevPage), 26.0f);
	fNextButton = new IconButton("nextPage", InkIcon::kNext,
		Tr("Następna strona (→)", "Next Page (→)"), new BMessage(kMsgNextPage), 26.0f);
	fPageLabel = new BStringView("pageLabel", "1 / 1");
	fPageLabel->SetAlignment(B_ALIGN_CENTER);

	fPageSlider = new BSlider("pageSlider", NULL,
		new BMessage('pgsl'), 1, 1, B_HORIZONTAL);
	fPageSlider->SetModificationMessage(new BMessage('pgsl'));
	fPageSlider->SetExplicitMinSize(BSize(110.0f, B_SIZE_UNSET));
	fPageSlider->SetExplicitMaxSize(BSize(220.0f, B_SIZE_UNSET));
	BView* pagePane = new BView("pagePane", 0);
	BLayoutBuilder::Group<>(pagePane, B_VERTICAL, 2)
		.Add(fPageView, 1.0f)
		.AddGroup(B_HORIZONTAL, 8)
			.SetInsets(12, 2, 12, 6)
			.Add(fPrevButton).AddGlue().Add(fPageLabel).Add(fPageSlider).AddGlue().Add(fNextButton)
		.End();

	fSplitView = new BSplitView(B_HORIZONTAL);
	fTocPane->SetExplicitMaxSize(BSize(175.0f, B_SIZE_UNSET));
	fSplitView->AddChild(fTocPane, 0.14f);
	fSplitView->AddChild(pagePane, 0.86f);

	fFindInput = new BTextControl("findInput", Tr("Szukaj:", "Find:"), "",
		new BMessage(kMsgDoFind));
	fFindBar = new BView("findBar", 0);
	BLayoutBuilder::Group<>(fFindBar, B_HORIZONTAL, 6)
		.SetInsets(8, 2, 8, 2)
		.Add(fFindInput, 1.0f)
		.Add(new IconButton("findNextBtn", InkIcon::kNext,
			Tr("Następne trafienie (Enter)", "Next Match (Enter)"), new BMessage(kMsgDoFind), 24.0f));
	fFindBar->Hide();
	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(menuBar).Add(toolBar).Add(fFindBar).Add(fSplitView, 1.0f);

	_LoadSettings();
	_RebuildRecentMenu();
	_UpdatePageBar();
	if (fAutoOpenLast && !fRecentPaths.empty())
		OpenPath(fRecentPaths[0].String());
	fPageView->MakeFocus(true);
}

void
BookWindow::DispatchMessage(BMessage* message, BHandler* handler)
{
	if (message->what == B_KEY_DOWN) {
		const char* bytes = NULL;
		if (message->FindString("bytes", &bytes) == B_OK
			&& bytes != NULL && (bytes[0] == 'c' || bytes[0] == 'C')
			&& (message->FindInt32("modifiers") & B_COMMAND_KEY) != 0) {
			fPageView->CopySelection();
			return;
		}
		if (message->FindString("bytes", &bytes) == B_OK
			&& bytes != NULL && (bytes[0] == B_RETURN || bytes[0] == '\r')
			&& fFindBar != NULL && !fFindBar->IsHidden()) {
			_FindNext();
			return;
		}
		if (message->FindString("bytes", &bytes) == B_OK
			&& bytes != NULL && bytes[0] == B_LEFT_ARROW
			&& (message->FindInt32("modifiers") & B_COMMAND_KEY) != 0
			&& !fNavHistory.empty()) {
			auto prev = fNavHistory.back();
			fNavHistory.pop_back();
			fPendingPage = prev.second;
			fTocView->Select(prev.first);
			return;
		}
		if (message->FindString("bytes", &bytes) == B_OK
			&& bytes != NULL && bytes[0] == B_ESCAPE && bytes[1] == '\0') {
			if (fFindBar != NULL && !fFindBar->IsHidden()) {
				BRect keep = Frame();
				fFindBar->Hide();
				ResizeTo(keep.Width(), keep.Height());
				fPageView->SetHighlight("");
				fPageView->MakeFocus(true);
				return;
			}
			if (fFocusMode) {
				_ToggleFocusMode();
				return;
			}
		}
	}
	BWindow::DispatchMessage(message, handler);
}

void
BookWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case B_ABOUT_REQUESTED:
		{
			BAlert* about = new BAlert(Tr("O programie InkLeaf", "About InkLeaf"),
				Tr("InkLeaf 0.9\n\nLekki, natywny czytnik e-booków EPUB i MOBI dla Haiku.\n" "Sygnatura: application/x-vnd.InkLeaf", "InkLeaf 0.9\n\nLightweight native EPUB and MOBI reader for Haiku.\n" "Signature: application/x-vnd.InkLeaf"),
				"OK", NULL, NULL, B_WIDTH_AS_USUAL, B_EMPTY_ALERT);
			app_info info;
			if (be_app->GetAppInfo(&info) == B_OK) {
				BFile appFile(&info.ref, B_READ_ONLY);
				BAppFileInfo fileInfo(&appFile);
				BBitmap* icon = new BBitmap(BRect(0, 0, 63, 63), B_RGBA32);
				if (fileInfo.GetIcon(icon, icon_size(64)) == B_OK)
					about->SetIcon(icon);
				else
					delete icon;
			}
			about->Go();
			break;
		}
		case 'back':
			if (!fNavHistory.empty()) {
				auto prev = fNavHistory.back();
				fNavHistory.pop_back();
				fPendingPage = prev.second;
				fTocView->Select(prev.first);
				fPageView->GoToPage(prev.second);
			}
			break;
		case 'tocj':
		{
			BString t;
			if (message->FindString("title", &t) == B_OK) {
				t.ToLower();
				int32 exact = -1;
				for (size_t i = 0; i < fCurrentBook.chapters.size(); ++i) {
					if (static_cast<int32>(i) == fCurrentChapter)
						continue;
					BString chTitle(fCurrentBook.chapters[i].title);
					chTitle.Trim();
					chTitle.ToLower();
					if (chTitle == t) {
						exact = static_cast<int32>(i);
						break;
					}
				}
				if (exact >= 0) {
					fNavHistory.push_back({fCurrentChapter, fPageView->CurrentPage()});
					fPendingPage = 0;
					fTocView->Select(exact);
					return;
				}
			}
			break;
		}
		case 'link':
		{
			BString ref;
			if (message->FindString("ref", &ref) == B_OK) {
				BString key("#");
				key << ref;
				auto it = fCurrentBook.anchors.find(key);
				if (it == fCurrentBook.anchors.end())
					it = fCurrentBook.anchors.find(BString("#fn") << ref);
				if (it != fCurrentBook.anchors.end()) {
					if (it->second.preview.Length() > 0) {
						(new BAlert(Tr("Przypis", "Footnote"),
							it->second.preview.String(), "OK"))->Go();
					}
					if (it->second.chapter != fCurrentChapter) {
						fNavHistory.push_back({fCurrentChapter, fPageView->CurrentPage()});
						fPendingPage = 0;
						fTocView->Select(it->second.chapter);
					}
				}
			}
			break;
		}
		case 'olib':
			(new LibraryWindow(BMessenger(this)))->Show();
			break;
		case kMsgLibraryOpen:
		{
			BString lp;
			if (message->FindString("path", &lp) == B_OK) {
				UpdateIfNeeded();
				OpenPath(lp.String());
			}
			break;
		}
		case 'clsb': _CloseBook(); break;
		case kMsgBookLoaded:
		{
			void* raw = NULL;
			message->FindPointer("result", &raw);
			BookLoadResult* res = static_cast<BookLoadResult*>(raw);
			if (res == NULL) break;
			if (res->token != fLoadToken) { delete res; break; }
			if (res->status != B_OK) {
				(new BAlert("InkLeaf", res->error.String(), "OK",
					NULL, NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT))->Go();
				delete res;
				break;
			}
			fCurrentPath = res->path;
			fCurrentBook = res->doc;
			_AddRecent(res->path.String());
			while (fTocView->CountItems() > 0)
				delete fTocView->RemoveItem((int32)0);
			for (const BookChapter& chapter : fCurrentBook.chapters)
				fTocView->AddItem(new TocItem(chapter.title.String()));
			BString title("InkLeaf — ");
			title << fCurrentBook.title;
			if (!fCurrentBook.author.IsEmpty())
				title << " (" << fCurrentBook.author << ")";
			SetTitle(title.String());
			if (!fCurrentBook.chapters.empty()) {
				int32 ch = _LoadAttrInt(res->path.String(), kAttrChapter);
				if (ch < 0 || (size_t)ch >= fCurrentBook.chapters.size()) ch = 0;
				fPendingPage = _LoadAttrInt(res->path.String(), kAttrPage);
				fTocView->Select(ch);
				fPageView->MakeFocus(true);
			}
			delete res;
			break;
		}
		case kMsgOpenBook:
			if (fOpenPanel == NULL) {
				fOpenPanel = new BFilePanel(B_OPEN_PANEL,
					new BMessenger(this), NULL, B_FILE_NODE, false,
					NULL, new BookRefFilter());
			}
			fOpenPanel->Show();
			break;
		case B_SIMPLE_DATA:
		case B_REFS_RECEIVED:
		{
			entry_ref ref;
			if (message->FindRef("refs", &ref) == B_OK) {
				BPath path(&ref);
				if (path.InitCheck() == B_OK)
					OpenPath(path.Path());
			}
			break;
		}
		case kMsgSelectChapter:
		{
			int32 sel = fTocView->CurrentSelection();
			if (sel == fCurrentChapter && fPendingPage == 0)
				break;
			int32 page = fPendingPage;
			fPendingPage = 0;
			_DisplayChapter(sel, page);
			break;
		}
		case kMsgToggleToc:
		{
			bool hidden = !fTocPane->IsHidden();
			if (hidden) fTocPane->Hide(); else fTocPane->Show();
			fTocButton->SetActive(!hidden);
			break;
		}
		case kMsgToggleSpread:
		{
			bool next = !fPageView->SpreadEnabled();
			fPageView->SetSpreadEnabled(next);
			fSpreadButton->SetActive(next);
			break;
		}
		case kMsgFontSmaller: fPageView->AdjustFontSize(-1.0f); break;
		case kMsgFontLarger: fPageView->AdjustFontSize(1.0f); break;
		case kMsgCycleTheme: fPageView->CycleTheme(); break;
		case 'cfnt': fPageView->CycleFontFamily(); break;
		case 'clsp': fPageView->CycleLineSpacing(); break;
		case 'ostw':
		{
			SettingsWindow* sw = new SettingsWindow(BMessenger(this),
				static_cast<int32>(fPageView->Theme()),
				fPageView->FontFamilyIndex(), fPageView->FontSize(),
				fPageView->ExtraLeading(), fPageView->MarginX(),
				fPageView->SpreadEnabled(), fAutoOpenLast, fUiLang.String());
			sw->Show();
			break;
		}
		case kMsgApplySettings:
		{
			int32 t = 0, fam = 0;
			float sz = 15.0f, ld = 6.0f, mg = 38.0f;
			bool spr = true;
			if (message->FindInt32("theme", &t) == B_OK)
				fPageView->SetTheme(static_cast<PaperTheme>(t));
			message->FindInt32("family", &fam);
			message->FindFloat("fontSize", &sz);
			message->FindFloat("extraLeading", &ld);
			message->FindFloat("marginX", &mg);
			fPageView->SetFontSize(sz);
			fPageView->SetTypography(fam, ld, mg);
			message->FindBool("autoOpenLast", &fAutoOpenLast);
			message->FindString("uiLang", &fUiLang);
			if (message->FindBool("spread", &spr) == B_OK) {
				fPageView->SetSpreadEnabled(spr);
				fSpreadButton->SetActive(spr);
			}
			_SaveSettings();
			break;
		}
		case 'cmrg': fPageView->CycleMargins(); break;
		case kMsgToggleFind:
		{
			BRect keep = Frame();
			if (fFindBar->IsHidden()) {
				fFindBar->Show();
				ResizeTo(keep.Width(), keep.Height());
				fFindInput->MakeFocus(true);
			} else {
				fFindBar->Hide();
				ResizeTo(keep.Width(), keep.Height());
				fPageView->SetHighlight("");
				fPageView->MakeFocus(true);
			}
			break;
		}
		case kMsgDoFind: _FindNext(); break;
		case kMsgToggleBookmark:
		{
			int32 off = 0;
			message->FindInt32("offset", &off);
			_ToggleBookmark(off);
			break;
		}
		case 'obmk':
			if (!fCurrentPath.IsEmpty())
				(new BookmarksWindow(BMessenger(this), fCurrentPath.String(),
					fCurrentBook))->Show();
			break;
		case kMsgJumpBookmark:
		{
			int32 ch = 0, pg = 0;
			if (message->FindInt32("chapter", &ch) == B_OK
				&& message->FindInt32("page", &pg) == B_OK
				&& ch >= 0 && static_cast<size_t>(ch) < fCurrentBook.chapters.size()) {
				fNavHistory.push_back({fCurrentChapter, fPageView->CurrentPage()});
				fPendingPage = pg;
				fTocView->Select(ch);
				fPageView->GoToPage(pg);
			}
			break;
		}
		case kMsgNextBookmark: _JumpNextBookmark(); break;
		case kMsgToggleFocus: _ToggleFocusMode(); break;
		case kMsgOpenRecent:
		{
			BString rp;
			if (message->FindString("path", &rp) == B_OK)
				OpenPath(rp.String());
			break;
		}
		case kMsgClearRecent:
			fRecentPaths.clear();
			_RebuildRecentMenu();
			_SaveSettings();
			break;
		case kMsgPrevPage:
			if (!fPageView->PreviousPage() && fCurrentChapter > 0) {
				fPendingPage = 0;
				fTocView->Select(fCurrentChapter - 1);
			}
			break;
		case kMsgNextPage:
			if (!fPageView->NextPage() && fCurrentChapter >= 0
				&& (size_t)(fCurrentChapter + 1) < fCurrentBook.chapters.size()) {
				fPendingPage = 0;
				fTocView->Select(fCurrentChapter + 1);
			}
			break;
		case 'pgsl':
		{
			int32 step = fPageView->SpreadEnabled() ? 2 : 1;
			int32 target = (fPageSlider->Value() - 1) * step;
			if (target != fPageView->CurrentPage())
				fPageView->GoToPage(target);
			break;
		}
		case kMsgPageChanged:
			_UpdatePageBar();
			if (!fCurrentPath.IsEmpty())
				_SaveAttrInt(fCurrentPath.String(), kAttrPage,
					fPageView->CurrentPage());
			break;
		default:
			BWindow::MessageReceived(message);
			break;
	}
}

int32
BookWindow::_LoadThreadEntry(void* data)
{
	BookLoadJob* job = static_cast<BookLoadJob*>(data);
	BookLoadResult* res = new BookLoadResult();
	res->path = job->path;
	res->token = job->token;
	res->status = BookLoader::Load(job->path.String(), res->doc, res->error);
	BMessage done(kMsgBookLoaded);
	done.AddPointer("result", res);
	if (job->target.SendMessage(&done) != B_OK) delete res;
	delete job;
	return B_OK;
}

void
BookWindow::OpenPath(const char* path)
{
	BookLoadJob* job = new BookLoadJob{BMessenger(this), BString(path), ++fLoadToken};
	SetTitle("InkLeaf — …");
	thread_id tid = spawn_thread(_LoadThreadEntry, "inkleaf_bookload", B_NORMAL_PRIORITY, job);
	if (tid >= 0) resume_thread(tid);
	else _LoadThreadEntry(job);
}

void
BookWindow::_DisplayChapter(int32 index, int32 initialPage)
{
	if (index < 0 || (size_t)index >= fCurrentBook.chapters.size())
		return;
	fCurrentChapter = index;
	const BookChapter& ch = fCurrentBook.chapters[index];
	fPageView->SetChapterText(fCurrentBook.title.String(),
		ch.title.String(), ch.plainText.String(), initialPage, &ch.images);
	if (!fCurrentPath.IsEmpty())
		_SaveAttrInt(fCurrentPath.String(), kAttrChapter, index);
}

void
BookWindow::_UpdatePageBar()
{
	int32 cur = fPageView->CurrentPage() + 1;
	int32 total = fPageView->PageCount() > 0 ? fPageView->PageCount() : 1;
	int64 beforeChars = 0;
	int64 totalChars = 0;
	for (size_t i = 0; i < fCurrentBook.chapters.size(); ++i) {
		int64 len = fCurrentBook.chapters[i].plainText.CountChars();
		if (static_cast<int32>(i) < fCurrentChapter)
			beforeChars += len;
		totalChars += len;
	}
	BString label;
	if (totalChars > 0 && fCurrentChapter >= 0) {
		int64 curLen = fCurrentBook.chapters[fCurrentChapter].plainText.CountChars();
		double progress = (beforeChars + curLen * (double)cur / (double)total)
			/ (double)totalChars;
		int pct = static_cast<int>(progress * 100.0 + 0.5);
		if (pct > 100) pct = 100;
		label.SetToFormat(Tr("Strona %d / %d  •  %d%% książki", "Page %d / %d  •  %d%% of book"),
			(int)cur, (int)total, pct);
	} else {
		label.SetToFormat(Tr("Strona %d / %d", "Page %d / %d"), (int)cur, (int)total);
	}
	fPageLabel->SetText(label.String());
	_SyncBookmarkVisual();
	if (fPageSlider != NULL) {
		int32 step = fPageView->SpreadEnabled() ? 2 : 1;
		int32 slots = (total + step - 1) / step;
		if (slots < 1) slots = 1;
		int32 slotCur = (fPageView->CurrentPage() / step) + 1;
		if (slotCur > slots) slotCur = slots;
		int32 minV = 0, maxV = 0;
		fPageSlider->GetLimits(&minV, &maxV);
		bool limitsChanged = (minV != 1 || maxV != slots);
		if (limitsChanged)
			fPageSlider->SetLimits(1, slots);
		fPageSlider->SetKeyIncrementValue(1);
		if (limitsChanged || (!fPageSlider->IsFocus() && fPageSlider->Value() != slotCur)) {
			fPageSlider->SetValue(slotCur);
			fPageSlider->Invalidate();
		}
		fPageSlider->SetEnabled(slots > 1);
	}
}

int32
BookWindow::_LoadAttrInt(const char* path, const char* attrName)
{
	BNode node(path);
	if (node.InitCheck() != B_OK)
		return 0;
	int32 val = 0;
	ssize_t rd = node.ReadAttr(attrName, B_INT32_TYPE, 0, &val, sizeof(val));
	return rd == (ssize_t)sizeof(val) ? val : 0;
}

void
BookWindow::_SaveAttrInt(const char* path, const char* attrName, int32 value)
{
	BNode node(path);
	if (node.InitCheck() == B_OK)
		node.WriteAttr(attrName, B_INT32_TYPE, 0, &value, sizeof(value));
}

bool
BookWindow::QuitRequested()
{
	_SaveSettings();
	be_app->PostMessage(B_QUIT_REQUESTED);
	return true;
}

void
BookWindow::_LoadSettings()
{
	BPath p;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &p) != B_OK)
		return;
	p.Append("InkLeaf_settings");
	BFile file(p.Path(), B_READ_ONLY);
	BMessage msg;
	if (file.InitCheck() != B_OK || msg.Unflatten(&file) != B_OK)
		return;
	BRect savedFrame;
	if (msg.FindRect("windowFrame", &savedFrame) == B_OK
		&& savedFrame.IsValid() && savedFrame.Width() >= 420.0f
		&& savedFrame.Height() >= 300.0f) {
		BScreen screen(this);
		if (screen.Frame().Intersects(savedFrame)) {
			MoveTo(savedFrame.LeftTop());
			ResizeTo(savedFrame.Width(), savedFrame.Height());
		}
	}
	float fontSize = 15.0f;
	if (msg.FindFloat("fontSize", &fontSize) == B_OK)
		fPageView->SetFontSize(fontSize);
	int32 fam = 0;
	float lead = 6.0f, mrg = 38.0f;
	msg.FindInt32("fontFamily", &fam);
	msg.FindFloat("extraLeading", &lead);
	msg.FindFloat("marginX", &mrg);
	fPageView->SetTypography(fam, lead, mrg);
	int32 theme = 0;
	if (msg.FindInt32("theme", &theme) == B_OK && theme >= 0 && theme <= 2)
		fPageView->SetTheme(static_cast<PaperTheme>(theme));
	bool spread = true;
	if (msg.FindBool("spread", &spread) == B_OK) {
		fPageView->SetSpreadEnabled(spread);
		fSpreadButton->SetActive(spread);
	}
	fRecentPaths.clear();
	BString rp;
	for (int32 i = 0; msg.FindString("recent", i, &rp) == B_OK; ++i)
		fRecentPaths.push_back(rp);
	msg.FindBool("autoOpenLast", &fAutoOpenLast);
	msg.FindString("uiLang", &fUiLang);
}

void
BookWindow::_SaveSettings()
{
	BPath p;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &p) != B_OK)
		return;
	p.Append("InkLeaf_settings");
	BMessage msg;
	BFile rf(p.Path(), B_READ_ONLY);
	if (rf.InitCheck() == B_OK)
		msg.Unflatten(&rf);
	msg.RemoveName("windowFrame");
	msg.RemoveName("fontSize");
	msg.RemoveName("fontFamily");
	msg.RemoveName("extraLeading");
	msg.RemoveName("marginX");
	msg.RemoveName("theme");
	msg.RemoveName("spread");
	msg.RemoveName("recent");
	msg.RemoveName("autoOpenLast");
	msg.RemoveName("uiLang");
	msg.AddRect("windowFrame", fFocusMode && fSavedWindowFrame.IsValid() ? fSavedWindowFrame : Frame());
	msg.AddFloat("fontSize", fPageView->FontSize());
	msg.AddInt32("fontFamily", fPageView->FontFamilyIndex());
	msg.AddFloat("extraLeading", fPageView->ExtraLeading());
	msg.AddFloat("marginX", fPageView->MarginX());
	msg.AddInt32("theme", static_cast<int32>(fPageView->Theme()));
	msg.AddBool("spread", fPageView->SpreadEnabled());
	msg.AddBool("autoOpenLast", fAutoOpenLast);
	if (!fUiLang.IsEmpty()) msg.AddString("uiLang", fUiLang.String());
	for (const BString& rp : fRecentPaths)
		msg.AddString("recent", rp.String());
	BFile file(p.Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (file.InitCheck() == B_OK)
		msg.Flatten(&file);
}

void
BookWindow::_FindNext()
{
	const char* q = fFindInput->Text();
	if (q == NULL)
		return;
	BString needle(q);
	needle.Trim();
	fPageView->SetHighlight(needle.String());
	if (needle.Length() == 0 || fCurrentBook.chapters.empty())
		return;
	auto cleanText = [](const BString& src) {
		BString out;
		for (int32 i = 0; i < src.Length(); ++i) {
			unsigned char c = static_cast<unsigned char>(src[i]);
			if (c >= 0x20 || c == '\n' || c == ' ')
				out.Append(src[i], 1);
		}
		return out;
	};
	int32 startCh = fCurrentChapter >= 0 ? fCurrentChapter : 0;
	int32 pg = fPageView->FindTextOnPage(needle.String(),
		fPageView->NextSearchPage());
	if (pg >= 0) {
		fPageView->GoToPage(pg);
		return;
	}
	size_t total = fCurrentBook.chapters.size();
	for (size_t step = 1; step <= total; ++step) {
		int32 idx = static_cast<int32>((startCh + step) % total);
		BString hay = cleanText(fCurrentBook.chapters[idx].plainText);
		if (hay.IFindFirst(needle) != B_ERROR) {
			_DisplayChapter(idx, 0);
			fTocView->Select(idx, false);
			int32 hit = fPageView->FindTextOnPage(needle.String(), 0);
			if (hit >= 0)
				fPageView->GoToPage(hit);
			return;
		}
	}
}


static BString
ReadBookmarksAttr(const char* path)
{
	BNode node(path);
	if (node.InitCheck() != B_OK)
		return BString();
	char buf[4096];
	std::memset(buf, 0, sizeof(buf));
	ssize_t n = node.ReadAttr("InkLeaf:bookmarks", B_STRING_TYPE, 0, buf, sizeof(buf) - 1);
	return n > 0 ? BString(buf, static_cast<int32>(n)) : BString();
}

static void
WriteBookmarksAttr(const char* path, const BString& val)
{
	BNode node(path);
	if (node.InitCheck() == B_OK)
		node.WriteAttr("InkLeaf:bookmarks", B_STRING_TYPE, 0,
			val.String(), static_cast<size_t>(val.Length() + 1));
}

void
BookWindow::_SyncBookmarkVisual()
{
	if (fCurrentPath.IsEmpty() || fCurrentChapter < 0) {
		fPageView->SetBookmarked(false, false);
		if (fBookmarkButton != NULL) fBookmarkButton->SetActive(false);
		return;
	}
	BString raw = ReadBookmarksAttr(fCurrentPath.String());
	BString padded(",");
	padded << raw << ",";
	BString kLeft, kRight;
	kLeft.SetToFormat(",%d:%d,", (int)fCurrentChapter, (int)fPageView->CurrentPage());
	kRight.SetToFormat(",%d:%d,", (int)fCurrentChapter, (int)(fPageView->CurrentPage() + 1));
	bool hasL = padded.FindFirst(kLeft) != B_ERROR;
	bool hasR = fPageView->SpreadEnabled() && padded.FindFirst(kRight) != B_ERROR;
	fPageView->SetBookmarked(hasL, hasR);
	if (fBookmarkButton != NULL)
		fBookmarkButton->SetActive(hasL || hasR);
}

void
BookWindow::_ToggleBookmark(int32 pageOffset)
{
	if (fCurrentPath.IsEmpty() || fCurrentChapter < 0)
		return;
	BNode node(fCurrentPath.String());
	if (node.InitCheck() != B_OK)
		return;
	BString raw;
	raw = ReadBookmarksAttr(fCurrentPath.String());
	BString key;
	int32 targetPage = fPageView->CurrentPage() + pageOffset;
	if (targetPage >= fPageView->PageCount()) return;
	key.SetToFormat("%d:%d", (int)fCurrentChapter, (int)targetPage);
	BString updated;
	bool removed = false;
	int32 pos = 0;
	while (pos < raw.Length()) {
		int32 comma = raw.FindFirst(',', pos);
		BString tok;
		int32 ln = (comma == B_ERROR ? raw.Length() : comma) - pos;
		raw.CopyInto(tok, pos, ln);
		pos = (comma == B_ERROR) ? raw.Length() : comma + 1;
		if (tok.Length() == 0) continue;
		if (tok == key) { removed = true; continue; }
		if (updated.Length() > 0) updated << ",";
		updated << tok;
	}
	if (!removed) {
		if (updated.Length() > 0) updated << ",";
		updated << key;
	}
	WriteBookmarksAttr(fCurrentPath.String(), updated);
	BString notes;
	char nbuf[8192];
	std::memset(nbuf, 0, sizeof(nbuf));
	ssize_t nn = node.ReadAttr("InkLeaf:bookmark_notes", B_STRING_TYPE, 0, nbuf, sizeof(nbuf) - 1);
	if (nn > 0) notes.SetTo(nbuf, static_cast<int32>(nn));
	BString filtered;
	int32 np = 0;
	while (np < notes.Length()) {
		int32 nl = notes.FindFirst('\n', np);
		int32 ln = (nl == B_ERROR ? notes.Length() : nl) - np;
		BString line;
		notes.CopyInto(line, np, ln);
		np = (nl == B_ERROR) ? notes.Length() : nl + 1;
		if (line.Length() == 0 || line.StartsWith(BString(key) << "="))
			continue;
		if (filtered.Length() > 0) filtered << "\n";
		filtered << line;
	}
	if (!removed) {
		BString snip = fPageView->SelectedText();
		if (snip.Length() == 0) snip = fPageView->PageSnippet(targetPage);
		snip.ReplaceAll("\n", " ");
		if (filtered.Length() > 0) filtered << "\n";
		filtered << key << "=" << snip;
	}
	node.WriteAttr("InkLeaf:bookmark_notes", B_STRING_TYPE, 0,
		filtered.String(), static_cast<size_t>(filtered.Length() + 1));
	_SyncBookmarkVisual();
}

void
BookWindow::_JumpNextBookmark()
{
	if (fCurrentPath.IsEmpty())
		return;
	BNode node(fCurrentPath.String());
	BString raw;
	if (node.InitCheck() != B_OK || node.ReadAttrString("InkLeaf:bookmarks", &raw) != B_OK
		|| raw.Length() == 0)
		return;
	BString cur;
	cur.SetToFormat("%d:%d", (int)fCurrentChapter, (int)fPageView->CurrentPage());
	BString first, pick;
	bool takeNext = false;
	int32 pos = 0;
	while (pos < raw.Length()) {
		int32 comma = raw.FindFirst(',', pos);
		BString tok;
		int32 ln = (comma == B_ERROR ? raw.Length() : comma) - pos;
		raw.CopyInto(tok, pos, ln);
		pos = (comma == B_ERROR) ? raw.Length() : comma + 1;
		if (tok.Length() == 0) continue;
		if (first.Length() == 0) first = tok;
		if (takeNext && pick.Length() == 0) pick = tok;
		if (tok == cur) takeNext = true;
	}
	if (pick.Length() == 0) pick = first;
	int ch = 0, pg = 0;
	if (sscanf(pick.String(), "%d:%d", &ch, &pg) == 2
		&& ch >= 0 && (size_t)ch < fCurrentBook.chapters.size()) {
		fPendingPage = pg;
		fTocView->Select(ch);
		fPageView->GoToPage(pg);
	}
}

void
BookWindow::_ToggleFocusMode()
{
	fFocusMode = !fFocusMode;
	fPageView->SetShowExitCorner(fFocusMode);
	if (fFocusMode) fPageView->SetFocusLocked(true);
	if (fFocusMode) {
		fSavedWindowFrame = Frame();
		if (!fMenuBar->IsHidden()) fMenuBar->Hide();
		if (!fToolBar->IsHidden()) fToolBar->Hide();
		if (!fFindBar->IsHidden()) fFindBar->Hide();
		if (!fTocPane->IsHidden()) fTocPane->Hide();
		SetLook(B_BORDERED_WINDOW_LOOK);
		BRect scr = BScreen(this).Frame();
		MoveTo(scr.LeftTop());
		ResizeTo(scr.Width(), scr.Height());
	} else {
		SetLook(B_TITLED_WINDOW_LOOK);
		if (fSavedWindowFrame.IsValid()) {
			MoveTo(fSavedWindowFrame.LeftTop());
			ResizeTo(fSavedWindowFrame.Width(), fSavedWindowFrame.Height());
		}
		if (fMenuBar->IsHidden()) fMenuBar->Show();
		if (fToolBar->IsHidden()) fToolBar->Show();
		if (fTocButton->Value() == B_CONTROL_OFF && fTocPane->IsHidden()) fTocPane->Show();
	}
	if (!fFocusMode) fPageView->SetFocusLocked(false);
	Activate(true);
	fPageView->MakeFocus(true);
}

void
BookWindow::_AddRecent(const char* path)
{
	BString item(path);
	for (auto it = fRecentPaths.begin(); it != fRecentPaths.end(); ) {
		if (*it == item) it = fRecentPaths.erase(it);
		else ++it;
	}
	fRecentPaths.insert(fRecentPaths.begin(), item);
	if (fRecentPaths.size() > 8)
		fRecentPaths.resize(8);
	_RebuildRecentMenu();
	_SaveSettings();
}

void
BookWindow::_RebuildRecentMenu()
{
	if (fRecentMenu == NULL)
		return;
	while (fRecentMenu->CountItems() > 0)
		delete fRecentMenu->RemoveItem((int32)0);
	if (fRecentPaths.empty()) {
		BMenuItem* empty = new BMenuItem(Tr("(Brak)", "(Empty)"), NULL);
		empty->SetEnabled(false);
		fRecentMenu->AddItem(empty);
		return;
	}
	for (const BString& rp : fRecentPaths) {
		BPath p(rp.String());
		BMessage* m = new BMessage(kMsgOpenRecent);
		m->AddString("path", rp.String());
		fRecentMenu->AddItem(new IconMenuItem(p.Leaf(), InkIcon::kRecent, m));
	}
	fRecentMenu->AddSeparatorItem();
	fRecentMenu->AddItem(new IconMenuItem(Tr("Wyczyść listę", "Clear List"), InkIcon::kQuit,
		new BMessage(kMsgClearRecent)));
}

void
BookWindow::_CloseBook()
{
	fCurrentPath = "";
	fCurrentBook = BookDocument();
	fCurrentChapter = -1;
	fPendingPage = 0;
	fNavHistory.clear();
	while (fTocView->CountItems() > 0)
		delete fTocView->RemoveItem((int32)0);
	fPageView->SetHighlight("");
	fPageView->SetBookmarked(false, false);
	fPageView->SetChapterText("InkLeaf", "Start",
		Tr("Witaj w InkLeaf.\n\nKliknij ikonę folderu (Alt+O), aby otworzyć EPUB lub MOBI.",
			"Welcome to InkLeaf.\n\nClick the folder icon (Alt+O) to open an EPUB or MOBI."));
	SetTitle("InkLeaf");
	_SyncBookmarkVisual();
	_UpdatePageBar();
}
