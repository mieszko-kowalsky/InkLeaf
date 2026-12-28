#include "LibraryWindow.h"
#include "AppLocale.h"

#include <Button.h>
#include <Entry.h>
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

LibraryWindow::LibraryWindow(BMessenger target)
	:
	BWindow(BRect(180, 120, 740, 500), Tr("Biblioteka BFS", "BFS Library"),
		B_TITLED_WINDOW, B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE),
	fTarget(target),
	fListView(NULL)
{
	fListView = new BListView("libraryList");
	fListView->SetInvocationMessage(new BMessage(kMsgLibInvoke));
	BScrollView* scroll = new BScrollView("libScroll", fListView,
		B_WILL_DRAW | B_FRAME_EVENTS, false, true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 8)
		.SetInsets(10)
		.Add(scroll, 1.0f)
		.AddGroup(B_HORIZONTAL, 6)
			.Add(new BButton("refreshBtn", Tr("Odśwież", "Refresh"),
				new BMessage(kMsgLibRefresh)))
			.AddGlue()
			.Add(new BButton("openBtn", Tr("Otwórz", "Open"),
				new BMessage(kMsgLibInvoke)))
		.End();

	_ScanVolume();
}

void
LibraryWindow::_ScanVolume()
{
	while (fListView->CountItems() > 0)
		delete fListView->RemoveItem((int32)0);
	fPaths.clear();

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
	std::sort(fPaths.begin(), fPaths.end());

	for (const BString& pathStr : fPaths) {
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
	if (message->what == kMsgLibRefresh) {
		_ScanVolume();
		return;
	}
	if (message->what == kMsgLibInvoke) {
		_OpenSelected();
		return;
	}
	BWindow::MessageReceived(message);
}
