# pop-pop retail makefile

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

debug : build/retail/Debug/${MYPRODUCT}.app
beta : build/retail/Beta/${MYPRODUCT}.app
release : build/retail/Release/${MYPRODUCT}.app

dist: DMG-Debug DMG-Beta DMG-Release

clean : 
	${XCODEBUILD} -project ${MYPROJECT} -target ${MYPRODUCT}-Retail -configuration Debug clean
	${XCODEBUILD} -project ${MYPROJECT} -target ${MYPRODUCT}-Retail -configuration Release clean
	${XCODEBUILD} -project ${MYPROJECT} -target ${MYPRODUCT}-Retail -configuration Beta clean
	
tidy : clean
	rm -fr build
	rm -fr /Library/Caches/com.apple.Xcode.*/SharedPrecompiledHeaders/pop-pop_Prefix*


### Private make targets

_force :

build/retail/Debug/${MYPRODUCT}.app : _force
	${XCODEBUILD} -project ${ROOTPATH}/${MYPROJECT} -target ${MYPRODUCT}-Retail -configuration Debug build

build/retail/Beta/${MYPRODUCT}.app : _force
	${XCODEBUILD} -project ${ROOTPATH}/${MYPROJECT} -target ${MYPRODUCT}-Retail -configuration Beta build

build/retail/Release/${MYPRODUCT}.app : _force
	${XCODEBUILD} -project ${ROOTPATH}/${MYPROJECT} -target ${MYPRODUCT}-Retail -configuration Release build

DMG-Debug : debug _force
	${AMBROSIA}/utilities/package-dmg.rb `${REALPATH} ${ROOTPATH}/build/retail/Debug/${MYPRODUCT}.app` \
										 --destination `${REALPATH} ${DMGDEST}/retail/Debug` \
										 --template	`${REALPATH} ${ROOTPATH}/product/retail/${MYPRODUCT}.dmg` \
										 --icon-position 380,195
										 
DMG-Beta : beta _force
	${AMBROSIA}/utilities/package-dmg.rb `${REALPATH} ${ROOTPATH}/build/retail/Beta/${MYPRODUCT}.app` \
										 --destination `${REALPATH} ${DMGDEST}/retail/Beta` \
										 --license-agreement `${REALPATH} ${ROOTPATH}/product/retail/EULA.rsrc` \
										 --template	`${REALPATH} ${ROOTPATH}/product/retail/${MYPRODUCT}.dmg` \
										 --icon-position 380,195
										 	
DMG-Release : release _force
	${AMBROSIA}/utilities/package-dmg.rb `${REALPATH} ${ROOTPATH}/build/retail/Release/${MYPRODUCT}.app` \
										 --destination `${REALPATH} ${DMGDEST}/retail/Release` \
										 --license-agreement `${REALPATH} ${ROOTPATH}/product/retail/EULA.rsrc` \
										 --template	`${REALPATH} ${ROOTPATH}/product/retail/${MYPRODUCT}.dmg` \
										 --icon-position 380,195