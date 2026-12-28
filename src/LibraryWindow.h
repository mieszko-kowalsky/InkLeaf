#ifndef LIBRARY_WINDOW_H
#define LIBRARY_WINDOW_H

#include <Bitmap.h>
#include <FilePanel.h>
#include <ListView.h>
#include <Messenger.h>
#include <OS.h>
#include <StatusBar.h>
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
	static int32 _ScanThreadEntry(void* data);
	void _StartScan();
	void _StopScan();
	void _CollectFiles(const char* dirPath, int depth,
		std::vector<BString>& outPaths);
	void _LoadFolder();
	void _SaveFolder();
	void _OpenSelected();

	BMessenger fTarget;
	BListView* fListView;
	BStringView* fFolderLabel;
	BStatusBar* fProgressBar;
	BFilePanel* fDirPanel;
	BString fCustomDir;
	std::vector<BString> fPaths;
	thread_id fScanThread;
	volatile bool fCancelScan;
	int32 fScanToken;
};

#endif
