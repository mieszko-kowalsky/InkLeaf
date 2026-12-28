#include "BookmarksWindow.h"
#include "AppLocale.h"

#include <Button.h>
#include <LayoutBuilder.h>
#include <Node.h>
#include <ScrollView.h>
#include <cstdio>
#include <cstring>

static const uint32 kMsgBmkJump = 'bmjp';
static const uint32 kMsgBmkDel = 'bmdl';

BookmarksWindow::BookmarksWindow(BMessenger target, const char* bookPath,
	const BookDocument& doc)
	:
	BWindow(BRect(220, 140, 680, 460), Tr("Zakładki", "Bookmarks"),
		B_TITLED_WINDOW, B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE),
	fTarget(target), fBookPath(bookPath), fDoc(doc), fListView(NULL)
{
	fListView = new BListView("bookmarksList");
	fListView->SetInvocationMessage(new BMessage(kMsgBmkJump));
	BScrollView* scroll = new BScrollView("bmkScroll", fListView,
		B_WILL_DRAW | B_FRAME_EVENTS, false, true);
	BLayoutBuilder::Group<>(this, B_VERTICAL, 8)
		.SetInsets(10)
		.Add(scroll, 1.0f)
		.AddGroup(B_HORIZONTAL, 6)
			.Add(new BButton("delBtn", Tr("Usuń", "Delete"),
				new BMessage(kMsgBmkDel)))
			.AddGlue()
			.Add(new BButton("goBtn", Tr("Przejdź", "Go to"),
				new BMessage(kMsgBmkJump)))
		.End();
	_Reload();
}

void
BookmarksWindow::_Reload()
{
	while (fListView->CountItems() > 0)
		delete fListView->RemoveItem((int32)0);
	fEntries.clear();
	BNode node(fBookPath.String());
	BString raw;
	if (node.InitCheck() != B_OK
		|| node.ReadAttrString("InkLeaf:bookmarks", &raw) != B_OK)
		return;
	int32 pos = 0;
	while (pos < raw.Length()) {
		int32 comma = raw.FindFirst(',', pos);
		int32 ln = (comma == B_ERROR ? raw.Length() : comma) - pos;
		BString tok;
		raw.CopyInto(tok, pos, ln);
		pos = (comma == B_ERROR) ? raw.Length() : comma + 1;
		int ch = 0, pg = 0;
		if (std::sscanf(tok.String(), "%d:%d", &ch, &pg) != 2)
			continue;
		if (ch < 0 || static_cast<size_t>(ch) >= fDoc.chapters.size())
			continue;
		fEntries.push_back({ch, pg});
		BString snip, notes, prefix;
		prefix.SetToFormat("%d:%d=", ch, pg);
		char nbuf[8192];
		std::memset(nbuf, 0, sizeof(nbuf));
		ssize_t nn = node.ReadAttr("InkLeaf:bookmark_notes", B_STRING_TYPE, 0, nbuf, sizeof(nbuf) - 1);
		if (nn > 0) notes.SetTo(nbuf, static_cast<int32>(nn));
		int32 hit = notes.FindFirst(prefix);
		if (hit != B_ERROR) {
			int32 vs = hit + prefix.Length();
			int32 ve = notes.FindFirst('\n', vs);
			notes.CopyInto(snip, vs, (ve == B_ERROR ? notes.Length() : ve) - vs);
		} else {
			const BString& txt = fDoc.chapters[ch].plainText;
			int32 est = static_cast<int32>((int64)txt.Length() * pg / 17);
			for (int32 i = est; i < txt.Length() && snip.CountChars() < 42; ++i) {
				unsigned char c = static_cast<unsigned char>(txt[i]);
				if (c == '\n') snip.Append(' ', 1);
				else if (c >= 0x20) snip.Append(txt[i], 1);
			}
		}
		BString row;
		row.SetToFormat("%s (%s %d) — %s…", fDoc.chapters[ch].title.String(),
			Tr("str.", "p."), pg + 1, snip.Trim().String());
		fListView->AddItem(new BStringItem(row.String()));
	}
}

void
BookmarksWindow::_JumpSelected()
{
	int32 idx = fListView->CurrentSelection();
	if (idx < 0 || static_cast<size_t>(idx) >= fEntries.size())
		return;
	BMessage msg(kMsgJumpBookmark);
	msg.AddInt32("chapter", fEntries[idx].chapter);
	msg.AddInt32("page", fEntries[idx].page);
	fTarget.SendMessage(&msg);
}

void
BookmarksWindow::_DeleteSelected()
{
	int32 idx = fListView->CurrentSelection();
	if (idx < 0 || static_cast<size_t>(idx) >= fEntries.size())
		return;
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
		node.WriteAttrString("InkLeaf:bookmarks", &updated);
	_Reload();
}

void
BookmarksWindow::MessageReceived(BMessage* message)
{
	if (message->what == kMsgBmkJump) { _JumpSelected(); return; }
	if (message->what == kMsgBmkDel) { _DeleteSelected(); return; }
	BWindow::MessageReceived(message);
}
