//tracks.cpp
//draw tire tracks on the road

#ifndef REDLINE_PORTABLE
#include <OpenGL/gl.h>
#else
#include "effects_runtime.h"
#include <algorithm>
#include <cmath>
#include <climits>
static bool tracksEnabled=true;
#endif
#include "textures.h"
#include "fileio.h"
#include "vectors.h"
#include "renderframe.h"
#include "gamemem.h"
#include "network.h"
#include "tracks.h"
#include "log.h"
#include "error.h"
#include "gameinitexit.h"
#include "environment.h"

#define kMaxTrack 512		//size of track segment buffer
#define kTrackShiftSize 256 //how many track segmnents to delete when buffer is full

#define kTrackHeight 0.02	//how far tracks are drawn above ground (to avoid z-buffer problems)
#define kMaxIntensity 0.8
#define kTrackTexScale 0.18

#ifdef REDLINE_PORTABLE
using tTrackSegment=EffectTrack;
#else
typedef struct{
	tVector3 pos1l,pos1r,pos2l,pos2r,normal;
	int texture;
	float l1,l2;
	float intensity1,intensity2;
} tTrackSegment;
#endif

tTrackSegment gTrack[kMaxTrack];//track segment buffer
int gNumTracks=0;
#ifdef REDLINE_PORTABLE
std::int64_t gTrackIndexShift=0;
#else
int gTrackIndexShift=0;
#endif

//Add a new segment of tire tracks, going from pos1 to pos2
//attach specifies a track segment which links to this one
int TracksAdd(tVector3 pos1,tVector3 pos2,tVector3 normal,float width,int texture,float intensity,int attach)
{
#ifdef REDLINE_PORTABLE
    auto finite=[](tVector3 p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);};
    if(gTrackIndexShift>INT_MAX-kMaxTrack||!tracksEnabled||!finite(pos1)||!finite(pos2)||!finite(normal)||!std::isfinite(width)||width<=0||width>5||!std::isfinite(intensity)||intensity<=0||texture<0||sqr(pos2-pos1)<1e-10f||sqr((pos1-pos2)%normal)<1e-10f)return 0;
    if(!std::isfinite(sqr(pos2-pos1))||!std::isfinite(sqr((pos1-pos2)%normal)))return 0;
    intensity=std::min(intensity,1.f);
#endif

	//is there any space left in the track segment buffer?
	if(gNumTracks>=kMaxTrack)
	{
		//if not, delete kTrackShiftSize elements, by shifting the track segment buffer
		gTrackIndexShift+=kTrackShiftSize;
		gNumTracks-=kTrackShiftSize;
		MemoryMove(gTrack,gTrack+kTrackShiftSize,(kMaxTrack-kTrackShiftSize)*sizeof(tTrackSegment));
	}
	
	float adjustedIntensity=intensity*kMaxIntensity;
	pos1.y+=kTrackHeight;//to avoid Z-Buffer Problems
	pos2.y+=kTrackHeight;
	
	tVector3 crossNormal=!((pos1-pos2)%normal);
	
	gTrack[gNumTracks].pos1l=pos1+crossNormal*width*0.5;
	gTrack[gNumTracks].pos1r=pos1-crossNormal*width*0.5;
	gTrack[gNumTracks].pos2l=pos2+crossNormal*width*0.5;
	gTrack[gNumTracks].pos2r=pos2-crossNormal*width*0.5;

	gTrack[gNumTracks].normal=normal;

	gTrack[gNumTracks].texture=texture;

	gTrack[gNumTracks].intensity1=adjustedIntensity;
	gTrack[gNumTracks].intensity2=adjustedIntensity;
	gTrack[gNumTracks].l1=0;
	gTrack[gNumTracks].l2=~(pos2-pos1);
	
	
#ifdef REDLINE_PORTABLE
    // Portable handles are one-based (zero is the wheel's no-attachment sentinel).
    // Reject evicted, stale-after-clear, future and changed-surface attachments.
    auto previous=std::int64_t(attach)-gTrackIndexShift-1;
    if(previous>=0&&previous<gNumTracks&&gTrack[previous].texture==texture){
        auto& p=gTrack[previous];auto& n=gTrack[gNumTracks];
        p.pos2l=n.pos1l;p.pos2r=n.pos1r;
        p.l2=p.l1+~(p.pos2l-p.pos1l);p.intensity2=adjustedIntensity;
        n.l1+=p.l2;n.l2+=p.l2;
    }
    return (++gNumTracks)+gTrackIndexShift;
