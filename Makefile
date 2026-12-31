# Short commands on top of CMake. "make" builds for the computer you are on.
#
#   QT=/path/to/Qt/6.11.3/gcc_64   use a Qt that is not the system one
#   QT_IOS=/path/to/Qt/6.11.3/ios  Qt for iPhone and iPad (needed by "make ios")
#   CONFIG=Debug                   build with debug information
#   FRESH=1                        with "make run", start without any earlier data

CONFIG ?= Release
QT     ?=
QT_IOS ?=
FRESH  ?=
UNAME  := $(shell uname -s)
HOST   := $(if $(filter Darwin,$(UNAME)),mac,linux)

CONFIGURE = cmake -S . -DCMAKE_BUILD_TYPE=$(CONFIG) $(if $(QT),-DCMAKE_PREFIX_PATH="$(QT)")
IOS_BUILD = cmake --build build/ios --config $(CONFIG) --parallel --

APP_linux = build/linux/src/app/bassethound
APP_mac   = build/mac/src/app/bassethound.app/Contents/MacOS/bassethound

# "make run FRESH=1" empties this folder and keeps the projects there. It is only
# for testing, so the projects in the usual place are never touched.
FRESH_DATA = build/fresh-data

.PHONY: all linux mac ios ios-sim ios-project run test engine-test clean help

all: $(HOST)

help:
	@echo "make            build for this computer ($(HOST))"
	@echo "make run        build, then start the app"
	@echo "make run FRESH=1  the same, but without earlier data; your projects stay safe"
	@echo "make test       build, then run the tests"
	@echo "make engine-test  build and test the part that needs no Qt"
	@echo "make linux      build the Linux app"
	@echo "make mac        build the Mac app (on a Mac)"
	@echo "make ios        build for iPhone and iPad, unsigned (on a Mac)"
	@echo "make ios-sim    build for the iPhone simulator (on a Mac)"
	@echo "make clean      delete everything that was built"

linux mac:
	@test "$@" = "$(HOST)" || { echo "\"make $@\" has to run on $(if $(filter mac,$@),a Mac,Linux)."; exit 1; }
	$(CONFIGURE) -B build/$@
	cmake --build build/$@ --parallel

run: $(HOST)
ifeq ($(FRESH),1)
	rm -rf $(FRESH_DATA)
	$(APP_$(HOST)) --data $(FRESH_DATA)
else ifeq ($(FRESH),)
	$(APP_$(HOST))
else
	@echo "FRESH can only be 1, as in: make run FRESH=1"; exit 1
endif

test: $(HOST)
	ctest --test-dir build/$(HOST) --output-on-failure

# The engine is standard C++ alone, so this works without Qt.
engine-test:
	cmake -S src/engine -B build/engine -DCMAKE_BUILD_TYPE=$(CONFIG)
	cmake --build build/engine --config $(CONFIG) --parallel
	ctest --test-dir build/engine -C $(CONFIG) --output-on-failure

# Qt writes the Xcode project into build/ios, so nobody keeps it by hand.
ios-project:
	@test "$(HOST)" = mac || { echo "Building for iPhone and iPad needs a Mac with Xcode."; exit 1; }
	@test -x "$(QT_IOS)/bin/qt-cmake" || { echo "Set QT_IOS to Qt's ios folder, such as: make ios QT_IOS=~/Qt/6.11.3/ios"; exit 1; }
	"$(QT_IOS)/bin/qt-cmake" -S . -B build/ios -G Xcode $(if $(QT),-DQT_HOST_PATH="$(QT)")

ios: ios-project
	$(IOS_BUILD) -sdk iphoneos CODE_SIGNING_ALLOWED=NO

ios-sim: ios-project
	$(IOS_BUILD) -sdk iphonesimulator -arch x86_64 CODE_SIGNING_ALLOWED=NO

clean:
	rm -rf build
