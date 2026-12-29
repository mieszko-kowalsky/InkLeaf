#ifndef BOOKMARKS_WINDOW_H
#define BOOKMARKS_WINDOW_H

#include <FilePanel.h>
#include <ListView.h>
#include <Messenger.h>
#include <String.h>
#include <TextControl.h>
#include <Window.h>
#include <vector>

#include "BookLoader.h"

const uint32 kMsgJumpBookmark = 'jbmk';

struct BookmarkEntry {
	int32 chapter = 0;
	int32 page = 0;
	BString snippet;
};

class BookmarksWindow : public BWindow {
public:
	BookmarksWindow(BMessenger target, const char* bookPath,
		const BookDocument& doc);
	virtual ~BookmarksWindow();
	virtual void MessageReceived(BMessage* message);

private:
	void _Reload();
	void _SaveNote();
	void _JumpSelected();
	void _DeleteSelected();
	void _ExportMarkdown(const char* outPath);

	BMessenger fTarget;
	BString fBookPath;
	const BookDocument& fDoc;
	BListView* fListView;
	BTextControl* fNoteInput;
	BFilePanel* fSavePanel;
	std::vector<BookmarkEntry> fEntries;
};

#endif
