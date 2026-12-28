#include "TextBookReader.h"
#include "AppLocale.h"

#include <Path.h>
#include <libxml/parser.h>
#include <libxml/tree.h>

#include <cctype>
#include <cstring>
#include <fstream>
#include <map>
#include <string>

namespace {

std::vector<uint8_t>
DecodeBase64(const std::string& in)
{
	static const char* kAlpha =
		"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	int tbl[256];
	std::memset(tbl, -1, sizeof(tbl));
	for (int i = 0; i < 64; ++i)
		tbl[static_cast<unsigned char>(kAlpha[i])] = i;
	std::vector<uint8_t> out;
	int val = 0, bits = -8;
	for (unsigned char c : in) {
		if (tbl[c] < 0)
			continue;
		val = (val << 6) + tbl[c];
		bits += 6;
		if (bits >= 0) {
			out.push_back(static_cast<uint8_t>((val >> bits) & 0xFF));
			bits -= 8;
		}
	}
	return out;
}

std::string
NodeText(xmlNode* n)
{
	xmlChar* s = xmlNodeGetContent(n);
	if (s == NULL)
		return "";
	std::string res(reinterpret_cast<const char*>(s));
	xmlFree(s);
	return res;
}

std::string
TrimStr(const std::string& s)
{
	size_t a = 0, b = s.size();
	while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
	while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
	return s.substr(a, b - a);
}

void
CollectFb2Section(xmlNode* node, const std::map<std::string, BookImage>& bins,
	std::string& out, std::vector<BookImage>& chImages)
{
	for (xmlNode* c = node; c != NULL; c = c->next) {
		if (c->type == XML_ELEMENT_NODE && c->name != NULL) {
			std::string tag(reinterpret_cast<const char*>(c->name));
			if (tag == "image") {
				for (xmlAttr* at = c->properties; at != NULL; at = at->next) {
					if (at->name != NULL && std::strstr((const char*)at->name, "href") != NULL) {
						std::string href = NodeText(at->children);
						if (!href.empty() && href[0] == '#') href.erase(0, 1);
						auto it = bins.find(href);
						if (it != bins.end()) {
							size_t idx = chImages.size();
							chImages.push_back(it->second);
							out += "\n\n\x01IMG:" + std::to_string(idx) + "\n\n";
						}
					}
				}
				continue;
			}
			if (tag == "emphasis") out += "\x02";
			else if (tag == "strong") out += "\x04";
			else if (tag == "title" || tag == "subtitle") out += "\x06";
			CollectFb2Section(c->children, bins, out, chImages);
			if (tag == "emphasis") out += "\x03";
			else if (tag == "strong") out += "\x05";
			else if (tag == "title" || tag == "subtitle") out += "\x07\n\n";
			else if (tag == "p" || tag == "v" || tag == "cite") out += "\n\n";
		} else if (c->type == XML_TEXT_NODE && c->content != NULL) {
			for (const char* p = (const char*)c->content; *p; ++p) {
				if (*p == '\r' || *p == '\n' || *p == '\t') {
					if (!out.empty() && out.back() != ' ' && out.back() != '\n')
						out.push_back(' ');
				} else {
					out.push_back(*p);
				}
			}
		}
	}
}

} // namespace

