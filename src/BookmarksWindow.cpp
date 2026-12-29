#include "BookmarksWindow.h"
#include "AppLocale.h"

#include <Button.h>
#include <Directory.h>
#include <Entry.h>
#include <LayoutBuilder.h>
#include <Node.h>
#include <Path.h>
#include <ScrollView.h>
#include <TypeConstants.h>

#include <cstdio>
#include <cstring>
#include <fstream>

static const uint32 kMsgBmkJump = 'bmjp';
static const uint32 kMsgBmkDel = 'bmdl';
static const uint32 kMsgBmkExp = 'bmex';
static const uint32 kMsgBmkSel = 'bmsl';
static const uint32 kMsgBmkSave = 'bmsv';

BookmarksWindow::BookmarksWindow(BMessenger target, const char* bookPath,
	const BookDocument& doc)
	: BWindow(BRect(220, 140, 720, 490), Tr("Zakładki", "Bookmarks"),
		B_TITLED_WINDOW, B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE),
	fTarget(target), fBookPath(bookPath), fDoc(doc),
	fListView(NULL), fNoteInput(NULL), fSavePanel(NULL)
{
	fListView = new BListView("bookmarksList");
	fListView->SetSelectionMessage(new BMessage(kMsgBmkSel));
	fListView->SetInvocationMessage(new BMessage(kMsgBmkJump));
	fNoteInput = new BTextView("noteInput");
	fNoteInput->SetWordWrap(true);
	BScrollView* noteScroll = new BScrollView("noteScroll", fNoteInput,
		B_WILL_DRAW | B_FRAME_EVENTS, false, true);
	noteScroll->SetExplicitMinSize(BSize(200.0f, 84.0f));
	BScrollView* scroll = new BScrollView("bmkScroll", fListView,
		B_WILL_DRAW | B_FRAME_EVENTS, false, true);
	BLayoutBuilder::Group<>(this, B_VERTICAL, 8)
		.SetInsets(10)
		.Add(scroll, 1.0f)
		.Add(noteScroll, 0.35f)
		.AddGroup(B_HORIZONTAL, 6)
			.AddGlue()
			.Add(new BButton("saveNoteBtn", Tr("Zapisz", "Save"),
				new BMessage(kMsgBmkSave)))
		.End()
		.AddGroup(B_HORIZONTAL, 6)
			.Add(new BButton("delBtn", Tr("Usuń", "Delete"),
				new BMessage(kMsgBmkDel)))
			.Add(new BButton("expBtn", Tr("Eksportuj .md…", "Export .md…"),
				new BMessage(kMsgBmkExp)))
			.AddGlue()
			.Add(new BButton("goBtn", Tr("Przejdź", "Go to"),
				new BMessage(kMsgBmkJump)))
		.End();
	_Reload();
	if (fListView->CountItems() > 0) fListView->Select(0);
}

BookmarksWindow::~BookmarksWindow() { delete fSavePanel; }

void
BookmarksWindow::_Reload()
{
	while (fListView->CountItems() > 0)
		delete fListView->RemoveItem((int32)0);
	fEntries.clear();
	BNode node(fBookPath.String());
	if (node.InitCheck() != B_OK) return;
	char rawBuf[4096];
	std::memset(rawBuf, 0, sizeof(rawBuf));
	ssize_t rn = node.ReadAttr("InkLeaf:bookmarks", B_STRING_TYPE, 0, rawBuf, sizeof(rawBuf) - 1);
	if (rn <= 0) return;
	BString raw(rawBuf, static_cast<int32>(rn));
	char noteBuf[8192];
	std::memset(noteBuf, 0, sizeof(noteBuf));
	ssize_t nn = node.ReadAttr("InkLeaf:bookmark_notes", B_STRING_TYPE, 0, noteBuf, sizeof(noteBuf) - 1);
	BString notes = nn > 0 ? BString(noteBuf, static_cast<int32>(nn)) : BString();
	int32 pos = 0;
	while (pos < raw.Length()) {
		int32 comma = raw.FindFirst(',', pos);
		BString tok;
		raw.CopyInto(tok, pos, (comma == B_ERROR ? raw.Length() : comma) - pos);
		pos = (comma == B_ERROR) ? raw.Length() : comma + 1;
		int ch = 0, pg = 0;
		if (std::sscanf(tok.String(), "%d:%d", &ch, &pg) != 2) continue;
		if (ch < 0 || static_cast<size_t>(ch) >= fDoc.chapters.size()) continue;
		BString snip, prefix;
		prefix.SetToFormat("%d:%d=", ch, pg);
		int32 hit = notes.FindFirst(prefix);
		if (hit != B_ERROR) {
			int32 vs = hit + prefix.Length();
			int32 ve = notes.FindFirst('\n', vs);
			notes.CopyInto(snip, vs, (ve == B_ERROR ? notes.Length() : ve) - vs);
		}
		fEntries.push_back({ch, pg, snip});
		BString row;
		row.SetToFormat("%s (%s %d) — %s", fDoc.chapters[ch].title.String(),
			Tr("str.", "p."), pg + 1, snip.String());
		fListView->AddItem(new BStringItem(row.String()));
	}
}

