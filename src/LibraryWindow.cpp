#include "LibraryWindow.h"
#include "AppLocale.h"
#include "BookLoader.h"

#include <BitmapStream.h>
#include <Button.h>
#include <DataIO.h>
#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <LayoutBuilder.h>
#include <Node.h>
#include <fs_attr.h>
#include <Path.h>
#include <ScrollView.h>
#include <TranslationUtils.h>
#include <TranslatorRoster.h>
#include <TypeConstants.h>

#include <algorithm>
#include <vector>

static const uint32 kMsgLibRefresh = 'lbrf';
static const uint32 kMsgLibInvoke = 'lbiv';
static const uint32 kMsgLibPickDir = 'lbpd';
static const uint32 kMsgLibBegin = 'lbbg';
static const uint32 kMsgLibItem = 'lbit';
static const uint32 kMsgLibDone = 'lbdn';
static const char* kAttrCoverCache = "InkLeaf:cover";

class LibraryBookItem : public BListItem {
public:
	LibraryBookItem(const char* title, const char* info, BBitmap* cover)
		: BListItem(0, true), fTitle(title), fInfo(info), fCover(cover) {}
	virtual ~LibraryBookItem() { delete fCover; }

	virtual void Update(BView* owner, const BFont* font)
	{
		BListItem::Update(owner, font);
		SetHeight(68.0f);
	}

	virtual void DrawItem(BView* owner, BRect frame, bool complete)
	{
		rgb_color bg = IsSelected()
			? ui_color(B_LIST_SELECTED_BACKGROUND_COLOR) : owner->ViewColor();
		if (IsSelected() || complete) {
			owner->SetLowColor(bg);
			owner->FillRect(frame, B_SOLID_LOW);
		}
		BRect thumb(frame.left + 8.0f, frame.top + 6.0f,
			frame.left + 48.0f, frame.bottom - 6.0f);
		if (fCover != NULL) {
			owner->SetDrawingMode(B_OP_COPY);
			owner->DrawBitmap(fCover, fCover->Bounds(), thumb);
		} else {
			owner->SetHighColor(244, 236, 218);
			owner->FillRect(thumb);
			owner->SetHighColor(175, 162, 140);
			owner->StrokeRect(thumb);
		}
		float textX = thumb.right + 12.0f;
		float availW = frame.right - textX - 10.0f;
		BString title(fTitle);
		owner->TruncateString(&title, B_TRUNCATE_END, availW);
		owner->SetHighColor(IsSelected()
			? ui_color(B_LIST_SELECTED_ITEM_TEXT_COLOR)
			: ui_color(B_LIST_ITEM_TEXT_COLOR));
		owner->DrawString(title.String(), BPoint(textX, frame.top + 26.0f));
		if (!fInfo.IsEmpty()) {
			BString info(fInfo);
			owner->TruncateString(&info, B_TRUNCATE_END, availW);
			owner->SetHighColor(tint_color(ui_color(B_LIST_ITEM_TEXT_COLOR),
				B_LIGHTEN_1_TINT));
			owner->DrawString(info.String(), BPoint(textX, frame.top + 48.0f));
		}
	}

private:
	BString fTitle;
	BString fInfo;
	BBitmap* fCover;
};

static bool
IsBookFileName(const char* name)
{
	BString s(name);
	s.ToLower();
	return s.EndsWith(".epub") || s.EndsWith(".mobi") || s.EndsWith(".prc")
		|| s.EndsWith(".azw3") || s.EndsWith(".fb2")
		|| s.EndsWith(".txt") || s.EndsWith(".md") || s.EndsWith(".markdown");
}

static BBitmap*
ScaleThumbnail(BBitmap* src)
{
	BRect dstRect(0, 0, 39, 55);
	BBitmap* dst = new BBitmap(dstRect, B_RGBA32, true);
	BView* canvas = new BView(dstRect, "thumb", B_FOLLOW_ALL, 0);
	dst->Lock();
	dst->AddChild(canvas);
	canvas->SetDrawingMode(B_OP_COPY);
	canvas->DrawBitmap(src, src->Bounds(), dstRect);
	canvas->Sync();
	dst->RemoveChild(canvas);
	delete canvas;
	dst->Unlock();
	delete src;
	return dst;
}

