#ifndef BOOKMARKS_WINDOW_H
#define BOOKMARKS_WINDOW_H

#include <ListView.h>
#include <Messenger.h>
#include <String.h>
#include <Window.h>
#include <vector>

#include "BookLoader.h"

const uint32 kMsgJumpBookmark = 'jbmk';

struct BookmarkEntry {
	int32 chapter = 0;
	int32 page = 0;
};

class BookmarksWindow : public BWindow {
public:
	BookmarksWindow(BMessenger target, const char* bookPath,
		const BookDocument& doc);
	virtual void MessageReceived(BMessage* message);

private:
	void _Reload();
	void _JumpSelected();
	void _DeleteSelected();

	BMessenger fTarget;
	BString fBookPath;
	const BookDocument& fDoc;
	BListView* fListView;
	std::vector<BookmarkEntry> fEntries;
};

#endif
