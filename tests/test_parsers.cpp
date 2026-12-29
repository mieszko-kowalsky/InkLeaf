#include "../src/BookLoader.h"

#include <cassert>
#include <cstdio>
#include <fstream>
#include <string>

int
main()
{
	const char* mdPath = "/tmp/inkleaf_reg_test.md";
	{
		std::ofstream out(mdPath);
		out << "# Rozdział jeden\n\nZażółć gęślą jaźń.\n\n"
		    << "## Rozdział dwa\n\nDrugi akapit testowy.\n";
	}
	BookDocument mdDoc;
	BString err;
	assert(BookLoader::Load(mdPath, mdDoc, err) == B_OK);
	assert(mdDoc.chapters.size() == 2);
	assert(mdDoc.chapters[0].title == "Rozdział jeden");
	assert(mdDoc.chapters[1].title == "Rozdział dwa");
	assert(mdDoc.chapters[0].plainText.FindFirst("Zażółć") != B_ERROR);
	std::remove(mdPath);

	const char* fb2Path = "/tmp/inkleaf_reg_test.fb2";
	{
		std::ofstream out(fb2Path);
		out << "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
		    << "<FictionBook><description><title-info>"
		    << "<book-title>Test FB2</book-title>"
		    << "</title-info></description><body>"
		    << "<section><title><p>Sekcja A</p></title>"
		    << "<p>Treść <emphasis>kursywa</emphasis></p></section>"
		    << "</body></FictionBook>";
	}
	BookDocument fb2Doc;
	assert(BookLoader::Load(fb2Path, fb2Doc, err) == B_OK);
	assert(fb2Doc.title == "Test FB2");
	assert(fb2Doc.chapters.size() == 1);
	assert(fb2Doc.chapters[0].plainText.FindFirst("kursywa") != B_ERROR);
	std::remove(fb2Path);

	std::printf("OK: testy regresyjne parserów (Markdown + FB2) zaliczone!\n");
	return 0;
}