void
BookmarksWindow::_SaveNote()
{
	int32 idx = fListView->CurrentSelection();
	if (idx < 0 || static_cast<size_t>(idx) >= fEntries.size()) return;
	BString text(fNoteInput->Text());
	text.ReplaceAll("\n", " ");
	fEntries[idx].snippet = text;
	BString out;
	for (size_t i = 0; i < fEntries.size(); ++i) {
		if (i > 0) out << "\n";
		BString line;
		line.SetToFormat("%d:%d=%s", (int)fEntries[i].chapter,
			(int)fEntries[i].page, fEntries[i].snippet.String());
		out << line;
	}
	BNode node(fBookPath.String());
	if (node.InitCheck() == B_OK)
		node.WriteAttr("InkLeaf:bookmark_notes", B_STRING_TYPE, 0,
			out.String(), static_cast<size_t>(out.Length() + 1));
	_Reload();
	fListView->Select(idx);
}

void
BookmarksWindow::_JumpSelected()
{
	int32 idx = fListView->CurrentSelection();
	if (idx < 0 || static_cast<size_t>(idx) >= fEntries.size()) return;
	BMessage msg(kMsgJumpBookmark);
	msg.AddInt32("chapter", fEntries[idx].chapter);
	msg.AddInt32("page", fEntries[idx].page);
	fTarget.SendMessage(&msg);
}

void
BookmarksWindow::_DeleteSelected()
{
	int32 idx = fListView->CurrentSelection();
	if (idx < 0 || static_cast<size_t>(idx) >= fEntries.size()) return;
	fEntries.erase(fEntries.begin() + idx);
	BString updated;
	for (size_t i = 0; i < fEntries.size(); ++i) {
		if (i > 0) updated << ",";
		BString pair;
		pair.SetToFormat("%d:%d", (int)fEntries[i].chapter, (int)fEntries[i].page);
		updated << pair;
	}
	BNode node(fBookPath.String());
	if (node.InitCheck() == B_OK)
		node.WriteAttr("InkLeaf:bookmarks", B_STRING_TYPE, 0,
			updated.String(), static_cast<size_t>(updated.Length() + 1));
	_Reload();
}

void
BookmarksWindow::_ExportMarkdown(const char* outPath)
{
	std::ofstream out(outPath);
	if (!out) return;
	out << "# " << fDoc.title.String() << "\n\n";
	if (!fDoc.author.IsEmpty()) out << "*" << fDoc.author.String() << "*\n\n";
	for (const BookmarkEntry& e : fEntries) {
		out << "- **" << fDoc.chapters[e.chapter].title.String()
			<< "** (" << Tr("str.", "p.") << " " << (e.page + 1) << ")";
		if (!e.snippet.IsEmpty()) out << ": > " << e.snippet.String();
		out << "\n";
	}
}

void
BookmarksWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgBmkSel:
		{
			int32 idx = fListView->CurrentSelection();
			fNoteInput->SetText(idx >= 0 && static_cast<size_t>(idx) < fEntries.size()
				? fEntries[idx].snippet.String() : "");
			break;
		}
		case kMsgBmkSave: _SaveNote(); break;
		case kMsgBmkJump: _JumpSelected(); break;
		case kMsgBmkDel: _DeleteSelected(); break;
		case kMsgBmkExp:
			if (fSavePanel == NULL) {
				fSavePanel = new BFilePanel(B_SAVE_PANEL, new BMessenger(this));
				BPath bp(fBookPath.String());
				BString name(bp.Leaf());
				name << "_bookmarks.md";
				fSavePanel->SetSaveText(name.String());
			}
			fSavePanel->Show();
			break;
		case B_SAVE_REQUESTED:
		{
			entry_ref dirRef;
			BString fileName;
			if (message->FindRef("directory", &dirRef) == B_OK
				&& message->FindString("name", &fileName) == B_OK) {
				BDirectory dir(&dirRef);
				BPath p(&dir, fileName.String());
				if (p.InitCheck() == B_OK) _ExportMarkdown(p.Path());
			}
			break;
		}
		default: BWindow::MessageReceived(message); break;
	}
}
