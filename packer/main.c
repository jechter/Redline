#include <string.h>
#include <stdio.h>
#include "fileio.h"
#include "gamemem.h"

FSSpec	packFolderFSS;
int folderDropped=false;

#define __TARGET_PACKER
#include "macfileio.cpp"

OSErr	MyGotRequiredParams (const AppleEvent *theAppleEvent)
{
	DescType	returnedType;
	Size	actualSize;
	OSErr	myErr;

	myErr = AEGetAttributePtr(theAppleEvent, keyMissedKeywordAttr,
					typeWildCard, &returnedType,
					nil, 0, &actualSize);

	if (myErr == errAEDescNotFound)	// you got all the required
											//parameters
		return	noErr;
	else
		if (myErr == noErr)  // you missed a required parameter
			return	errAEParamMissed;
		else	// the call to AEGetAttributePtr failed
			return	myErr;
}


pascal OSErr myODOC(const AppleEvent *theAppleEvent,AppleEvent *reply,long refCon)
{
	AEDescList	docList;
	OSErr	myErr;
	long	index, itemsInList;
	Size	actualSize;
	AEKeyword	keywd;
	DescType	returnedType;

	// get the direct parameter--a descriptor list--and put
	// it into docList
	myErr = AEGetParamDesc(theAppleEvent, keyDirectObject,
							typeAEList, &docList);
	if (myErr)
		return myErr;

	// check for missing required parameters
	myErr = MyGotRequiredParams(theAppleEvent);
	if (myErr) {
		// an error occurred:  do the necessary error handling
		myErr = AEDisposeDesc(&docList);
		return	myErr;
	}

	// count the number of descriptor records in the list
	myErr = AECountItems (&docList,&itemsInList);

	// now get each descriptor record from the list, coerce
	// the returned data to an FSSpec record, and open the
	// associated file
	for (index=1; index<=itemsInList; index++) {
		myErr = AEGetNthPtr(&docList, index, typeFSS, &keywd,
							&returnedType, (Ptr)&packFolderFSS,
							sizeof(packFolderFSS), &actualSize);
		if (myErr)
			HandleError(myErr);
		folderDropped=true;
	}

	myErr = AEDisposeDesc(&docList);

	return	noErr;
}

pascal OSErr myOAPP(const AppleEvent *theAE,AppleEvent *reply,long refCon)
{
	return noErr;
}

pascal OSErr myPDOC(const AppleEvent *theAE,AppleEvent *reply,long refCon)
{
	return noErr;
}

pascal OSErr myQUIT(const AppleEvent *theAE,AppleEvent *reply,long refCon)
{
	return noErr;
}

void InitAE()
{
	AEInstallEventHandler(kCoreEventClass,kAEOpenApplication,NewAEEventHandlerUPP(&myOAPP),0,false);
	AEInstallEventHandler(kCoreEventClass,kAEOpenDocuments,NewAEEventHandlerUPP(&myODOC),0,false);
	AEInstallEventHandler(kCoreEventClass,kAEPrintDocuments,NewAEEventHandlerUPP(&myPDOC),0,false);
	AEInstallEventHandler(kCoreEventClass,kAEQuitApplication,NewAEEventHandlerUPP(&myQUIT),0,false);
}

void ScreenExit()
{
}

void main()
{
	InitAE();

	EventRecord event;	
	
	while(WaitNextEvent(highLevelEventMask,&event,0,nil))
		HandleError(AEProcessAppleEvent(&event)); 

	if(!folderDropped)
	{
		ShowAlert("Please drag a folder onto this Application to pack it.","");
		return;
	}	
	
	DialogPtr dlg=GetNewDialog(128,nil,(WindowPtr)-1);
	ControlHandle ctl;
	GetDialogItemAsControl(dlg,1,&ctl);
	
	FileInitIO();
	
	SetControlMaximum(ctl,gFileTableSize);
	
	long int headerSize=sizeof(tPackFileHeader)+gFileTableSize*sizeof(tPackFileHeaderEntry);
	tPackFileHeader *pack=(tPackFileHeader*)MemoryAllocateBlock(headerSize);
	unsigned int offset=headerSize;
	strcpy(pack->magic,kMagicString);
	pack->numEntries=gFileTableSize;
	
	Str255 fileName;
	
	CopyPascalStringToC(packFolderFSS.name,(char *)fileName);
	sprintf((char *)fileName,"%s.redplug",fileName);
	CopyCStringToPascal((char *)fileName,fileName);
	
	short ref;
	HandleError(HCreate(0,0,fileName,'GLrc','PACK'));
	HandleError(HOpenDF(0,0,fileName,fsCurPerm,&ref));
	HandleError(SetEOF(ref,0));
	HandleError(FSWrite(ref,&headerSize,pack));

	
	for(int i=0;i<gFileTableSize;i++)
	{
		if(FileGetReference(gFileTable[i].name)==i)
		{
			EventRecord evt;
			WaitNextEvent(0,&evt,0,nil);
			SetControlValue(ctl,i);
			Draw1Control(ctl);
			
			strcpy(pack->entries[i].name,gFileTable[i].name);
			pack->entries[i].offset=offset;

			void* src=FileGetDataPtr(i);
			unsigned int size=FileGetSize(i);
			pack->entries[i].unPackedSize=size;
			void* dst=MemoryAllocateBlock(size+COMPRESS_OVERRUN);
			
			compress_identity *iden;
			xcompress(COMPRESS_ACTION_IDENTITY,0,0,0,0,(ULONG*)&iden);
			void *workBuffer=MemoryAllocateBlock(iden->memory);	
			
			long outSize;
			xcompress(COMPRESS_ACTION_COMPRESS,(UBYTE*)workBuffer,(UBYTE*)src,size,(UBYTE*)dst,(ULONG*)&outSize);
		
			offset+=outSize;
			pack->entries[i].packedSize=outSize;
			
			HandleError(FSWrite(ref,&outSize,dst));

			MemoryFreeBlock(workBuffer);
			MemoryFreeBlock(dst);
		}
	}
	HandleError(SetFPos(ref,fsFromStart,0));
	HandleError(FSWrite(ref,&headerSize,pack));
	HandleError(FSClose(ref));

}