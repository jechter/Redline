#pragma once
// Included by parser.cpp after its original scalar helper definitions. Matching
// before evaluating destination expressions avoids legacy null+index UB on
// unrelated fields. Handlers/structures remain the original game's parsers.
#include "runtime_assets.h"
#include <cerrno>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <algorithm>

namespace redline {
inline void parserRequire(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
inline std::string lower(const char* label){std::string s(label);for(char& c:s)if(c>='A'&&c<='Z')c+=32;return s;}
inline int parserInt(const char* key,const char* data,int* dst){
    char* end;errno=0;long long n=std::strtoll(data,&end,10);
    parserRequire(end!=data&&!errno&&n>=INT_MIN&&n<=INT_MAX,"Invalid integer in definition");
    auto k=lower(key);
    if(k.rfind("num",0)==0)parserRequire(n>=0&&n<=16384,"Definition count exceeds limit");
    if(k=="numwheels")parserRequire(n<=kMaxWheels,"Too many car wheels");
    if(k=="numpersonalrecords")parserRequire(n<=kMaxPersonalRecords,"Too many personal records");
    *dst=int(n);return true;
}
inline int parserHex(const char* data,int* dst){
    char* end;errno=0;auto n=std::strtoull(data,&end,16);
    parserRequire(end!=data&&!errno&&n<=UINT32_MAX,"Invalid hex integer in definition");
    uint32_t bits=uint32_t(n);static_assert(sizeof(*dst)==sizeof(bits));std::memcpy(dst,&bits,sizeof(bits));return true;
}
inline int parserFloat(const char* data,float* dst){
    char* end;errno=0;float n=std::strtof(data,&end);
    parserRequire(end!=data&&!errno&&std::isfinite(n),"Invalid float in definition");*dst=n;return true;
}
template<size_t N> int parserString(char* data,char (&dst)[N]){
    const char* begin=std::strchr(data,'"');
    if(!begin){PortableIgnoredDefinitionString();return false;}
    ++begin;const char* end=std::strchr(begin,'"');
    // Several original stock roadtypes omit the closing quote. The original
    // helper ignored those fields; preserve that behavior and count it.
    if(!end){PortableIgnoredDefinitionString();return false;}
    size_t size=size_t(end-begin);parserRequire(size<N,"Definition string exceeds destination");
    std::memcpy(dst,begin,size);dst[size]=0;return true;
}
inline int parserFile(char* data,int* dst){
    char name[kMaxFileNameLength];if(!parserString(data,name))return false;*dst=FileGetReference(name);return true;
}
inline int parserVector(char* data,tVector2* dst){
    tVector2 v;parserRequire(std::sscanf(data,"{%f,%f}",&v.x,&v.y)==2&&std::isfinite(v.x)&&std::isfinite(v.y),"Invalid vector2 in definition");*dst=v;return true;
}
inline int parserVector(char* data,tVector3* dst){
    tVector3 v;parserRequire(std::sscanf(data,"{%f,%f,%f}",&v.x,&v.y,&v.z)==3&&std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z),"Invalid vector3 in definition");*dst=v;return true;
}
template<class T> void parserArray(T* ptr,int count,int index){
    parserRequire(ptr&&count>=0&&index>=0&&index<count&&size_t(count)<=MemoryBlockSize(ptr)/sizeof(T),"Definition array index out of bounds");
}
inline void parserIndex(int index,int count){parserRequire(index>=0&&index<count,"Definition fixed-array index out of bounds");}
inline void checkParserLine(const char* label,void* root,int type,int a,int b){
    auto l=lower(label);auto starts=[&](const char* prefix){return l.rfind(prefix,0)==0;};
    if(type==kParserTypeCarDesc){auto* c=static_cast<tCarDefinition*>(root);
        if(starts("wheels."))parserArray(c->wheels,c->numWheels,a);
        if(starts("lights."))parserArray(c->lights,c->numLights,a);
        if(starts("addons."))parserArray(c->addOns,c->numAddOns,a);
        if(starts("coll."))parserArray(c->coll,c->numCollBoxes,a);
        if(l=="gearratios")parserArray(c->gearRatios,c->numGears,a);
        if(l=="colors")parserArray(c->colors,c->numColors,a);
    }else if(type==kParserTypeRoadTypeDesc){auto* t=static_cast<tRoadTypeList*>(root);
        if(l!="numtypes"){
            parserArray(t->types,t->numTypes,a);
            if(l=="texzoom"||l=="texture"||l=="materialflags"||l=="surfacetype"||l=="vertex1"||l=="vertex2"||l=="texcoord1"||l=="texcoord2")
                parserArray(t->types[a].vertices,t->types[a].numVertices,b);
        }
    }else if(type==kParserTypeSurfaceTypeDesc){auto* t=static_cast<tSurfaceTypeList*>(root);if(l!="numtypes")parserArray(t->types,t->numTypes,a);
    }else if(type==kParserTypeMapInfoDesc){auto* m=static_cast<tMapInfo*>(root);
        if(starts("obj."))parserArray(m->obj,m->numObjs,a);
        if(starts("mapenv."))parserArray(m->mapEnv,m->numMapEnvs,a);
        if(l=="a"||l=="b"||l=="c")parserArray(m->visWalls,m->numVisWalls,a);
    }else if(type==kParserTypeSolidEntityDesc){auto* e=static_cast<tSolidEntityPhysics*>(root);
        if(starts("coll."))parserArray(e->coll,e->numCollBoxes,a);
        if(starts("lights."))parserArray(e->lights,e->numLights,a);
    }else if(type==kParserTypeFontInfoDesc){auto* f=static_cast<tFontInfo*>(root);
        if(l=="x1"||l=="x2"||l=="y1"||l=="y2")parserArray(f->chars,f->numChars,a);
    }else if(type==kParserTypeGaugesListDesc){auto* g=static_cast<tGaugesList*>(root);if(l!="numgauges")parserArray(g->gauges,g->numGauges,a);
    }else if(type==kParserTypeChallengeList){auto* c=static_cast<tChallengeList*>(root);if(l!="numchallenges")parserArray(c->challenges,c->numChallenges,a);
    }else if(type==kParserTypeTexturePriorityList){auto* t=static_cast<tTexturePriorityList*>(root);if(l!="numpriorities")parserArray(t->priorities,t->numPriorities,a);
    }else if(type==kParserTypeConfigDesc){auto* c=static_cast<tSysConfig*>(root);
        if(l=="keyid"||l=="controllerid1"||l=="controllerid2"||l=="elementid"||l=="identifier"||l=="controlleridentifier")parserArray(c->keys,c->numKeys,a);
        if(l=="axiscontrollerid1"||l=="axiscontrollerid2"||l=="axiselementid"||l=="axisidentifier"||l=="min"||l=="mid"||l=="max"||l=="deadzone")parserArray(c->axis,c->numAxis,a);
        if(l=="taunts")parserArray(c->taunts,c->numTaunts,a);
        if(l=="opponentcars"||l=="opponentcolors")parserIndex(a,11);
        if(l=="challengerecords")parserIndex(a,32);
        if(starts("records."))parserIndex(a,kMaxPersonalRecords);
    }
}
}
#define TestForInt(k,l,d,p) (_stricmp(k,l)?false:redline::parserInt(k,d,p))
#define TestForFloat(k,l,d,p) (_stricmp(k,l)?false:redline::parserFloat(d,p))
#define TestForHex(k,l,d,p) (_stricmp(k,l)?false:redline::parserHex(d,p))
#define TestForVector2(k,l,d,p) (_stricmp(k,l)?false:redline::parserVector(d,p))
#define TestForVector3(k,l,d,p) (_stricmp(k,l)?false:redline::parserVector(d,p))
#define TestForString(k,l,d,p) (_stricmp(k,l)?false:redline::parserString(d,p))
#define TestForFile(k,l,d,p) (_stricmp(k,l)?false:redline::parserFile(d,p))
