//main.cpp

#include "initexit.h"
#include "interface.h"
#include <Carbon/Carbon.h>
//#include "ASWCarbonSparkleBridge.h"
#include "AmbrosiaTools/AmbrosiaTools.h"

static pascal OSErr openApplicationAEHandler(const AppleEvent *appleEvent, AppleEvent *reply, long refcon);
static OSStatus AppEventHandler( EventHandlerCallRef inCaller, EventRef inEvent, void* inRefcon );

static AEEventHandlerUPP gOpenAppAEHandler;
static IBNibRef        sNibRef;
static EventHandlerUPP gAppEventHandler;

int main()
{	
    OSStatus                    error;

    // Create a Nib reference, passing the name of the nib file (without the .nib extension).
    // CreateNibReference only searches into the application bundle.
    error = CreateNibReference( CFSTR("MainMenu"), &sNibRef );
    require_noerr( error, CantGetNibRef );
    
    // Once the nib reference is created, set the menu bar. "MainMenu" is the name of the menu bar
    // object. This name is set in InterfaceBuilder when the nib is created.
    error = SetMenuBarFromNib( sNibRef, CFSTR("MainMenu") );
    require_noerr( error, CantSetMenuBar );

	// do non time sensitive initialization after we get the application event loop going
	gOpenAppAEHandler = NewAEEventHandlerUPP(openApplicationAEHandler);
	error = AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, gOpenAppAEHandler, 0, false);
	if(error != noErr)
		goto CATCH;
			
	RunApplicationEventLoop();
	
CantSetMenuBar:
CantGetNibRef:
CATCH:
	return 0;
}

static pascal OSErr openApplicationAEHandler(const AppleEvent *appleEvent, AppleEvent *reply, long refcon)
{
	OSErr error;
	DescType returnedType;
	Size actualSize;
	
	DisposeAEEventHandlerUPP(gOpenAppAEHandler);

	error = AEGetAttributePtr(appleEvent, keyMissedKeywordAttr, typeWildCard, &returnedType, NULL, 0, &actualSize);
	if (error == noErr)
		error = errAEParamMissed;
	else if (error == errAEDescNotFound)
	{
		//for future incremental Sparkle
	//	ASWSparkle_ApplicationDidFinishLaunching(NULL);

		EventTypeSpec applicationEvents[] = {
												{kEventClassCommand, kEventCommandProcess},
												{kEventClassCommand, kEventCommandUpdateStatus}
											};
		gAppEventHandler = NewEventHandlerUPP(AppEventHandler);
		InstallApplicationEventHandler(gAppEventHandler, GetEventTypeCount(applicationEvents), applicationEvents, NULL, NULL);

		Init();
		InterfaceMainLoop();
		
		EventRef inEvent;
		error = CreateEvent(kCFAllocatorDefault, kEventClassCommand, kEventCommandProcess, 0, kEventAttributeUserEvent, &inEvent);		
		HICommandExtended cmd;
		cmd.commandID = kHICommandQuit;
		SetEventParameter(inEvent, kEventParamDirectObject, typeHICommand, sizeof(cmd), &cmd);
		error = PostEventToQueue ( GetMainEventQueue() , inEvent, kEventPriorityHigh);
		
		if(error != noErr)
			QuitApplicationEventLoop();
		else
			error = noErr;
	}
	
	return error;
}

static OSStatus AppEventHandler( EventHandlerCallRef inCaller, EventRef inEvent, void* inRefcon )
{
    OSStatus    result = eventNotHandledErr;
    
    switch ( GetEventClass( inEvent ) )
    {
        case kEventClassCommand:
        {
            HICommand cmd;
            verify_noerr( GetEventParameter( inEvent, kEventParamDirectObject, typeHICommand, NULL, sizeof( cmd ), NULL, &cmd ) );
            
            switch ( GetEventKind( inEvent ) )
            {
			/*	case kEventCommandUpdateStatus:
				{
					long response;
					Gestalt(gestaltSystemVersion, &response);
					if(!(response >= 0x1040))
					{
						if( cmd.attributes & kHICommandFromMenu )
						{
							if ((cmd.commandID == kASWRegistrationCarbonBridgeRegisterModal))
								DisableMenuItem( cmd.menu.menuRef, cmd.menu.menuItemIndex );
							result = noErr;
						}
					}
				}
				break;*/
				
                case kEventCommandProcess:
				switch ( cmd.commandID )
				{						
					case kHICommandQuit:
						Exit();
						QuitApplicationEventLoop();
						break;
						
					case kHICommandAbout:
					//	ASWAboutBox_ShowDialog();
						result = noErr;
						break;
					
					default:
						break;
				}
                    break;
            }
            break;
        }
            
        default:
            break;
    }
    
    return result;
}
