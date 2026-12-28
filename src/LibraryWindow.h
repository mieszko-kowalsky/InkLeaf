#ifndef LIBRARY_WINDOW_H
#define LIBRARY_WINDOW_H

#include <FilePanel.h>
#include <ListView.h>
#include <Messenger.h>
#include <String.h>
#include <StringView.h>
#include <Window.h>
#include <vector>

const uint32 kMsgLibraryOpen = 'lbop';

class LibraryWindow : public BWindow {
public:
	LibraryWindow(BMessenger target);
	virtual ~LibraryWindow();
	virtual void MessageReceived(BMessage* message);

private:
	void _Scan();
	void _ScanVolume();
	void _ScanDirectory(const char* dirPath, int depth);
	void _AppendRow(const BString& pathStr);
	void _LoadFolder();
	void _SaveFolder();
	void _OpenSelected();

	BMessenger fTarget;
	BListView* fListView;
	BStringView* fFolderLabel;
	BFilePanel* fDirPanel;
	BString fCustomDir;
	std::vector<BString> fPaths;
};

#endif
