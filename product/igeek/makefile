# pop-pop igeek makefile

AMBROSIA ?= ../../../../..
include ${AMBROSIA}/cross/make.stuff
XCODEBUILD ?= /Xcode2.5/usr/bin/xcodebuild

### Shortcuts

MYPRODUCT = Redline
MYPROJECT = game.xcodeproj
MYVERSION = 1.0.5
ROOTPATH = ../..
DMGDEST ?= ${ROOTPATH}/build

### Public make targets

default : apps

all : apps

apps : debug beta release

debug : build/igeek/Debug/${MYPRODUCT}.app
beta : build/igeek/Beta/${MYPRODUCT}.app
release : build/igeek/Release/${MYPRODUCT}.app

dist: DMG-Debug DMG-Beta DMG-Release

clean : 
	${XCODEBUILD} -project ${MYPROJECT} -target ${MYPRODUCT} -configuration Debug clean
	${XCODEBUILD} -project ${MYPROJECT} -target ${MYPRODUCT} -configuration Release clean
	${XCODEBUILD} -project ${MYPROJECT} -target ${MYPRODUCT} -configuration Beta clean
	
tidy : clean
	rm -fr build
	rm -fr /Library/Caches/com.apple.Xcode.*/SharedPrecompiledHeaders/pop-pop_Prefix*


### Private make targets

_force :

build/igeek/Debug/${MYPRODUCT}.app : _force
	${XCODEBUILD} -project ${ROOTPATH}/${MYPROJECT} -target ${MYPRODUCT}-iGeek -configuration Debug build

build/igeek/Beta/${MYPRODUCT}.app : _force
	${XCODEBUILD} -project ${ROOTPATH}/${MYPROJECT} -target ${MYPRODUCT}-iGeek -configuration Beta build

build/igeek/Release/${MYPRODUCT}.app : _force
	${XCODEBUILD} -project ${ROOTPATH}/${MYPROJECT} -target ${MYPRODUCT}-iGeek -configuration Release build

DMG-Debug : debug _force
	${AMBROSIA}/utilities/package-dmg.rb `${REALPATH} ${ROOTPATH}/build/igeek/Debug/${MYPRODUCT}.app` \
										 --destination `${REALPATH} ${DMGDEST}/igeek/Debug` \
										 --template	`${REALPATH} ${MYPRODUCT}.dmg` \
										 --icon-position 380,195
										 
DMG-Beta : beta _force
	${AMBROSIA}/utilities/package-dmg.rb `${REALPATH} ${ROOTPATH}/build/igeek/Beta/${MYPRODUCT}.app` \
										 --destination `${REALPATH} ${DMGDEST}/igeek/Beta` \
										 --license-agreement `${REALPATH} EULA.rsrc` \
										 --template	`${REALPATH} ${MYPRODUCT}.dmg` \
										 --icon-position 380,195
										 	
DMG-Release : release _force
	${AMBROSIA}/utilities/package-dmg.rb `${REALPATH} ${ROOTPATH}/build/igeek/Release/${MYPRODUCT}.app` \
										 --destination `${REALPATH} ${DMGDEST}/igeek/Release` \
										 --license-agreement `${REALPATH} EULA.rsrc` \
										 --template	`${REALPATH} ${MYPRODUCT}.dmg` \
										 --icon-position 380,195