# pop-pop shareware makefile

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

debug : build/Debug/${MYPRODUCT}.app
beta : build/Beta/${MYPRODUCT}.app
release : build/Release/${MYPRODUCT}.app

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

build/Debug/${MYPRODUCT}.app : _force
	${XCODEBUILD} -project ${ROOTPATH}/${MYPROJECT} -target ${MYPRODUCT} -configuration Debug build

build/Beta/${MYPRODUCT}.app : _force
	${XCODEBUILD} -project ${ROOTPATH}/${MYPROJECT} -target ${MYPRODUCT} -configuration Beta build

build/Release/${MYPRODUCT}.app : _force
	${XCODEBUILD} -project ${ROOTPATH}/${MYPROJECT} -target ${MYPRODUCT} -configuration Release build

DMG-Debug : debug _force
	${AMBROSIA}/utilities/package-dmg.rb `${REALPATH} ${ROOTPATH}/build/Debug/${MYPRODUCT}.app` \
										 --destination `${REALPATH} ${DMGDEST}/Debug` \
										 --template	`${REALPATH} ${ROOTPATH}/product/shareware/${MYPRODUCT}.dmg` \
										 --icon-position 380,195
										 
DMG-Beta : beta _force
	${AMBROSIA}/utilities/package-dmg.rb `${REALPATH} ${ROOTPATH}/build/Beta/${MYPRODUCT}.app` \
										 --destination `${REALPATH} ${DMGDEST}/Beta` \
										 --license-agreement `${REALPATH} ${ROOTPATH}/product/shareware/EULA.rsrc` \
										 --template	`${REALPATH} ${ROOTPATH}/product/shareware/${MYPRODUCT}.dmg` \
										 --icon-position 380,195
										 	
DMG-Release : release _force
	${AMBROSIA}/utilities/package-dmg.rb `${REALPATH} ${ROOTPATH}/build/Release/${MYPRODUCT}.app` \
										 --destination `${REALPATH} ${DMGDEST}/Release` \
										 --license-agreement `${REALPATH} ${ROOTPATH}/product/shareware/EULA.rsrc` \
										 --template	`${REALPATH} ${ROOTPATH}/product/shareware/${MYPRODUCT}.dmg` \
										 --icon-position 380,195