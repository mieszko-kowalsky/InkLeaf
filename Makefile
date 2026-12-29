NAME = InkLeaf
TYPE = APP
APP_MIME_SIG = application/x-vnd.InkLeaf
RDEFS = InkLeaf.rdef
LOCALES = pl de fr it ro el es pt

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

PKG_VER = 0.9
PKG_ARCH = x86_64
PKG_STAGE = objects.pkg-stage
PKG_FILE = inkleaf-$(PKG_VER)-1-$(PKG_ARCH).hpkg

package: default
	rm -rf $(PKG_STAGE) $(PKG_FILE)
	mkdir -p $(PKG_STAGE)/apps $(PKG_STAGE)/data/deskbar/menu/Applications
	cp $(TARGET) $(PKG_STAGE)/apps/InkLeaf
	mkdir -p $(PKG_STAGE)/apps/locales
	cp locales/*.catkeys $(PKG_STAGE)/apps/locales/
	mkdir -p $(PKG_STAGE)/data/locale/catalogs/x-vnd.InkLeaf
	for lang in $(LOCALES); do if [ -f locales/$$lang.catkeys ]; then linkcatkeys -o $(PKG_STAGE)/data/locale/catalogs/x-vnd.InkLeaf/$$lang.catalog -l $$lang -s application/x-vnd.InkLeaf locales/$$lang.catkeys; fi; done
	ln -sfn ../../../../apps/InkLeaf $(PKG_STAGE)/data/deskbar/menu/Applications/InkLeaf
	printf '%s\n' \
		'name inkleaf' \
		'version $(PKG_VER)-1' \
		'architecture $(PKG_ARCH)' \
		'summary "Lightweight native EPUB and MOBI e-book reader for Haiku"' \
		'description "InkLeaf is a fast native Haiku reader supporting EPUB and MOBI formats, images, bookmarks, search and BFS attributes."' \
		'packager "InkLeaf Project <inkleaf@localhost>"' \
		'vendor "Mieszko Kowalsky"' \
		'licenses { "MIT" }' \
		'copyrights { "2026 Mieszko Kowalsky" }' \
		'provides {' \
		'inkleaf = $(PKG_VER)-1' \
		'app:InkLeaf = $(PKG_VER)-1' \
		'}' \
		'requires {' \
		'haiku' \
		'lib:libzip' \
		'lib:libxml2' \
		'}' > $(PKG_STAGE)/.PackageInfo
	package create -C $(PKG_STAGE) $(PKG_FILE)
	rm -rf $(PKG_STAGE)

test:
	g++ -std=c++17 -O2 -Isrc -I/boot/system/develop/headers/libxml2 tests/test_parsers.cpp src/BookLoader.cpp src/MobiReader.cpp src/HuffCdic.cpp src/TextBookReader.cpp -lbe -llocalestub -lzip -lxml2 -o /tmp/inkleaf_tests
	/tmp/inkleaf_tests
	rm -f /tmp/inkleaf_tests
