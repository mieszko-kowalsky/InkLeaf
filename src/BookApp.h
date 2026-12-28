#ifndef BOOK_APP_H
#define BOOK_APP_H

#include <Application.h>

class BookWindow;

class BookApp : public BApplication {
public:
	BookApp();
	virtual void RefsReceived(BMessage* message);

private:
	BookWindow* fWindow;
};

#endif