#else
	//does attach correspods to a given Track Segment in the Buffer?
	if(attach-gTrackIndexShift>0)
	{
		//fix the Track Segments to properly fit together.
		gTrack[attach-gTrackIndexShift].pos2l=gTrack[gNumTracks].pos1l;
		gTrack[attach-gTrackIndexShift].pos2r=gTrack[gNumTracks].pos1r;
		gTrack[attach-gTrackIndexShift].l2=gTrack[attach-gTrackIndexShift].l1+~(gTrack[attach-gTrackIndexShift].pos2l-gTrack[attach-gTrackIndexShift].pos1l);
		gTrack[attach-gTrackIndexShift].intensity2=adjustedIntensity;
		float lOffs=gTrack[attach-gTrackIndexShift].l2;
		gTrack[gNumTracks].l1+=lOffs;
		gTrack[gNumTracks].l2+=lOffs;	
	}
	return (gNumTracks++)+gTrackIndexShift;
#endif
}

//clear the Track Segment Buffer
void TracksClear()
{
#ifdef REDLINE_PORTABLE
    gTrackIndexShift+=gNumTracks+1; // invalidate wheel-held handles on clear/toggle
#endif
	gNumTracks=0;
}

#ifndef REDLINE_PORTABLE
//Render the Tracks
void TracksRender(tVector3 *clipPlanes)
{
	SetupWorldTranslation();
	
	glPushAttrib(GL_COLOR_BUFFER_BIT+GL_CURRENT_BIT+GL_DEPTH_BUFFER_BIT+GL_LIGHTING_BIT);
	glDisable(GL_LIGHTING);
	glEnable(GL_BLEND);	
	glDepthMask(false);								
	glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
	int tex=-1;
	for(int i=0;i<gNumTracks;i++)
		//is the segment visible?
		if(!ClipPointDistanced(clipPlanes,&gTrack[i].pos1r,gTrack[i].l2-gTrack[i].l1))
		{
			if(gTrack[i].texture!=tex)
			{
				tex=gTrack[i].texture;
				int texLoaded=gFileTable[tex].parsed;
				TexturesSelectTex(tex);
				//if the texture has just been loaded, fade the alpha values of the mipmap level textures
				//this way we avoid moire effects for tire tracks further in the background.
				if(!texLoaded)
					TexturesAlphaFadeMipMaps();
			}
			
			//draw track segment.
			//glNormal3fv(&(gTrack[i].normal).x);
			float light=(gEnvironment->ambient.x+gEnvironment->ambient.y+gEnvironment->ambient.z)*0.33;
			glBegin(GL_TRIANGLE_STRIP);								
			glTexCoord2d(0,gTrack[i].l1*kTrackTexScale); 
			glColor4f(light,light,light,gTrack[i].intensity1);
			glVertex3fv(&(gTrack[i].pos1r).x); 	
			glTexCoord2d(0,gTrack[i].l2*kTrackTexScale); 
			glColor4f(light,light,light,gTrack[i].intensity2);
			glVertex3fv(&(gTrack[i].pos2r).x); 	
			glTexCoord2d(1,gTrack[i].l1*kTrackTexScale); 
			glColor4f(light,light,light,gTrack[i].intensity1);
			glVertex3fv(&(gTrack[i].pos1l).x);		
			glTexCoord2d(1,gTrack[i].l2*kTrackTexScale); 
			glColor4f(light,light,light,gTrack[i].intensity2);
			glVertex3fv(&(gTrack[i].pos2l).x); 	
			glEnd();
			#ifdef __POLYCOUNT
			gPolyCount+=2;
			#endif
		}	
	glPopAttrib();
}
#else
void PortableTracksEnable(bool enabled){tracksEnabled=enabled;if(!enabled)TracksClear();}
const std::vector<EffectTrack>& PortableTracks(){static std::vector<EffectTrack> result;result.assign(gTrack,gTrack+gNumTracks);return result;}
#endif
