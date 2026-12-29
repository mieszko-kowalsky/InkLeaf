#ifndef PAGE_VIEW_H
#define PAGE_VIEW_H

#include <Bitmap.h>
#include <Font.h>
#include "BookLoader.h"
#include <String.h>
#include <View.h>
#include <vector>

enum class PaperTheme {
	kCream,
	kSepia,
	kNight
};

class PageView : public BView {
public:
	PageView(const char* name);
	virtual ~PageView();

	virtual void AttachedToWindow();
	virtual void FrameResized(float newWidth, float newHeight);
	virtual void Draw(BRect updateRect);
	virtual void KeyDown(const char* bytes, int32 numBytes);
	virtual void MouseDown(BPoint where);
	virtual void MouseMoved(BPoint where, uint32 transit, const BMessage* drag);
	virtual void MouseUp(BPoint where);
	BString SelectedText() const;
	void CopySelection() const;
	virtual void MessageReceived(BMessage* message);

	void SetChapterText(const char* bookTitle, const char* chapterTitle,
		const char* text, int32 initialPage = 0,
		const std::vector<BookImage>* images = NULL);

	bool NextPage();
	bool PreviousPage();
	void SetSpreadEnabled(bool enabled);
	bool SpreadEnabled() const { return fSpreadEnabled; }
	void AdjustFontSize(float delta);
	void CycleTheme();
	void SetFontSize(float size);
	void SetTheme(PaperTheme theme);
	void CycleFontFamily();
	void CycleLineSpacing();
	void CycleMargins();
	void SetTypography(int32 familyIdx, float extraLeading, float marginX);
	int32 FontFamilyIndex() const { return fFontFamilyIdx; }
	float ExtraLeading() const { return fExtraLeading; }
	float MarginX() const { return fMarginX; }
	int32 FindTextOnPage(const char* needle, int32 startPage = 0) const;
	int32 NextSearchPage() const { return fCurrentPage + (_UseTwoPages() ? 2 : 1); }
	void GoToPage(int32 page);
	BString PageSnippet(int32 page, int32 maxChars = 46) const;
	void SetHighlight(const char* needle);
	void SetShowExitCorner(bool show);
	void SetFocusLocked(bool locked);
	void SetBookmarked(bool leftPage, bool rightPage = false);
	float FontSize() const { return fFontSize; }
	PaperTheme Theme() const { return fTheme; }

	int32 CurrentPage() const { return fCurrentPage; }
	int32 PageCount() const { return fTotalPages; }

private:
	bool _UseTwoPages() const;
	void _ComputeSheets(BRect& leftSheet, BRect& rightSheet) const;
	BRect _TextRect(const BRect& sheet) const;
	void _DrawSheet(const BRect& sheet, int32 pageIndex, bool isLeft,
		bool isSpread);
	void _Paginate();
	void _SyncFonts();
	void _SyncAnchorFromPage();
	void _NotifyPageChanged();

	BString fBookTitle;
	BString fChapterTitle;
	BString fText;
	BString fHighlightTerm;
	BFont fBodyFont;
	BFont fItalicFont;
	BFont fBoldFont;
	BFont fHeadingFont;
	BFont fMetaFont;
	float fFontSize;
	int32 fFontFamilyIdx;
	float fExtraLeading;
	float fMarginX;
	bool fSpreadEnabled;
	bool fShowExitCorner;
	bool fFocusLocked;
	bool fBookmarkedLeft;
	bool fBookmarkedRight;
	PaperTheme fTheme;
	std::vector<BString> fLines;
	std::vector<int32> fLinePage;
	std::vector<int32> fLineOffset;
	std::vector<bool> fLineEndPara;
	std::vector<BBitmap*> fBitmaps;
	int32 fTotalPages;
	int32 fCurrentPage;
	int32 fAnchorOffset;
	int32 _LineIndexAt(BPoint where) const;
	bool fDraggingSel;
	int32 fSelStartLine;
	int32 fSelEndLine;
	float fLastWidth;
	float fLastHeight;
};

#endif
