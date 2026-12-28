#include "LibraryWindow.h"
#include "AppLocale.h"

#include <Button.h>
#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <LayoutBuilder.h>
#include <Node.h>
#include <Path.h>
#include <Query.h>
#include <ScrollView.h>
#include <TypeConstants.h>
#include <Volume.h>
#include <VolumeRoster.h>

#include <algorithm>

static const uint32 kMsgLibRefresh = 'lbrf';
static const uint32 kMsgLibInvoke = 'lbiv';
static const uint32 kMsgLibPickDir = 'lbpd';
static const uint32 kMsgLibAllVol = 'lbav';

static bool
IsBookFileName(const char* name)
{
	BString s(name);
	s.ToLower();
	return s.EndsWith(".epub") || s.EndsWith(".mobi") || s.EndsWith(".prc")
		|| s.EndsWith(".azw3") || s.EndsWith(".fb2")
		|| s.EndsWith(".txt") || s.EndsWith(".md") || s.EndsWith(".markdown");
}

LibraryWindow::LibraryWindow(BMessenger target)
	:
	BWindow(BRect(180, 120, 760, 520), Tr("Biblioteka", "Library"),
		B_TITLED_WINDOW, B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE),
	fTarget(target),
	fListView(NULL),
	fFolderLabel(NULL),
	fDirPanel(NULL)
{
	_LoadFolder();
	fFolderLabel = new BStringView("folderLabel", "");
	fListView = new BListView("libraryList");
	fListView->SetInvocationMessage(new BMessage(kMsgLibInvoke));
	BScrollView* scroll = new BScrollView("libScroll", fListView,
		B_WILL_DRAW | B_FRAME_EVENTS, false, true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 8)
		.SetInsets(10)
		.Add(fFolderLabel)
		.Add(scroll, 1.0f)
		.AddGroup(B_HORIZONTAL, 6)
			.Add(new BButton("pickDirBtn", Tr("Katalog…", "Folder…"),
				new BMessage(kMsgLibPickDir)))
			.Add(new BButton("allVolBtn", Tr("Cały dysk", "Whole volume"),
				new BMessage(kMsgLibAllVol)))
			.Add(new BButton("refreshBtn", Tr("Odśwież", "Refresh"),
				new BMessage(kMsgLibRefresh)))
			.AddGlue()
			.Add(new BButton("openBtn", Tr("Otwórz", "Open"),
				new BMessage(kMsgLibInvoke)))
		.End();

	_Scan();
}

LibraryWindow::~LibraryWindow()
{
	delete fDirPanel;
}

void
LibraryWindow::_Scan()
{
	while (fListView->CountItems() > 0)
		delete fListView->RemoveItem((int32)0);
	fPaths.clear();

	if (fCustomDir.IsEmpty()) {
		fFolderLabel->SetText(Tr("Źródło: cały wolumen BFS", "Source: whole BFS volume"));
		_ScanVolume();
	} else {
		BString info(Tr("Katalog: ", "Folder: "));
		info << fCustomDir;
		fFolderLabel->SetText(info.String());
		_ScanDirectory(fCustomDir.String(), 0);
	}
	std::sort(fPaths.begin(), fPaths.end());
	fPaths.erase(std::unique(fPaths.begin(), fPaths.end()), fPaths.end());
	for (const BString& pathStr : fPaths)
		_AppendRow(pathStr);
}

void
LibraryWindow::_ScanVolume()
{
	BVolumeRoster roster;
	BVolume vol;
	if (roster.GetBootVolume(&vol) != B_OK)
		return;
	BQuery query;
	query.SetVolume(&vol);
	query.SetPredicate(
		"(BEOS:TYPE==\"application/epub+zip\")||"
		"(BEOS:TYPE==\"application/x-mobipocket-ebook\")||"
		"(BEOS:TYPE==\"application/x-fictionbook+xml\")");
	if (query.Fetch() != B_OK)
		return;
	entry_ref ref;
	while (query.GetNextRef(&ref) == B_OK) {
		BPath p(&ref);
		if (p.InitCheck() == B_OK)
			fPaths.push_back(BString(p.Path()));
	}
}

void
LibraryWindow::_ScanDirectory(const char* dirPath, int depth)
{
	if (depth > 12)
		return;
	BDirectory dir(dirPath);
	if (dir.InitCheck() != B_OK)
		return;
	BEntry entry;
	while (dir.GetNextEntry(&entry) == B_OK) {
		BPath p;
		if (entry.GetPath(&p) != B_OK)
			continue;
		if (entry.IsDirectory())
			_ScanDirectory(p.Path(), depth + 1);
		else if (entry.IsFile() && IsBookFileName(p.Leaf()))
			fPaths.push_back(BString(p.Path()));
	}
}

void
LibraryWindow::_AppendRow(const BString& pathStr)
{
	BPath p(pathStr.String());
	BNode node(pathStr.String());
	int32 ch = 0, pg = 0;
	node.ReadAttr("InkLeaf:chapter", B_INT32_TYPE, 0, &ch, sizeof(ch));
	node.ReadAttr("InkLeaf:page", B_INT32_TYPE, 0, &pg, sizeof(pg));
	BString row(p.Leaf());
	if (ch > 0 || pg > 0) {
		BString badge;
		badge.SetToFormat("  [%s %d, %s %d]",
			Tr("rozdz.", "ch."), (int)(ch + 1),
			Tr("str.", "p."), (int)(pg + 1));
		row << badge;
	}
	fListView->AddItem(new BStringItem(row.String()));
}

void
LibraryWindow::_LoadFolder()
{
	BPath p;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &p) != B_OK)
		return;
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
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &p) != B_OK)
		return;
	p.Append("InkLeaf_settings");
	BMessage msg;
	BFile rf(p.Path(), B_READ_ONLY);
	if (rf.InitCheck() == B_OK)
		msg.Unflatten(&rf);
	msg.RemoveName("libraryDir");
	if (!fCustomDir.IsEmpty())
		msg.AddString("libraryDir", fCustomDir.String());
	BFile wf(p.Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	if (wf.InitCheck() == B_OK)
		msg.Flatten(&wf);
}

void
LibraryWindow::_OpenSelected()
{
	int32 idx = fListView->CurrentSelection();
	if (idx < 0 || static_cast<size_t>(idx) >= fPaths.size())
		return;
	BMessage msg(kMsgLibraryOpen);
	msg.AddString("path", fPaths[idx].String());
	fTarget.SendMessage(&msg);
}

void
LibraryWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgLibRefresh:
			_Scan();
			break;
		case kMsgLibAllVol:
			fCustomDir = "";
			_SaveFolder();
			_Scan();
			break;
		case kMsgLibPickDir:
			if (fDirPanel == NULL) {
				fDirPanel = new BFilePanel(B_OPEN_PANEL, new BMessenger(this),
					NULL, B_DIRECTORY_NODE, false);
			}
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
					_Scan();
				}
			}
			break;
		}
		case kMsgLibInvoke:
			_OpenSelected();
			break;
		default:
			BWindow::MessageReceived(message);
			break;
	}
}