static BBitmap*
LoadOrCacheCover(const char* path)
{
	BNode node(path);
	attr_info info;
	if (node.InitCheck() == B_OK && node.GetAttrInfo(kAttrCoverCache, &info) == B_OK
		&& info.size > 0 && info.size < 65536) {
		std::vector<uint8_t> cached(static_cast<size_t>(info.size));
		if (node.ReadAttr(kAttrCoverCache, B_RAW_TYPE, 0, cached.data(),
			cached.size()) == info.size) {
			BMemoryIO io(cached.data(), cached.size());
			BBitmap* bm = BTranslationUtils::GetBitmap(&io);
			if (bm != NULL)
				return bm;
		}
	}
	BookDocument doc;
	BString err;
	if (BookLoader::Load(path, doc, err) != B_OK)
		return NULL;
	for (const BookChapter& ch : doc.chapters) {
		if (ch.images.empty() || ch.images[0].bytes.empty())
			continue;
		BMemoryIO io(ch.images[0].bytes.data(), ch.images[0].bytes.size());
		BBitmap* raw = BTranslationUtils::GetBitmap(&io);
		if (raw == NULL)
			continue;
		BBitmap* thumb = ScaleThumbnail(raw);
		BBitmapStream stream(thumb);
		BMallocIO pngOut;
		if (BTranslatorRoster::Default()->Translate(&stream, NULL, NULL,
			&pngOut, B_PNG_FORMAT) == B_OK && pngOut.BufferLength() > 0
			&& pngOut.BufferLength() < 65536 && node.InitCheck() == B_OK) {
			node.WriteAttr(kAttrCoverCache, B_RAW_TYPE, 0,
				pngOut.Buffer(), pngOut.BufferLength());
		}
		BBitmap* detached = NULL;
		stream.DetachBitmap(&detached);
		return detached;
	}
	return NULL;
}

LibraryWindow::LibraryWindow(BMessenger target)
	: BWindow(BRect(180, 120, 760, 520), Tr("Biblioteka", "Library"),
		B_TITLED_WINDOW, B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE),
	fTarget(target), fListView(NULL), fFolderLabel(NULL),
	fProgressBar(NULL), fDirPanel(NULL), fScanThread(-1),
	fCancelScan(false), fScanToken(0)
{
	_LoadFolder();
	fFolderLabel = new BStringView("folderLabel", "");
	fProgressBar = new BStatusBar("scanProgress");
	fProgressBar->Hide();
	fListView = new BListView("libraryList");
	fListView->SetInvocationMessage(new BMessage(kMsgLibInvoke));
	BScrollView* scroll = new BScrollView("libScroll", fListView,
		B_WILL_DRAW | B_FRAME_EVENTS, false, true);
	BLayoutBuilder::Group<>(this, B_VERTICAL, 8)
		.SetInsets(10)
		.Add(fFolderLabel).Add(fProgressBar).Add(scroll, 1.0f)
		.AddGroup(B_HORIZONTAL, 6)
			.Add(new BButton("pickDirBtn", Tr("Katalog…", "Folder…"),
				new BMessage(kMsgLibPickDir)))
			.Add(new BButton("refreshBtn", Tr("Odśwież", "Refresh"),
				new BMessage(kMsgLibRefresh)))
			.AddGlue()
			.Add(new BButton("openBtn", Tr("Otwórz", "Open"),
				new BMessage(kMsgLibInvoke)))
		.End();
	_StartScan();
}

LibraryWindow::~LibraryWindow()
{
	_StopScan();
	delete fDirPanel;
}

void
LibraryWindow::_StopScan()
{
	fCancelScan = true;
	if (fScanThread >= 0) {
		status_t ignored = B_OK;
		wait_for_thread(fScanThread, &ignored);
		fScanThread = -1;
	}
}

void
LibraryWindow::_StartScan()
{
	_StopScan();
	while (fListView->CountItems() > 0)
		delete fListView->RemoveItem((int32)0);
	fPaths.clear();
	if (fCustomDir.IsEmpty()) {
		fFolderLabel->SetText(Tr("Wybierz katalog z książkami", "Select a book folder"));
		return;
	}
	BString info(Tr("Katalog: ", "Folder: "));
	info << fCustomDir;
	fFolderLabel->SetText(info.String());
	fCancelScan = false;
	++fScanToken;
	fScanThread = spawn_thread(_ScanThreadEntry, "inkleaf_libscan",
		B_LOW_PRIORITY, this);
	if (fScanThread >= 0)
		resume_thread(fScanThread);
}

int32
LibraryWindow::_ScanThreadEntry(void* data)
{
	LibraryWindow* self = static_cast<LibraryWindow*>(data);
	int32 token = self->fScanToken;
	BString dir = self->fCustomDir;
	BMessenger target(self);
	std::vector<BString> files;
	self->_CollectFiles(dir.String(), 0, files);
	std::sort(files.begin(), files.end());
	files.erase(std::unique(files.begin(), files.end()), files.end());

	BMessage beginMsg(kMsgLibBegin);
	beginMsg.AddInt32("token", token);
	beginMsg.AddInt32("total", static_cast<int32>(files.size()));
	target.SendMessage(&beginMsg);

	for (size_t i = 0; i < files.size() && !self->fCancelScan; ++i) {
		BBitmap* cover = LoadOrCacheCover(files[i].String());
		BMessage itemMsg(kMsgLibItem);
		itemMsg.AddInt32("token", token);
		itemMsg.AddString("path", files[i].String());
		itemMsg.AddPointer("cover", cover);
		if (target.SendMessage(&itemMsg) != B_OK)
			delete cover;
	}
	BMessage doneMsg(kMsgLibDone);
	doneMsg.AddInt32("token", token);
	target.SendMessage(&doneMsg);
	return B_OK;
}

