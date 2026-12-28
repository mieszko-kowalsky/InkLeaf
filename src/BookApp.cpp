#include "BookApp.h"
#include "BookWindow.h"

BookApp::BookApp()
	:
	BApplication("application/x-vnd.InkLeaf"),
	fWindow(new BookWindow())
{
	fWindow->Show();
}

void
BookApp::RefsReceived(BMessage* message)
{
	if (fWindow != NULL)
		fWindow->PostMessage(message);
}
