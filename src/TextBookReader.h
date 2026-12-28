#ifndef TEXT_BOOK_READER_H
#define TEXT_BOOK_READER_H

#include "BookLoader.h"

status_t LoadFb2Book(const char* path, BookDocument& outDoc, BString& outError);
status_t LoadPlainOrMarkdownBook(const char* path, BookDocument& outDoc,
	BString& outError);

#endif