void
LibraryWindow::_CollectFiles(const char* dirPath, int depth,
	std::vector<BString>& outPaths)
{
	if (depth > 12 || fCancelScan)
		return;
	BDirectory dir(dirPath);
	if (dir.InitCheck() != B_OK)
		return;
	BEntry entry;
	while (!fCancelScan && dir.GetNextEntry(&entry) == B_OK) {
		BPath p;
		if (entry.GetPath(&p) != B_OK) continue;
		if (entry.IsDirectory())
			_CollectFiles(p.Path(), depth + 1, outPaths);
		else if (entry.IsFile() && IsBookFileName(p.Leaf()))
			outPaths.push_back(BString(p.Path()));
	}
}

void
LibraryWindow::_LoadFolder()
{
	BPath p;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &p) != B_OK) return;
	p.Append("InkLeaf_settings");
	BFile file(p.Path(), B_READ_ONLY);
	BMessage msg;
	if (file.InitCheck() == B_OK && msg.Unflatten(&file) == B_OK)
		msg.FindString("libraryDir", &fCustomDir);
}

void
LibraryWindow::_SaveFolder()
{
	BPath p;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &p) != B_OK) return;
	p.Append("InkLeaf_settings");
	BMessage msg;
	BFile rf(p.Path(), B_READ_ONLY);
	if (rf.InitCheck() == B_OK) msg.Unflatten(&rf);
	msg.RemoveName("libraryDir");
	if (!fCustomDir.IsEmpty()) msg.AddString("libraryDir", fCustomDir.String());
	BFile wf(p.Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (wf.InitCheck() == B_OK) msg.Flatten(&wf);
}

void
LibraryWindow::_OpenSelected()
{
	int32 idx = fListView->CurrentSelection();
	if (idx < 0 || static_cast<size_t>(idx) >= fPaths.size()) return;
	BMessage msg(kMsgLibraryOpen);
	msg.AddString("path", fPaths[idx].String());
	fCancelScan = true;
	fScanThread = -1;
	Hide();
	Sync();
	fTarget.SendMessage(&msg, static_cast<BHandler*>(NULL), 0);
	Quit();
}

void
LibraryWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgLibBegin:
		{
			int32 tok = 0, total = 0;
			message->FindInt32("token", &tok);
			message->FindInt32("total", &total);
			if (tok == fScanToken && total > 0) {
				fProgressBar->Reset(Tr("Wczytywanie okładek…", "Loading covers…"));
				fProgressBar->SetMaxValue(static_cast<float>(total));
				if (fProgressBar->IsHidden()) fProgressBar->Show();
			}
			break;
		}
		case kMsgLibItem:
		{
			int32 tok = 0;
			void* ptr = NULL;
			BString pathStr;
			message->FindInt32("token", &tok);
			message->FindPointer("cover", &ptr);
			BBitmap* cover = static_cast<BBitmap*>(ptr);
			if (tok != fScanToken || message->FindString("path", &pathStr) != B_OK) {
				delete cover;
				break;
			}
			fPaths.push_back(pathStr);
			BPath p(pathStr.String());
			BNode node(pathStr.String());
			int32 ch = 0, pg = 0;
			node.ReadAttr("InkLeaf:chapter", B_INT32_TYPE, 0, &ch, sizeof(ch));
			node.ReadAttr("InkLeaf:page", B_INT32_TYPE, 0, &pg, sizeof(pg));
			BString meta;
			if (ch > 0 || pg > 0)
				meta.SetToFormat("%s %d, %s %d",
					Tr("rozdz.", "ch."), (int)(ch + 1), Tr("str.", "p."), (int)(pg + 1));
			else
				meta = Tr("Nie otwierano", "Not opened yet");
			fListView->AddItem(new LibraryBookItem(p.Leaf(), meta.String(), cover));
			fProgressBar->Update(1.0f);
			break;
		}
		case kMsgLibDone:
		{
			int32 tok = 0;
			message->FindInt32("token", &tok);
			if (tok == fScanToken && !fProgressBar->IsHidden())
				fProgressBar->Hide();
			break;
		}
		case kMsgLibRefresh: _StartScan(); break;
		case kMsgLibPickDir:
			if (fDirPanel == NULL)
				fDirPanel = new BFilePanel(B_OPEN_PANEL, new BMessenger(this),
					NULL, B_DIRECTORY_NODE, false);
			fDirPanel->Show();
			break;
		case B_REFS_RECEIVED:
		{
			entry_ref ref;
			if (message->FindRef("refs", &ref) == B_OK) {
				BPath p(&ref);
				if (p.InitCheck() == B_OK) {
					fCustomDir = p.Path();
					_SaveFolder();
					_StartScan();
				}
			}
			break;
		}
		case kMsgLibInvoke: _OpenSelected(); break;
		default: BWindow::MessageReceived(message); break;
	}
}