status_t
LoadFb2Book(const char* path, BookDocument& outDoc, BString& outError)
{
	xmlDocPtr doc = xmlReadFile(path, NULL, XML_PARSE_NOERROR | XML_PARSE_NOWARNING);
	if (doc == NULL) {
		outError = Tr("Nie udało się odczytać pliku FB2.", "Failed to parse FB2 file.");
		return B_ERROR;
	}
	std::map<std::string, BookImage> bins;
	xmlNode* root = xmlDocGetRootElement(doc);
	xmlNode* bodyNode = NULL;
	for (xmlNode* c = root ? root->children : NULL; c != NULL; c = c->next) {
		if (c->type != XML_ELEMENT_NODE || c->name == NULL) continue;
		std::string tag(reinterpret_cast<const char*>(c->name));
		if (tag == "description") {
			for (xmlNode* d = c->children; d != NULL; d = d->next) {
				if (d->type == XML_ELEMENT_NODE && std::strcmp((const char*)d->name, "title-info") == 0) {
					for (xmlNode* t = d->children; t != NULL; t = t->next) {
						if (t->type != XML_ELEMENT_NODE) continue;
						if (std::strcmp((const char*)t->name, "book-title") == 0)
							outDoc.title = TrimStr(NodeText(t)).c_str();
						else if (std::strcmp((const char*)t->name, "author") == 0 && outDoc.author.IsEmpty())
							outDoc.author = TrimStr(NodeText(t)).c_str();
					}
				}
			}
		} else if (tag == "body" && bodyNode == NULL) {
			bodyNode = c;
		} else if (tag == "binary") {
			xmlChar* id = xmlGetProp(c, reinterpret_cast<const xmlChar*>("id"));
			if (id != NULL) {
				BookImage img;
				img.bytes = DecodeBase64(NodeText(c));
				if (!img.bytes.empty())
					bins[reinterpret_cast<const char*>(id)] = img;
				xmlFree(id);
			}
		}
	}
	int num = 1;
	for (xmlNode* s = bodyNode ? bodyNode->children : NULL; s != NULL; s = s->next) {
		if (s->type != XML_ELEMENT_NODE || s->name == NULL) continue;
		if (std::strcmp((const char*)s->name, "section") != 0) continue;
		BookChapter ch;
		std::string bodyText;
		for (xmlNode* k = s->children; k != NULL; k = k->next) {
			if (k->type == XML_ELEMENT_NODE && std::strcmp((const char*)k->name, "title") == 0
				&& ch.title.IsEmpty()) {
				ch.title = TrimStr(NodeText(k)).c_str();
			}
		}
		if (ch.title.IsEmpty())
			ch.title.SetToFormat(Tr("Rozdział %d", "Chapter %d"), num++);
		CollectFb2Section(s->children, bins, bodyText, ch.images);
		ch.plainText = TrimStr(bodyText).c_str();
		if (!ch.plainText.IsEmpty())
			outDoc.chapters.push_back(ch);
	}
	xmlFreeDoc(doc);
	BPath fp(path);
	if (outDoc.title.IsEmpty()) outDoc.title = fp.Leaf();
	if (outDoc.chapters.empty()) {
		outError = Tr("Brak czytelnych sekcji w pliku FB2.", "No readable sections in FB2 file.");
		return B_ERROR;
	}
	return B_OK;
}

status_t
LoadPlainOrMarkdownBook(const char* path, BookDocument& outDoc, BString& outError)
{
	std::ifstream in(path);
	if (!in) {
		outError = Tr("Nie udało się otworzyć pliku tekstowego.", "Failed to open text file.");
		return B_ERROR;
	}
	BPath fp(path);
	outDoc.title = fp.Leaf();
	std::string line, curTitle = Tr("Tekst", "Text"), curBody;
	auto flush = [&]() {
		std::string trimmed = TrimStr(curBody);
		if (trimmed.empty()) return;
		BookChapter ch;
		ch.title = curTitle.c_str();
		ch.plainText = trimmed.c_str();
		outDoc.chapters.push_back(ch);
		curBody.clear();
	};
	while (std::getline(in, line)) {
		if (!line.empty() && line.back() == '\r') line.pop_back();
		if (!line.empty() && line[0] == '#') {
			size_t hash = 0;
			while (hash < line.size() && line[hash] == '#') ++hash;
			std::string h = TrimStr(line.substr(hash));
			if (!h.empty() && hash <= 3) {
				flush();
				curTitle = h;
				curBody += "\x06" + h + "\x07\n\n";
				continue;
			}
		}
		curBody += line + "\n";
	}
	flush();
	return outDoc.chapters.empty() ? B_ERROR : B_OK;
}
