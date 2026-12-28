NAME = InkLeaf
TYPE = APP
APP_MIME_SIG = application/x-vnd.InkLeaf
RDEFS = InkLeaf.rdef
LOCALES = pl

SRCS = \
	src/main.cpp \
	src/BookApp.cpp \
	src/BookWindow.cpp \
	src/BookLoader.cpp \
	src/MobiReader.cpp \
	src/HuffCdic.cpp \
	src/TextBookReader.cpp \
	src/PageView.cpp \
	src/IconWidgets.cpp \
	src/SettingsWindow.cpp \
	src/LibraryWindow.cpp \
	src/BookmarksWindow.cpp

LIBS = be tracker translation localestub zip xml2 $(STDCPPLIBS)
SYSTEM_INCLUDE_PATHS = /boot/system/develop/headers/libxml2
WARNINGS = ALL
OPTIMIZE = FULL

include $(BUILDHOME)/etc/makefile-engine

PKG_VER = 0.6
PKG_ARCH = x86_64
PKG_STAGE = objects.pkg-stage
PKG_FILE = inkleaf-$(PKG_VER)-1-$(PKG_ARCH).hpkg

package: default
	rm -rf $(PKG_STAGE) $(PKG_FILE)
	mkdir -p $(PKG_STAGE)/apps $(PKG_STAGE)/data/deskbar/menu/Applications
	cp $(TARGET) $(PKG_STAGE)/apps/InkLeaf
	mkdir -p $(PKG_STAGE)/data/locale/catalogs/x-vnd.InkLeaf
	if [ -f locales/pl.catkeys ]; then linkcatkeys -o $(PKG_STAGE)/data/locale/catalogs/x-vnd.InkLeaf/pl.catalog -l pl -s application/x-vnd.InkLeaf locales/pl.catkeys; fi
	ln -sfn ../../../../apps/InkLeaf $(PKG_STAGE)/data/deskbar/menu/Applications/InkLeaf
	printf '%s\n' \
		'name inkleaf' \
		'version $(PKG_VER)-1' \
		'architecture $(PKG_ARCH)' \
		'summary "Lightweight native EPUB and MOBI e-book reader for Haiku"' \
		'description "InkLeaf is a fast native Haiku reader supporting EPUB and MOBI formats, images, bookmarks, search and BFS attributes."' \
		'packager "InkLeaf Project <inkleaf@localhost>"' \
		'vendor "InkLeaf Project"' \
		'licenses { "MIT" }' \
		'copyrights { "2026 InkLeaf Project" }' \
		'provides {' \
		'\tinkleaf = $(PKG_VER)-1' \
		'\tapp:InkLeaf = $(PKG_VER)-1' \
		'}' \
		'requires {' \
		'\thaiku' \
		'\tlib:libzip' \
		'\tlib:libxml2' \
		'}' > $(PKG_STAGE)/.PackageInfo
	package create -C $(PKG_STAGE) $(PKG_FILE)
	rm -rf $(PKG_STAGE)
