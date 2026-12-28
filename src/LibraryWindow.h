#ifndef LIBRARY_WINDOW_H
#define LIBRARY_WINDOW_H

#include <ListView.h>
#include <Messenger.h>
#include <String.h>
#include <Window.h>
#include <vector>

const uint32 kMsgLibraryOpen = 'lbop';

class LibraryWindow : public BWindow {
public:
	LibraryWindow(BMessenger target);
	virtual void MessageReceived(BMessage* message);

private:
	void _ScanVolume();
	void _OpenSelected();

	BMessenger fTarget;
	BListView* fListView;
	std::vector<BString> fPaths;
};

#endif
