// Browser renderer for original geometry and transforms; simulation lives separately.
#include <GLES3/gl3.h>
#include <emscripten.h>
#include <emscripten/html5.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include <array>
#include "vectors.h"
#include "runtime_assets.h"
#include "texture_decode.h"
#include "road_runtime.h"
#include "vehicle_runtime.h"
#include "fixed_step.h"
#include "replay_runtime.h"
#include "camera_runtime.h"
#include "renderframe.h"
#include "effects_runtime.h"
#include "roads.h"
#include "render_policy.h"
#include "tracks.h"
#include "ui_draw.h"
#include "menu_runtime.h"
#include "rendercar.h"
#include "screen.h"
#include "controls.h"
#include "random.h"
#include <map>
#include "fileio.h"
#include "carphysics.h"
#include <string>
#include <stdexcept>

struct Geometry { GLuint vao, vbo; int vertices; std::vector<tVector3> triangleCenters; };
// Negative car parts: -1 body, -2 original driver, -3 animated arms, -4 steering wheel.
struct Draw { int mesh, first, count, texture, light, flags, scene; int lightRef=-1,lightFlags=0; int part=-1,mapObject=-1,actor=-1,track=-1,envFlags=0;bool raceOnly=false; tMatrix4 model; tMatrix3 normal; };
static std::vector<Geometry> meshes;
extern "C" int rl_mesh(const float* vertices,int count);
static auto driverArmMeshes=[](){std::array<int,kMaxPlayers> a;a.fill(-1);return a;}();static int driverArmTexture=-1;
static bool driverEnabled=true;
static unsigned driverStats[2]={};
static std::vector<GLuint> textures;
static double textureLoadStats[5]{}; // compressed levels, RGBA levels, CPU decode ms, GL submission ms, submitted bytes
static std::vector<Draw> draws;
struct EnvironmentLight {int ref,texture;};
static std::map<std::pair<int,int>,EnvironmentLight> environmentLights;
static GLuint program, white;
static GLint viewLoc, projLoc, modelLoc, normalLoc, flagsLoc, fogLoc, fogColorLoc, fogRangeLoc, authoredFogLoc, phaseLoc, environmentLightingLoc, sunDirectionLoc, ambientLightLoc, sunLightLoc;
static GLuint transparentIndices=0;
// Opaque draws, solid-alpha draws, alpha triangles, blend batches, visible instances.
static unsigned renderStats[5]={};
static int activeScene=0, width=1,height=1;
static float yaw=0.7f,pitch=0.3f,distance=7;
static tVector3 target={0,0.65f,0};
static unsigned frames=0;
static std::string runtimeError;
static unsigned runtimeDefinitions=0;
static size_t probeDraw=SIZE_MAX;
static float probeResult[10]={};
static redline::FixedStepClock driveClock;
extern int gAxisSteering,gAxisThrottleBrake;
extern int gSystemSuspended;
static bool backgroundLive=false;
static tSysConfig* backgroundConfig=nullptr;static tGameInfo* backgroundInfo=nullptr;
static int backgroundFrame=0;static PortableRandomState backgroundRandom{};
static void stopBackground();
extern "C" int rl_race_start_grid(const int*,int,int,int,int,int);
static bool originalCamera=false;
static bool driveRunning=false,drivePaused=false,driveFault=false;
static int driveCars[kMaxPlayers]={},drivePaint[kMaxPlayers]={},selectedTrack=0;
static bool menusInitialized=false,menusScheduled=false,menusClosed=false;static std::string menuError;
static int paintScene(int car,int color){return color==0?car:1000+car*256+color;}
static const auto& trackNames=redline::menus::Maps();
static int selectedEnvironment=0;
static double lastDriveTime=0;
static float driveResult[14]={},raceResult[21]={};
static tVector3 soundEye{},soundRight{1,0,0},soundCameraVelocity{};

static GLuint shader(GLenum type,const char* src) {
    GLuint s=glCreateShader(type);glShaderSource(s,1,&src,nullptr);glCompileShader(s);
    GLint ok;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if (!ok) { char log[4096];glGetShaderInfoLog(s,sizeof(log),nullptr,log);std::printf("Shader: %s\n",log);glDeleteShader(s);return 0; }
    return s;
}
#include "sky_renderer.h"
static SkyRenderer skyRenderer;
static void perspective(float* m,float aspect) {
    std::fill(m,m+16,0.f);float f=1/std::tan(0.7f/2),n=0.05f,z=4000;
    m[0]=f/aspect;m[5]=f;m[10]=(z+n)/(n-z);m[11]=-1;m[14]=2*z*n/(n-z);
}
static void lookAt(float* m,tVector3 eye,tVector3 at) {
    tVector3 z=!(eye-at),x=!(Vector(0,1,0)%z),y=z%x;
    float a[16]={x.x,y.x,z.x,0,x.y,y.y,z.y,0,x.z,y.z,z.z,0,-(x*eye),-(y*eye),-(z*eye),1};
    std::copy(a,a+16,m);
}
static GLuint particleProgram=0,particleVAO=0,particleVBO=0;
static std::map<int,int> particleTextures;
static void renderParticles(const float* view,const float* projection,tVector3 eye){
    const auto& particles=PortableParticles();if(particles.empty())return;
    if(!particleProgram){
        const char* vs="#version 300 es\nprecision highp float;layout(location=0)in vec3 p;layout(location=1)in vec2 uv;layout(location=2)in vec4 color;uniform mat4 view,projection;out vec2 t;out vec4 c;void main(){gl_Position=projection*view*vec4(p,1);t=uv;c=color;}";
        const char* fs="#version 300 es\nprecision highp float;in vec2 t;in vec4 c;uniform sampler2D sprite;out vec4 outColor;void main(){outColor=texture(sprite,t)*c;if(outColor.a<.004)discard;}";
        auto v=shader(GL_VERTEX_SHADER,vs),f=shader(GL_FRAGMENT_SHADER,fs);particleProgram=glCreateProgram();glAttachShader(particleProgram,v);glAttachShader(particleProgram,f);glLinkProgram(particleProgram);glDeleteShader(v);glDeleteShader(f);
        glGenVertexArrays(1,&particleVAO);glBindVertexArray(particleVAO);glGenBuffers(1,&particleVBO);glBindBuffer(GL_ARRAY_BUFFER,particleVBO);
        glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,36,nullptr);
        glEnableVertexAttribArray(1);glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,36,(void*)12);
        glEnableVertexAttribArray(2);glVertexAttribPointer(2,4,GL_FLOAT,GL_FALSE,36,(void*)20);
    }
    std::vector<const EffectParticle*> sorted;for(const auto& p:particles)if(particleTextures.count(p.sprite))sorted.push_back(&p);
    std::stable_sort(sorted.begin(),sorted.end(),[&](auto a,auto b){return sqr(a->pos-eye)>sqr(b->pos-eye);});
    std::vector<float> vertices;struct Batch{int texture,start,count;bool additive;};std::vector<Batch> batches;
    tVector3 right=Vector(view[0],view[4],view[8]),up=Vector(view[1],view[5],view[9]);
    for(auto* p:sorted){
        if(p->environmental&&p->streak&&sqr(p->velo)>1e-6f){
            // Exact crossed-quads and cumulative multi offsets from DrawParticleList.
            tMatrix3 orientation;*MatrixGetZVector(orientation)=(p->velo-soundCameraVelocity)*(1.f/(~p->velo));*MatrixGetYVector(orientation)=Vector(0,1,0);MatrixReAdjust(orientation);
            auto x=*MatrixGetXVector(orientation),y=*MatrixGetYVector(orientation),z=*MatrixGetZVector(orientation);auto center=p->pos;
            const float half=p->width*.5f,length=p->height*.1f*(~p->velo);
            int tex=particleTextures[p->sprite],start=int(vertices.size()/9);if(batches.empty()||batches.back().texture!=tex||batches.back().additive)batches.push_back({tex,start,0,false});
            for(int n=0;n<std::clamp(p->multi,1,16);n++){center=center+x*(std::sin(float(n))*n)+z*(std::cos(float(n))*n);
                for(auto axis:{x,y}){tVector3 q[]={center+axis*half+z*length,center+axis*half-z*length,center-axis*half+z*length,center-axis*half-z*length};
                    for(int i:{0,1,2,2,1,3}){float v[]={q[i].x,q[i].y,q[i].z,(i<2)?1.f:0.f,(i&1)?1.f:0.f,p->r,p->g,p->b,p->a};vertices.insert(vertices.end(),v,v+9);batches.back().count++;}
                }
            }
            continue;
        }
        tVector3 x=right*(p->width*.5f),y=up*(p->height*.5f);
        if(p->streak&&sqr(p->velo)>1e-6f){auto axis=!p->velo;auto side=axis%!(eye-p->pos);if(sqr(side)>1e-6f)x=!side*(p->width*.5f);y=axis*(p->height*.1f*(~p->velo));}
        int start=int(vertices.size()/9);int tex=particleTextures[p->sprite];
        if(batches.empty()||batches.back().texture!=tex||batches.back().additive!=p->streak)batches.push_back({tex,start,0,p->streak});batches.back().count+=6;
        const int corners[]={0,1,2,2,1,3};
        for(int corner:corners){float u=corner&1,v=(corner>>1)&1;tVector3 point=p->pos+x*(u*2-1)+y*(v*2-1);float vertex[]={point.x,point.y,point.z,u,v,p->r,p->g,p->b,p->a};vertices.insert(vertices.end(),vertex,vertex+9);}
    }
    glUseProgram(particleProgram);glUniformMatrix4fv(glGetUniformLocation(particleProgram,"view"),1,GL_FALSE,view);glUniformMatrix4fv(glGetUniformLocation(particleProgram,"projection"),1,GL_FALSE,projection);glUniform1i(glGetUniformLocation(particleProgram,"sprite"),0);
    glBindVertexArray(particleVAO);glBindBuffer(GL_ARRAY_BUFFER,particleVBO);glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(float),vertices.data(),GL_STREAM_DRAW);
    glDisable(GL_CULL_FACE);glEnable(GL_BLEND);glDepthMask(GL_FALSE);glActiveTexture(GL_TEXTURE0);
    for(const auto& b:batches){glBlendFunc(GL_SRC_ALPHA,b.additive?GL_ONE:GL_ONE_MINUS_SRC_ALPHA);glBindTexture(GL_TEXTURE_2D,textures[b.texture]);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);glDrawArrays(GL_TRIANGLES,b.start,b.count);}
    glDepthMask(GL_TRUE);glDisable(GL_BLEND);
}
#include "weather_lights.h"
static WeatherLightsRenderer weatherLights;
#include "ground_effects.h"
#include "original_ui.h"
static OriginalUIRenderer originalUI;
static GroundEffectsRenderer groundEffects;
static bool shadowsEnabled=true,lightingEnabled=true;
static void updateDriverArms(){
 for(auto& d:draws)if(d.actor>=0&&d.actor<kMaxPlayers&&d.part==-3){
  auto* actor=PortableRaceCar(d.actor);if(!actor)continue;
  const auto vertices=CarDriverArmMesh(actor);d.count=int(vertices.size()/10);
  glBindBuffer(GL_ARRAY_BUFFER,meshes[d.mesh].vbo);glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(float),vertices.data(),GL_STREAM_DRAW);
 }
}
static void addDriverArms(int actor){
 const auto vertices=CarDriverArmMesh(PortableRaceCar(actor));if(vertices.empty())return;
 if(driverArmMeshes[actor]<0)driverArmMeshes[actor]=rl_mesh(vertices.data(),int(vertices.size()/10));
 if(driverArmTexture<0){GLuint tex;glGenTextures(1,&tex);glBindTexture(GL_TEXTURE_2D,tex);const unsigned char pixel[]={26,26,26,255};glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,pixel);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);driverArmTexture=int(textures.size());textures.push_back(tex);}
 Draw d{};d.mesh=driverArmMeshes[actor];d.count=int(vertices.size()/10);d.texture=driverArmTexture;d.light=-1;d.actor=actor;d.part=-3;d.scene=paintScene(driveCars[actor],drivePaint[actor]);d.raceOnly=true;MatrixIdentity(d.model);MatrixIdentity(d.normal);draws.push_back(d);
}
static void renderMenuCar(){
    const auto& frame=redline::ui::DrawFrame();int car=frame.car;if(car<0)return;
    const auto& names=redline::menus::Cars();
    auto* def=static_cast<tCarDefinition*>(FileGetParsedDataPtr(FileGetReference(const_cast<char*>(names[car].c_str())),kParserTypeCarDesc,sizeof(tCarDefinition)));
    tVector3 pos=Vector(-.5f,-1-def->wheels[0].pos.y+def->wheels[0].maxSuspension/2+def->wheels[0].radius,7);
    tMatrix3 rotation;MatrixIdentity(rotation);MatrixRotY(rotation,frame.carTime*float(PI)/4);
    float view[16],projection[16];lookAt(view,Vector(0,1.5,0),Vector(0,0,7));
    std::fill(projection,projection+16,0.f);float f=1/std::tan(float(kNormalFOVY)/2);projection[0]=f*height/width;projection[5]=f;projection[10]=-1.00025f;projection[11]=-1;projection[14]=-.200025f;
    glClear(GL_DEPTH_BUFFER_BIT);glUseProgram(program);glUniformMatrix4fv(viewLoc,1,GL_FALSE,view);glUniformMatrix4fv(projLoc,1,GL_FALSE,projection);glUniform1f(fogLoc,0);glUniform1i(authoredFogLoc,0);
    glUniform1i(environmentLightingLoc,0); // current provisional model backend, original placement
    struct Item{const Draw* d;tMatrix4 model;tMatrix3 normal;};std::vector<Item> items;
    for(const auto& d:draws)if(d.actor<0&&!d.raceOnly&&d.scene==paintScene(car,frame.color)){
        Item item{};item.d=&d;std::memcpy(item.model,d.model,sizeof(item.model));std::memcpy(item.normal,d.normal,sizeof(item.normal));
        if(d.part>=0){const auto& w=def->wheels[d.part];float sign=w.pos.x<0?-1.f:1.f;tMatrix3 orientation;MatrixIdentity(orientation);
            MatrixScale(orientation,w.width,w.radius,w.radius);MatrixRotY(orientation,w.pos.x<0?0:float(PI));MatrixRotZ(orientation,-sign*w.tilt);
            MatrixIdentity(item.model);MatrixMult(item.model,orientation,item.model);tVector3 wheelPos=w.pos;wheelPos.y-=w.maxSuspension/2;MatrixTranslateVector(item.model,wheelPos);
            for(int row=0;row<3;row++){float length=orientation[row][0]*orientation[row][0]+orientation[row][1]*orientation[row][1]+orientation[row][2]*orientation[row][2];for(int col=0;col<3;col++)item.normal[row][col]=orientation[row][col]/length;}
        }
        MatrixMult(item.model,rotation,item.model);MatrixTranslateVector(item.model,pos);MatrixMult(item.normal,rotation,item.normal);items.push_back(item);
    }
    auto bind=[&](const Item& item){const auto& d=*item.d;
        glUniformMatrix4fv(modelLoc,1,GL_FALSE,&item.model[0][0]);glUniformMatrix3fv(normalLoc,1,GL_FALSE,&item.normal[0][0]);glUniform1i(flagsLoc,d.flags);
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,d.texture<0?white:textures[d.texture]);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,(d.flags&(8|64))?GL_CLAMP_TO_EDGE:GL_REPEAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,(d.flags&(8|128))?GL_CLAMP_TO_EDGE:GL_REPEAT);
        int lightTexture=d.light;
        if(activeScene>=100&&gEnvironment&&d.lightRef>=0){auto found=environmentLights.find({d.lightRef,gEnvironment->envFlags});if(found!=environmentLights.end())lightTexture=found->second.texture;}
        // Original UseMaterial2 bypasses baked lighting during lightning.
        if(activeScene>=100&&PortableLightning())lightTexture=-1;
        glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,lightTexture<0?white:textures[lightTexture]);
        if(d.lightRef>=0){glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,(d.lightFlags&8)?GL_CLAMP_TO_EDGE:GL_REPEAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,(d.lightFlags&8)?GL_CLAMP_TO_EDGE:GL_REPEAT);}if((d.flags&1)||d.actor==kMaxPlayers)glDisable(GL_CULL_FACE);else glEnable(GL_CULL_FACE);glBindVertexArray(meshes[d.mesh].vao);
    };
    glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDisable(GL_BLEND);
    for(int pass=0;pass<2;pass++){glUniform1i(phaseLoc,pass);for(const auto& item:items)if(bool(item.d->flags&2)==bool(pass)){bind(item);glDrawArrays(GL_TRIANGLES,item.d->first,item.d->count);}}
    std::vector<redline::TransparentTriangle> triangles;
    for(size_t i=0;i<items.size();i++){const auto& it=items[i];const auto& d=*it.d;if(!(d.flags&2))continue;for(int first=d.first;first<d.first+d.count;first+=3){auto c=meshes[d.mesh].triangleCenters[first/3];auto& m=it.model;float x=c.x*m[0][0]+c.y*m[1][0]+c.z*m[2][0]+m[3][0],y=c.x*m[0][1]+c.y*m[1][1]+c.z*m[2][1]+m[3][1],z=c.x*m[0][2]+c.y*m[1][2]+c.z*m[2][2]+m[3][2];triangles.push_back({redline::CameraDepth(view,x,y,z),i,unsigned(first)});}}
    std::stable_sort(triangles.begin(),triangles.end(),redline::FartherFirst);glUniform1i(phaseLoc,2);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDepthMask(GL_FALSE);
    size_t previous=SIZE_MAX;for(const auto& t:triangles){if(previous!=t.draw){bind(items[t.draw]);previous=t.draw;}glDrawArrays(GL_TRIANGLES,t.first,3);}
    glDepthMask(GL_TRUE);glDisable(GL_BLEND);glActiveTexture(GL_TEXTURE0);
}
// A menu has its own config/info/RNG. A replay world is installed only while
// its renderer ticks; the original blocked menu resumes with the same globals.
struct BackgroundScope{
 tSysConfig* config=gConfig;tGameInfo* info=gGameInfo;int replay=gReplay,background=gBackgroundReplay,frame=gFrameCount,paused=gPaused,scene=activeScene;
 PortableRandomState rng=PortableRandomSave();std::vector<SoundEvent> sounds=PortableSoundEvents();
 BackgroundScope(){PortableClearSoundEvents();if(backgroundLive){gConfig=backgroundConfig;gGameInfo=backgroundInfo;gFrameCount=backgroundFrame;RandomInstall();}gPaused=0;activeScene=101;}
 void RandomInstall(){PortableRandomRestore(backgroundRandom);gReplay=gBackgroundReplay=1;}
 ~BackgroundScope(){PortableClearSoundEvents();for(const auto& e:sounds)PortableSoundEvent(e.reference,e.volume,e.actor);if(backgroundLive){backgroundConfig=gConfig;backgroundInfo=gGameInfo;backgroundFrame=gFrameCount;backgroundRandom=PortableRandomSave();}gConfig=config;gGameInfo=info;gReplay=replay;gBackgroundReplay=background;gFrameCount=frame;gPaused=paused;activeScene=scene;PortableRandomRestore(rng);}
};
static void stopBackground(){
 if(!backgroundLive)return;{BackgroundScope scope;PortableStopVehicle();backgroundLive=false;}
 driveRunning=drivePaused=false;driveClock.reset();lastDriveTime=0;draws.erase(std::remove_if(draws.begin(),draws.end(),[](const Draw& d){return d.actor>=0;}),draws.end());
}
static bool startBackground(){
 if(!PortablePrepareBackground())return false;
 const auto info=PortablePendingReplay();auto& cars=redline::menus::Cars();int grid[kMaxPlayers*2];
 for(int i=0;i<info.numPlayers;i++){grid[i*2]=-1;for(int n=0;n<int(cars.size());n++)if(FileGetReference(const_cast<char*>(cars[n].c_str()))==info.playerCars[i])grid[i*2]=n;grid[i*2+1]=info.playerColors[i];if(grid[i*2]<0)return false;}
 auto* map=static_cast<tMapInfo*>(FileGetParsedDataPtr(info.map,kParserTypeMapInfoDesc,sizeof(tMapInfo)));
 BackgroundScope scope;if(!rl_race_start_grid(grid,info.numPlayers,info.numLaps,0,bool(info.reverse)^bool(map->reverse),info.arcade))return false;
 backgroundLive=true;PortableReplayActivate();gCameraMode=std::clamp(int(redline::menus::Preference(7)),0,2);gConfig->cameraMode=gCameraMode;PortableCameraStartReplay();gBackgroundReplay=1;originalCamera=true;backgroundLive=true;return true;
}
static void render(bool background=false);
// Asyncify sleep pauses Emscripten mainLoop: this scheduler owns menu/race frames.
static void menuYield(){render();emscripten_sleep(16);}
static double menuClock(){return emscripten_get_now()/1000;}
static void runMenus(void*){menusScheduled=false;try{redline::menus::Run();menusClosed=true;}catch(const std::exception& e){menuError=e.what();}}
static void render(bool background) {
    if(menusClosed)return;
    if(redline::menus::Active()&&!background){
        int w,h;emscripten_get_canvas_element_size("#canvas",&w,&h);width=std::max(w,1);height=std::max(h,1);redline::ui::Resize(width,height);
        bool show=redline::menus::Preference(10)!=0&&PortableBackgroundAvailable()&&redline::menus::Pending().kind!=1&&redline::menus::Pending().kind!=3;
        if(show){try{if(!backgroundLive)show=startBackground();if(show){BackgroundScope scope;drivePaused=gSystemSuspended!=0;if(drivePaused){driveClock.suspend();lastDriveTime=0;}render(true);}}catch(const std::exception& e){runtimeError=e.what();stopBackground();PortableClearBackground();show=false;}}
        if(!show){driveClock.suspend();lastDriveTime=0;glViewport(0,0,width,height);glDepthMask(GL_TRUE);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);}
        originalUI.render(textures,white,renderMenuCar);++frames;return;
    }
    if(driveRunning){
        double now=emscripten_get_now();double elapsed=lastDriveTime?(now-lastDriveTime)/1000:0;lastDriveTime=now;
        if(!drivePaused&&activeScene==101){
            try{driveClock.advance(elapsed*(gReplay&&GetButtonInput(kInputChat)?.25:1),[]{PortableVehicleTick();});}
            catch(const std::exception& e){drivePaused=true;driveFault=true;runtimeError=e.what();PortableSetVehicleInput({});driveClock.suspend();}
        }
    }
    int w,h;emscripten_get_canvas_element_size("#canvas",&w,&h);
    width=std::max(1,w);height=std::max(1,h);glViewport(0,0,width,height);
    if(activeScene<100)glClearColor(.055f,.065f,.085f,1);else glClearColor(.46f,.62f,.72f,1);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_STENCIL_BUFFER_BIT);
    glUseProgram(program);
    auto* vehicle=driveRunning?PortableVehicle():nullptr;
    tVector3 at=target;float angle=yaw;
    if(activeScene==101&&vehicle){at=vehicle->pos+Vector(0,.75f,0);auto z=*MatrixGetZVector(vehicle->dir);angle+=std::atan2(z.x,z.z)+float(PI);}
    tVector3 eye=at+Vector(std::sin(angle)*std::cos(pitch),std::sin(pitch),std::cos(angle)*std::cos(pitch))*distance;
    float view[16],projection[16];lookAt(view,eye,at);
    if(activeScene==101&&vehicle&&originalCamera){auto* camera=PortableCamera();eye=camera->pos;auto right=-*MatrixGetXVector(const_cast<float(*)[3]>(camera->dir)),up=*MatrixGetYVector(const_cast<float(*)[3]>(camera->dir)),back=-*MatrixGetZVector(const_cast<float(*)[3]>(camera->dir));float m[]={right.x,up.x,back.x,0,right.y,up.y,back.y,0,right.z,up.z,back.z,0,-(right*eye),-(up*eye),-(back*eye),1};std::copy(m,m+16,view);}
    perspective(projection,float(width)/height);
    soundEye=eye;soundRight=Vector(view[0],view[4],view[8]);
    if(activeScene>=100)skyRenderer.render(view,float(width)/height,textures);
    if(activeScene==101&&vehicle){
        tMatrix3 camera;*MatrixGetXVector(camera)=-Vector(view[0],view[4],view[8]);*MatrixGetYVector(camera)=Vector(view[1],view[5],view[9]);*MatrixGetZVector(camera)=-Vector(view[2],view[6],view[10]);
        auto cameraVelocity=originalCamera?PortableCamera()->velo:vehicle->velo;PortableEffectsCamera(eye,cameraVelocity,camera);soundCameraVelocity=cameraVelocity;
        float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};weatherLights.lightning(identity,projection);
    }
    glUseProgram(program);
    glUniformMatrix4fv(viewLoc,1,GL_FALSE,view);glUniformMatrix4fv(projLoc,1,GL_FALSE,projection);
    glUniform1f(fogLoc,activeScene<100?0.f:.0006f);
    bool authoredFog=activeScene>=100&&gMapEnv&&gMapEnv->fogBegin>0&&gMapEnv->fogEnd>gMapEnv->fogBegin;
    glUniform1i(authoredFogLoc,authoredFog);tVector3 fog=activeScene>=100&&gEnvironment?gEnvironment->fogColor:Vector(.46f,.62f,.72f);if(authoredFog)fog=gMapEnv->fogColor;
    glUniform3f(fogColorLoc,fog.x,fog.y,fog.z);glUniform2f(fogRangeLoc,authoredFog?gMapEnv->fogBegin:0,authoredFog?gMapEnv->fogEnd:1);
    tVector3 light=Vector(.4f,.8f,.5f),ambient=Vector(.35f,.35f,.35f),diffuse=Vector(.65f,.65f,.65f);
    if(activeScene>=100&&gEnvironment){ambient=gEnvironment->ambient;diffuse=gEnvironment->diffuse*.25f;light=gMapEnv&&!VectorZero(gMapEnv->lightDir)?gMapEnv->lightDir:gEnvironment->lightDir;}
    if(activeScene==101&&PortableLightning()){ambient=diffuse=Vector(1,1,1);}
    if(sqr(light)<1e-8f)light=Vector(0,1,0);else light=!light;
    glUniform1i(environmentLightingLoc,lightingEnabled);
    glUniform3f(sunDirectionLoc,light.x,light.y,light.z);
    glUniform3f(ambientLightLoc,ambient.x,ambient.y,ambient.z);
    glUniform3f(sunLightLoc,diffuse.x,diffuse.y,diffuse.z);
    struct PreparedDraw {const Draw* source;tMatrix4 model;tMatrix3 normals;};
    static std::vector<PreparedDraw> prepared;prepared.clear();
    static std::vector<redline::TransparentTriangle> transparent;transparent.clear();
    std::fill(renderStats,renderStats+5,0u);
    driverStats[0]=driverStats[1]=0;if(activeScene==101)updateDriverArms();
    // Resolve every world/actor transform once; the same matrices feed all passes.
    for(const auto& d:draws){
        auto* actor=activeScene==101&&d.actor>=0?(d.actor==kMaxPlayers?PortableGhost():PortableRaceCar(d.actor)):nullptr;
        bool moving=actor!=nullptr;
        if(d.part==-4&&d.actor==kMaxPlayers)continue;
        if(d.part==-2||d.part==-3){
            if(!driverEnabled||!actor||d.actor==kMaxPlayers||actor->controlType==kControlTypeNone)continue;
            if(originalCamera&&gCameraMode==kCameraCockpit&&d.actor==gReplayViewedEntityID)continue;
        }
        bool mapVisible=d.scene==100&&(d.track<0||d.track==selectedTrack);
        bool visible=activeScene==101?(moving||mapVisible):(d.actor<0&&d.scene==activeScene&&(d.scene!=100||mapVisible));
        if(d.scene==100&&d.envFlags&&gEnvironment&&!(d.envFlags&gEnvironment->envFlags))continue;
        if(originalCamera&&gCameraMode==kCameraCockpitCarHidden&&actor&&d.actor==gReplayViewedEntityID)continue;
        if(!visible||(activeScene==101&&probeDraw<draws.size()&& &d==&draws[probeDraw]))continue;
        PreparedDraw item{};item.source=&d;
        tMatrix4 model;tMatrix3 normals;std::memcpy(model,d.model,sizeof(model));std::memcpy(normals,d.normal,sizeof(normals));
        if(moving){
            if(d.part==-4){
                const auto& p=*static_cast<tCarPhysics*>(actor->physics);tMatrix3 orientation;MatrixIdentity(orientation);
                MatrixScale(orientation,p.car.steeringWheelRadius,p.car.steeringWheelRadius,p.car.steeringWheelRadius);
                MatrixRotZ(orientation,-p.car.steeringWheelTurns*float(PI)*p.steering);MatrixRotX(orientation,p.car.steeringWheelAngle*float(PI)/180);
                MatrixMult(orientation,actor->dir,orientation);MatrixIdentity(model);MatrixMult(model,orientation,model);MatrixTranslateVector(model,p.car.steeringWheelPos*actor->dir+actor->pos);
                MatrixCopy(orientation,normals);
            }else if(d.part>=0){
                const auto& p=*static_cast<tCarPhysics*>(actor->physics);int i=d.part;
                const auto& wheel=p.car.wheels[i];const auto& state=p.wheels[i];
                float sign=wheel.pos.x<0?-1.f:1.f;tMatrix3 orientation;MatrixIdentity(orientation);
                // Same wheel transform sequence as the original rendercar.cpp.
                MatrixScale(orientation,wheel.width,wheel.radius,wheel.radius);
                MatrixRotX(orientation,-sign*state.rotation);
                MatrixRotY(orientation,(wheel.pos.x<0?0:float(PI))+state.angle);
                MatrixRotZ(orientation,-sign*wheel.tilt);MatrixMult(orientation,actor->dir,orientation);
                MatrixIdentity(model);MatrixMult(model,orientation,model);
                tVector3 pos=wheel.pos;pos.y-=state.suspension;pos=pos*actor->dir+actor->pos;
                MatrixTranslateVector(model,pos);
                for(int row=0;row<3;row++){float length=(orientation[row][0]*orientation[row][0]+orientation[row][1]*orientation[row][1]+orientation[row][2]*orientation[row][2]);for(int col=0;col<3;col++)normals[row][col]=orientation[row][col]/length;}
            }else{MatrixMult(model,actor->dir,model);MatrixTranslateVector(model,actor->pos);MatrixMult(normals,actor->dir,normals);}
        }
        if(activeScene==101&&d.scene==100&&d.mapObject>=0){
            if(auto* obj=PortableMapEntity(d.mapObject)){
                MatrixIdentity(model);MatrixMult(model,obj->dir,model);MatrixTranslateVector(model,obj->pos);
                MatrixCopy(obj->dir,normals);
            }
        }
        std::memcpy(item.model,model,sizeof(model));std::memcpy(item.normals,normals,sizeof(normals));
        prepared.push_back(item);if(d.part==-2)driverStats[0]++;if(d.part==-3)driverStats[1]+=d.count;
        if(d.actor==kMaxPlayers||redline::UsesAlpha(d.flags))for(int first=d.first;first<d.first+d.count;first+=3){
            const auto& c=meshes[d.mesh].triangleCenters[first/3];
            float x=c.x*model[0][0]+c.y*model[1][0]+c.z*model[2][0]+model[3][0];
            float y=c.x*model[0][1]+c.y*model[1][1]+c.z*model[2][1]+model[3][1];
            float z=c.x*model[0][2]+c.y*model[1][2]+c.z*model[2][2]+model[3][2];
            transparent.push_back({redline::CameraDepth(view,x,y,z),prepared.size()-1,unsigned(first)});
        }
    }
    auto bindDraw=[&](const PreparedDraw& item){
        const auto& d=*item.source;
        glUniformMatrix4fv(modelLoc,1,GL_FALSE,&item.model[0][0]);
        glUniformMatrix3fv(normalLoc,1,GL_FALSE,&item.normals[0][0]);glUniform1i(flagsLoc,d.flags);
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,d.texture<0?white:textures[d.texture]);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,(d.flags&(8|64))?GL_CLAMP_TO_EDGE:GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,(d.flags&(8|128))?GL_CLAMP_TO_EDGE:GL_REPEAT);
        if((d.flags&1)||d.actor==kMaxPlayers)glDisable(GL_CULL_FACE);else glEnable(GL_CULL_FACE);
        int lightTexture=d.light;
        if(activeScene>=100&&gEnvironment&&d.lightRef>=0){auto found=environmentLights.find({d.lightRef,gEnvironment->envFlags});if(found!=environmentLights.end())lightTexture=found->second.texture;}
        // Original UseMaterial2 bypasses baked lighting during lightning.
        if(activeScene>=100&&PortableLightning())lightTexture=-1;
        glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,lightTexture<0?white:textures[lightTexture]);
        if(d.lightRef>=0){glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,(d.lightFlags&8)?GL_CLAMP_TO_EDGE:GL_REPEAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,(d.lightFlags&8)?GL_CLAMP_TO_EDGE:GL_REPEAT);}
        glBindVertexArray(meshes[d.mesh].vao);
    };
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glDisable(GL_BLEND);glDepthMask(GL_TRUE);
    // Ordinary opaque/explicit alpha-test materials, then opaque texels of every
    // alpha material. Zero-alpha holes never write depth; no tire-specific rules.
    for(int phase=0;phase<2;phase++){
        glUniform1i(phaseLoc,phase);
        for(const auto& item:prepared){const auto& d=*item.source;if(d.actor==kMaxPlayers||redline::UsesAlpha(d.flags)!=(phase==1))continue;
            bindDraw(item);glDrawArrays(GL_TRIANGLES,d.first,d.count);++renderStats[phase];
        }
    }
    // Ground receivers belong after solid coverage but before glass/particles.
    if(activeScene==101&&vehicle){groundEffects.render(view,projection,shadowsEnabled,particleTextures,textures,white);glUseProgram(program);}
    if(activeScene==101&&vehicle){weatherLights.volumes(view,projection,eye);glUseProgram(program);}
    std::stable_sort(transparent.begin(),transparent.end(),redline::FartherFirst);
    // One streamed index buffer preserves global triangle order while combining
    // adjacent triangles from the same instance into a draw (no vertex copies).
    static std::vector<std::uint32_t> indices;indices.clear();indices.reserve(transparent.size()*3);
    for(const auto& t:transparent)for(unsigned i=0;i<3;i++)indices.push_back(t.first+i);
    if(!transparent.empty()){
        if(!transparentIndices)glGenBuffers(1,&transparentIndices);
        // Use the last bound VAO here; bindDraw reattaches this shared EBO below.
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,transparentIndices);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,indices.size()*sizeof(std::uint32_t),indices.data(),GL_STREAM_DRAW);
        glUniform1i(phaseLoc,2);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDepthMask(GL_FALSE);
        for(size_t begin=0;begin<transparent.size();){size_t end=begin+1;
            while(end<transparent.size()&&transparent[end].draw==transparent[begin].draw)++end;
            bool ghost=prepared[transparent[begin].draw].source->actor==kMaxPlayers;glUniform1i(phaseLoc,ghost?3:2);glBlendFunc(ghost?GL_ONE:GL_SRC_ALPHA,ghost?GL_ONE:GL_ONE_MINUS_SRC_ALPHA);
            bindDraw(prepared[transparent[begin].draw]);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,transparentIndices);
            glDrawElements(GL_TRIANGLES,int((end-begin)*3),GL_UNSIGNED_INT,reinterpret_cast<void*>(begin*3*sizeof(std::uint32_t)));
            ++renderStats[3];begin=end;
        }
    }
    renderStats[2]=unsigned(transparent.size());renderStats[4]=unsigned(prepared.size());
    glDepthMask(GL_TRUE);glDisable(GL_BLEND);glActiveTexture(GL_TEXTURE0);
    if(activeScene==101&&vehicle){weatherLights.sprites(view,projection,eye,particleTextures,textures);renderParticles(view,projection,eye);float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};weatherLights.overlays(identity,projection,particleTextures,textures);}
    if(activeScene==101&&vehicle&&!background){
        try{redline::ui::BeginFrame(width,height,emscripten_get_now()/1000);redline::ui::Render();originalUI.render(textures,white);}
        catch(const std::exception& e){drivePaused=gPaused=true;driveFault=true;runtimeError=e.what();}
    }
    glDepthMask(GL_TRUE);if(!background)++frames;
}
extern "C" {
int rl_mesh(const float* vertices,int count);
int rl_draw(int mesh,int first,int count,int tex,int light,int flags,int scene,const float* transform);
// Two-phase in-page remount. The suspended original menu stack must unwind
// before any file table, parsed arena or GPU resource can be released.
EMSCRIPTEN_KEEPALIVE void rl_packages_stop(){menusClosed=true;stopBackground();redline::menus::Stop();drivePaused=true;driveClock.suspend();}
EMSCRIPTEN_KEEPALIVE int rl_packages_reset(){
    try{
        if(menusScheduled||redline::menus::Running())throw std::runtime_error("Wait for menus to stop before remounting packages");
        stopBackground();PortableStopVehicle();PortableResetReplays();PortableUnmountAssets();redline::menus::Reset();
        // Retain shaders, context, frame counter and the first (debug pin) mesh.
        for(size_t i=1;i<meshes.size();i++){glDeleteBuffers(1,&meshes[i].vbo);glDeleteVertexArrays(1,&meshes[i].vao);}meshes.resize(std::min<size_t>(1,meshes.size()));
        draws.erase(std::remove_if(draws.begin(),draws.end(),[](const Draw& d){return d.scene!=-2;}),draws.end());probeDraw=draws.empty()?SIZE_MAX:0;
        for(auto t:textures)glDeleteTextures(1,&t);textures.clear();
        originalUI.bindings.clear();skyRenderer.bindings.clear();particleTextures.clear();environmentLights.clear();redline::ui::ClearAssetBindings();
        driverArmMeshes.fill(-1);driverArmTexture=-1;driverStats[0]=driverStats[1]=0;
        menusInitialized=menusScheduled=false;menusClosed=true;menuError.clear();runtimeError.clear();runtimeDefinitions=0;
        driveRunning=drivePaused=driveFault=originalCamera=false;driveClock.reset();lastDriveTime=0;activeScene=0;selectedTrack=selectedEnvironment=0;
        return 1;
    }catch(const std::exception& e){runtimeError=e.what();return 0;}
}
EMSCRIPTEN_KEEPALIVE int rl_mount_runtime(const uint8_t* bytes,size_t size) {
    try {
        PortableMountAssets(bytes,size);
        gFileErrorReporting=false;
        runtimeDefinitions=PortableValidateDefinitions();
        runtimeError.clear();return 1;
    } catch(const std::exception& e){runtimeError=e.what();return 0;}
}
EMSCRIPTEN_KEEPALIVE int rl_mount_redplug(const uint8_t* bytes,size_t size,int append){
    try{if(menusInitialized||menusScheduled||redline::menus::Running()||driveRunning)throw std::runtime_error("Load packages before starting menus");PortableMountRedplug(bytes,size,append!=0);gFileErrorReporting=false;runtimeDefinitions=0;runtimeError.clear();return 1;}catch(const std::exception& e){runtimeError=e.what();return 0;}
}
EMSCRIPTEN_KEEPALIVE const char* rl_asset_name(int ref){return ref>=0&&ref<gFileTableSize?FileGetName(ref):"";}
EMSCRIPTEN_KEEPALIVE void rl_asset_release(int ref){FileReleaseData(ref);}
EMSCRIPTEN_KEEPALIVE int rl_asset_origin(int ref){return ref>=0&&ref<gFileTableSize?PortableAssetOrigin(ref):-1;}
EMSCRIPTEN_KEEPALIVE const double* rl_package_decode_stats(){return PortablePackageDecodeStats();}
EMSCRIPTEN_KEEPALIVE int rl_asset_size(int ref){try{return FileGetSize(ref);}catch(const std::exception& e){runtimeError=e.what();return -1;}}
EMSCRIPTEN_KEEPALIVE const void* rl_asset_data(int ref){try{return FileGetDataPtr(ref);}catch(const std::exception& e){runtimeError=e.what();return nullptr;}}
EMSCRIPTEN_KEEPALIVE int rl_package_catalog(const int* cars,int nc,const int* maps,int nm){try{
    if(nc<1||nc>64||nm<1||nm>128)throw std::runtime_error("Package catalog limit exceeded");std::vector<std::string> c,m;
    for(int i=0;i<nc;i++){if(cars[i]<0||cars[i]>=gFileTableSize)throw std::runtime_error("Invalid car reference");c.push_back(FileGetName(cars[i]));PortableValidateVehicleDefinition(c.back().c_str());}
    for(int i=0;i<nm;i++){if(maps[i]<0||maps[i]>=gFileTableSize)throw std::runtime_error("Invalid map reference");m.push_back(FileGetName(maps[i]));}
    redline::menus::Catalog(c,m);return 1;}catch(const std::exception& e){runtimeError=e.what();return 0;}}
EMSCRIPTEN_KEEPALIVE int rl_environment_catalog(const int* refs,int count){try{if(count<1||count>64)throw std::runtime_error("Invalid environment count");std::vector<std::string> names;for(int i=0;i<count;i++){if(refs[i]<0||refs[i]>=gFileTableSize)throw std::runtime_error("Invalid environment ref");names.push_back(FileGetName(refs[i]));}redline::menus::EnvironmentCatalog(names);selectedEnvironment=0;return 1;}catch(const std::exception& e){runtimeError=e.what();return 0;}}
EMSCRIPTEN_KEEPALIVE int rl_environment_select(int index){if(driveRunning||index<0||index>=int(redline::menus::Environments().size()))return 0;selectedEnvironment=index;return 1;}
EMSCRIPTEN_KEEPALIVE void rl_last_draw_light_ref(int ref,int flags){if(!draws.empty()){draws.back().lightRef=ref;draws.back().lightFlags=flags;}}
EMSCRIPTEN_KEEPALIVE void rl_bind_environment_light(int base,int flags,int ref,int texture){if(base>=0&&ref>=0&&texture>=0&&texture<int(textures.size()))environmentLights[{base,flags}]={ref,texture};}
EMSCRIPTEN_KEEPALIVE const int* rl_environment_light_binding(int base,int flags){static int out[2];auto it=environmentLights.find({base,flags});out[0]=it==environmentLights.end()?-1:it->second.ref;out[1]=it==environmentLights.end()?-1:it->second.texture;return out;}
EMSCRIPTEN_KEEPALIVE void rl_bind_sky_ref(int ref,int texture){if(ref>=0&&texture>=0&&texture<int(textures.size()))skyRenderer.bindings[ref]=texture;}
EMSCRIPTEN_KEEPALIVE const char* rl_environment_name(){return gEnvironment?gEnvironment->name:"";}
EMSCRIPTEN_KEEPALIVE int rl_environment_sky_ref(int face){return face>=0&&face<6?skyRenderer.ref(face):-1;}
EMSCRIPTEN_KEEPALIVE int rl_environment_ref(){return gEnvironment?FileGetReference(const_cast<char*>(redline::menus::Environments()[selectedEnvironment].c_str())):-1;}
EMSCRIPTEN_KEEPALIVE int rl_environment_surfaces(){return gEnvironment?gEnvironment->surfaceTypes:-1;}
EMSCRIPTEN_KEEPALIVE int rl_visible_track_draw_count(){return int(std::count_if(draws.begin(),draws.end(),[](const Draw& d){return d.scene==100&&d.track==selectedTrack&&(!d.envFlags||(gEnvironment&&(d.envFlags&gEnvironment->envFlags)));}));}
EMSCRIPTEN_KEEPALIVE const int* rl_weather_stats(){static int out[8];const auto& p=PortableParticles();out[0]=int(std::count_if(p.begin(),p.end(),[](const auto& p){return p.environmental;}));out[1]=int(PortableScreenParticles().size());out[2]=PortableLightning();out[3]=weatherLights.cones;out[4]=weatherLights.dots;out[5]=weatherLights.reflections;out[6]=weatherLights.screenDrops;out[7]=gFrameCount;return out;}
EMSCRIPTEN_KEEPALIVE void rl_headlights_enable(int on){weatherLights.enabled=on!=0;}
EMSCRIPTEN_KEEPALIVE void rl_driver_enable(int on){driverEnabled=on!=0;}
EMSCRIPTEN_KEEPALIVE const unsigned* rl_driver_stats(){return driverStats;}
EMSCRIPTEN_KEEPALIVE int rl_environment_flags(){return gEnvironment?gEnvironment->envFlags:0;}
EMSCRIPTEN_KEEPALIVE void rl_last_draw_env_flags(int flags){if(!draws.empty())draws.back().envFlags=flags;}
EMSCRIPTEN_KEEPALIVE void rl_last_draw_race_only(int on){if(!draws.empty())draws.back().raceOnly=on!=0;}
EMSCRIPTEN_KEEPALIVE void rl_gpu_finish(){glFinish();}
EMSCRIPTEN_KEEPALIVE const char* rl_runtime_error(){return runtimeError.c_str();}
EMSCRIPTEN_KEEPALIVE unsigned rl_definition_count(){return runtimeDefinitions?runtimeDefinitions:PortableParsedCount();}
EMSCRIPTEN_KEEPALIVE int rl_asset_count(){return gFileTableSize;}
EMSCRIPTEN_KEEPALIVE unsigned rl_definition_warnings(){return PortableDefinitionWarnings();}
EMSCRIPTEN_KEEPALIVE float rl_car_value(int car,int property){
    const auto& names=redline::menus::Cars();
    if(car<0||car>=int(names.size()))return -1;
    try{
        auto* c=static_cast<tCarDefinition*>(FileGetParsedDataPtr(FileGetReference(const_cast<char*>(names[car].c_str())),kParserTypeCarDesc,sizeof(tCarDefinition)));
        switch(property){case 0:return c->mass;case 1:return c->power;case 2:return c->torque;case 3:return float(c->numWheels);case 4:return float(c->noDriverModel);default:return -1;}
    }catch(const std::exception& e){runtimeError=e.what();return -1;}
}
EMSCRIPTEN_KEEPALIVE int rl_race_start_grid(const int* grid,int count,int laps,int demo,int reverse,int mode=0){
    if(backgroundLive)stopBackground();
    const auto& names=redline::menus::Cars();
    if(!grid||count<1||count>kMaxPlayers||reverse<0||reverse>1||mode<0||mode>3){runtimeError="Invalid race grid";return 0;}
    for(int i=0;i<count;i++){int car=grid[i*2],color=grid[i*2+1];if(car<0||car>=int(names.size())||color<0){runtimeError="Invalid grid car";return 0;}auto* c=static_cast<tCarDefinition*>(FileGetParsedDataPtr(FileGetReference(const_cast<char*>(names[car].c_str())),kParserTypeCarDesc,sizeof(tCarDefinition)));if(color>=std::max(c->numColors,1)){runtimeError="Invalid grid paint";return 0;}}
    for(int i=0;i<count;i++){driveCars[i]=grid[i*2];drivePaint[i]=grid[i*2+1];}
    draws.erase(std::remove_if(draws.begin(),draws.end(),[](const Draw& d){return d.actor>=0;}),draws.end());
    try{
        std::vector<const char*> opponents;for(int i=1;i<count;i++)opponents.push_back(names[driveCars[i]].c_str());
        PortableStartGrid(names[driveCars[0]].c_str(),trackNames[selectedTrack].c_str(),12345,laps,opponents.data(),int(opponents.size()),demo!=0,reverse!=0,redline::menus::Environments()[selectedEnvironment].c_str(),mode);
        redline::ui::Reset();originalUI.triangles=originalUI.missing=0;
        for(int i=0;i<PortablePlayerCount();i++){auto* p=static_cast<tCarPhysics*>(PortableRaceCar(i)->physics);p->color=drivePaint[i];}

        size_t originals=draws.size();
        for(int actor=0;actor<PortablePlayerCount();actor++)for(size_t i=0;i<originals;i++)if(draws[i].scene==paintScene(driveCars[actor],drivePaint[actor])){
            Draw instance=draws[i];instance.actor=actor;draws.push_back(instance);
        }
        for(int actor=0;actor<PortablePlayerCount();actor++)addDriverArms(actor);
        if(laps==-1)for(size_t i=0;i<originals;i++)if(draws[i].scene==paintScene(driveCars[0],drivePaint[0])){Draw instance=draws[i];instance.actor=kMaxPlayers;draws.push_back(instance);}
        driveRunning=true;drivePaused=driveFault=false;driveClock.reset();lastDriveTime=0;runtimeError.clear();return 1;
    }catch(const std::exception& e){driveRunning=false;PortableStopVehicle();draws.erase(std::remove_if(draws.begin(),draws.end(),[](const Draw& d){return d.actor>=0;}),draws.end());runtimeError=e.what();return 0;}
}
EMSCRIPTEN_KEEPALIVE int rl_race_start_direction(int car,int laps,int opponent,int demo,int reverse){if(opponent< -1){runtimeError="Invalid opponent";return 0;}int grid[]={car,drivePaint[0],opponent,drivePaint[1]};return rl_race_start_grid(grid,opponent<0?1:2,laps,demo,reverse);}
EMSCRIPTEN_KEEPALIVE int rl_replay_start(){try{const auto& info=PortablePendingReplay();auto& cars=redline::menus::Cars();int car=-1;for(int i=0;i<int(cars.size());i++)if(FileGetReference(const_cast<char*>(cars[i].c_str()))==info.playerCars[0])car=i;auto* map=static_cast<tMapInfo*>(FileGetParsedDataPtr(info.map,kParserTypeMapInfoDesc,sizeof(tMapInfo)));int grid[]={car,drivePaint[0]};if(!rl_race_start_grid(grid,1,info.numLaps,0,bool(info.reverse)^bool(map->reverse),info.arcade))return 0;PortableReplayActivate();return 1;}catch(const std::exception& e){driveRunning=false;PortableStopVehicle();draws.erase(std::remove_if(draws.begin(),draws.end(),[](const Draw& d){return d.actor>=0;}),draws.end());runtimeError=e.what();return 0;}}
EMSCRIPTEN_KEEPALIVE void rl_ghost_clear(){PortableClearGhost();}
EMSCRIPTEN_KEEPALIVE int rl_ghost_generation(){return PortableGhostGeneration();}
EMSCRIPTEN_KEEPALIVE int rl_ghost_frames(){return PortableGhostFrames();}
EMSCRIPTEN_KEEPALIVE int rl_ghost_visible(){return PortableGhost()!=nullptr;}
EMSCRIPTEN_KEEPALIVE const uint8_t* rl_ghost_bytes(){return PortableGhostBytes();}
EMSCRIPTEN_KEEPALIVE int rl_ghost_size(){return int(PortableGhostSize());}
EMSCRIPTEN_KEEPALIVE int rl_ghost_import(const uint8_t* p,int n){try{return n>0&&PortableImportGhost(p,n);}catch(const std::exception& e){runtimeError=e.what();return 0;}}
EMSCRIPTEN_KEEPALIVE int rl_race_start(int car,int laps,int opponent,int demo){return rl_race_start_direction(car,laps,opponent,demo,0);}
EMSCRIPTEN_KEEPALIVE int rl_drive_start(int car,int laps){return rl_race_start(car,laps,-1,0);}
EMSCRIPTEN_KEEPALIVE void rl_drive_stop(){
    if(backgroundLive){stopBackground();return;}
    redline::menus::CaptureRace();PortableRememberBackground();driveRunning=drivePaused=driveFault=false;driveClock.reset();lastDriveTime=0;PortableStopVehicle();
    draws.erase(std::remove_if(draws.begin(),draws.end(),[](const Draw& d){return d.actor>=0;}),draws.end());
}
EMSCRIPTEN_KEEPALIVE int rl_select_track(int track){
    if(track<0||track>=int(trackNames.size())){runtimeError="Invalid track selection";return -1;}
    try{
        // Open first: backend rolls back on failure, preserving a paused race.
        PortableOpenRoadWorld(trackNames[track].c_str(),redline::menus::Environments()[selectedEnvironment].c_str());
        auto* chosenMapEnv=gMapEnv;rl_drive_stop();gMapEnv=chosenMapEnv;selectedTrack=track;runtimeError.clear();return PortableRoadSegmentCount();
    }catch(const std::exception& e){runtimeError=e.what();return -1;}
}
EMSCRIPTEN_KEEPALIVE int rl_track_count(){return int(trackNames.size());}
EMSCRIPTEN_KEEPALIVE const char* rl_track_source(int track){return track>=0&&track<rl_track_count()?trackNames[track].c_str():"";}
EMSCRIPTEN_KEEPALIVE int rl_track_draw_count(int track){
    if(track<0||track>=rl_track_count())return 0;
    return int(std::count_if(draws.begin(),draws.end(),[&](const Draw& d){return d.scene==100&&d.track==track&&d.actor<0;}));
}
EMSCRIPTEN_KEEPALIVE int rl_selected_track(){return selectedTrack;}
EMSCRIPTEN_KEEPALIVE void rl_last_draw_track(int track){if(!draws.empty())draws.back().track=track;}
EMSCRIPTEN_KEEPALIVE void rl_remove_track_draws(int track){
    if(track<0||track>=rl_track_count())return;
    draws.erase(std::remove_if(draws.begin(),draws.end(),[&](const Draw& d){return d.scene==100&&d.track==track&&d.actor<0;}),draws.end());
}
EMSCRIPTEN_KEEPALIVE const float* rl_player_state(int actor){
 static float out[9];auto* e=PortableRaceCar(actor);if(!e)return nullptr;auto* p=static_cast<tCarPhysics*>(e->physics);auto race=PortableVehicleRace(actor);float values[]={e->pos.x,e->pos.y,e->pos.z,(~e->velo)*3.6f,float(driveCars[actor]),float(p->color),float(race.position),float(race.finished),float(e->controlType)};std::copy(values,values+9,out);return out;
}
EMSCRIPTEN_KEEPALIVE int rl_race_draw_count(int actor){
    if(actor<0||actor>=kMaxPlayers)return 0;
    return int(std::count_if(draws.begin(),draws.end(),[&](const Draw& d){return d.actor==actor;}));
}
EMSCRIPTEN_KEEPALIVE void rl_control_buttons(unsigned mask){PortableSetControlButtons(mask);}
EMSCRIPTEN_KEEPALIVE int rl_control_button(int id){return GetButtonInput(id);}
EMSCRIPTEN_KEEPALIVE void rl_control_clear(){PortableClearControlInput();for(int i=1;i<kInterfaceNumKeys;i++)redline::ui::Held(i,false);}
EMSCRIPTEN_KEEPALIVE int rl_control_axes(float steer,float combined,float gas,float brake,int separate){return PortableSetControlAxes(steer,combined,gas,brake,separate!=0);}
EMSCRIPTEN_KEEPALIVE void rl_interface_held(int key,int down){redline::ui::Held(key,down!=0);}
EMSCRIPTEN_KEEPALIVE int rl_game_mode(){return gGameInfo?gGameInfo->arcade:0;}
EMSCRIPTEN_KEEPALIVE void rl_transmission(int automatic){PortableSetTransmission(automatic!=0);}
EMSCRIPTEN_KEEPALIVE void rl_original_camera(int enabled){originalCamera=enabled!=0;}
EMSCRIPTEN_KEEPALIVE const float* rl_control_state(){static float out[12];auto* e=PortableVehicle();if(!e)return nullptr;auto* p=static_cast<tCarPhysics*>(e->physics);float v[]={float(gConfig->automatic),float(p->gear),p->throttle,p->clutch,float(p->lightFlags),float(gAxisSteering),float(gAxisThrottleBrake),float(gCameraMode),float(gCameraReverse),float(gReplayViewedEntityID),GetAxisInput(kInputThrottleAxis),GetAxisInput(kInputBrakeAxis)};std::copy(v,v+12,out);return out;}
EMSCRIPTEN_KEEPALIVE const char* rl_horn_sample(int actor){auto* e=PortableRaceCar(actor);if(!e)return "";int ref=static_cast<tCarPhysics*>(e->physics)->car.hornSample;if(ref<=0)ref=FileGetReference("horn.wav");return ref>=0?FileGetName(ref):"";}
EMSCRIPTEN_KEEPALIVE float rl_horn_pitch(int actor){auto* e=PortableRaceCar(actor);return e?static_cast<tCarPhysics*>(e->physics)->car.hornPitch+1:1;}
EMSCRIPTEN_KEEPALIVE int rl_light_flags(int actor){auto* e=PortableRaceCar(actor);return e?static_cast<tCarPhysics*>(e->physics)->lightFlags:0;}
EMSCRIPTEN_KEEPALIVE void rl_drive_input(int mask){PortableSetVehicleInput({bool(mask&1),bool(mask&2),bool(mask&4),bool(mask&8),bool(mask&16),bool(mask&32)});}
EMSCRIPTEN_KEEPALIVE void rl_drive_pause(int paused){drivePaused=paused;gPaused=paused;driveClock.suspend();lastDriveTime=0;}
EMSCRIPTEN_KEEPALIVE const char* rl_drive_fault(){return driveFault?runtimeError.c_str():"";}
EMSCRIPTEN_KEEPALIVE const float* rl_drive_state(){
    auto* e=PortableVehicle();if(!e)return nullptr;auto* p=static_cast<tCarPhysics*>(e->physics);int contact=0;
    for(int i=0;i<p->car.numWheels;i++)contact+=bool(p->wheels[i].onGround);
    float v[]={e->pos.x,e->pos.y,e->pos.z,(~e->velo)*3.6f,p->rpm,float(p->gear),float(gFrameCount),float(contact),p->brake,p->throttle,p->steering,float(drivePaused),std::max(0.f,float(kStartGameDelaySeconds)-float(gFrameCount)/float(kFPS)),float(driveClock.droppedSeconds())};
    std::copy(v,v+14,driveResult);return driveResult;
}
EMSCRIPTEN_KEEPALIVE void rl_bind_particle(const char* name,int texture){int ref=FileGetReference(const_cast<char*>(name));if(ref>=0&&texture>=0&&texture<int(textures.size()))particleTextures[ref]=texture;}
EMSCRIPTEN_KEEPALIVE void rl_shadows_enable(int enabled){shadowsEnabled=enabled!=0;}
EMSCRIPTEN_KEEPALIVE void rl_lighting_enable(int enabled){lightingEnabled=enabled!=0;}
EMSCRIPTEN_KEEPALIVE void rl_tracks_enable(int enabled){PortableTracksEnable(enabled!=0);}
EMSCRIPTEN_KEEPALIVE int rl_skid_count(){return int(PortableTracks().size());}
EMSCRIPTEN_KEEPALIVE int rl_shadow_count(){return activeScene==101&&driveRunning?int(groundEffects.shadowCount):0;}
EMSCRIPTEN_KEEPALIVE int rl_skid_draw_count(){return activeScene==101&&driveRunning?int(groundEffects.trackCount):0;}
EMSCRIPTEN_KEEPALIVE void rl_background_stop(){stopBackground();}
EMSCRIPTEN_KEEPALIVE unsigned rl_menu_rng_fingerprint(){auto s=PortableRandomSave();unsigned h=s.index;for(auto v:s.words)h=(h^v)*16777619u;return h;}
EMSCRIPTEN_KEEPALIVE int rl_background_active(){return backgroundLive;}
EMSCRIPTEN_KEEPALIVE int rl_background_frame(){return backgroundFrame;}
EMSCRIPTEN_KEEPALIVE int rl_background_length(){return PortableBackgroundFrames();}
EMSCRIPTEN_KEEPALIVE int rl_menu_open(){if(redline::menus::Running()||menusScheduled)return 0;menusClosed=false;menusScheduled=true;menuError.clear();redline::menus::SetYield(menuYield);redline::menus::SetClock(menuClock);if(!menusInitialized){redline::menus::Init();menusInitialized=true;}emscripten_async_call(runMenus,nullptr,0);return 1;}
EMSCRIPTEN_KEEPALIVE int rl_menu_status(){return !menuError.empty()?-1:redline::menus::InRace()?2:(redline::menus::Running()||menusScheduled)?1:0;}
EMSCRIPTEN_KEEPALIVE const char* rl_menu_error(){return menuError.c_str();}
EMSCRIPTEN_KEEPALIVE const char* rl_menu_title(){return redline::menus::Title().c_str();}
EMSCRIPTEN_KEEPALIVE int rl_menu_selection(){return redline::menus::Selection();}
EMSCRIPTEN_KEEPALIVE const int* rl_menu_grid(){return redline::menus::Grid();}
EMSCRIPTEN_KEEPALIVE const int* rl_menu_request(){static int out[11];const auto& q=redline::menus::Pending();int values[]={q.kind,q.id,q.car,q.color,q.opponent,q.opponentColor,q.track,q.laps,q.reverse,q.environment,q.mode};std::copy(values,values+11,out);return out;}
EMSCRIPTEN_KEEPALIVE void rl_menu_ack(int id,int success){redline::menus::Acknowledge(id,success!=0);}
EMSCRIPTEN_KEEPALIVE const int* rl_menu_input_trace(){return redline::menus::InputTrace();}
EMSCRIPTEN_KEEPALIVE void rl_menu_input(int key,int character,int down){redline::menus::Inject(key,char(character),down!=0);}
EMSCRIPTEN_KEEPALIVE void rl_menu_blur(int hidden){redline::menus::Blur(hidden!=0);}
EMSCRIPTEN_KEEPALIVE void rl_menu_race_end(){redline::menus::RaceEnded();}
EMSCRIPTEN_KEEPALIVE const int* rl_bindings(){if(!menusInitialized){redline::menus::Init();menusInitialized=true;}return redline::menus::Bindings();}
EMSCRIPTEN_KEEPALIVE const char* rl_binding_name(int action){return redline::menus::BindingName(action);}
EMSCRIPTEN_KEEPALIVE int rl_binding_set(int action,int key,const char* name,int pad){return redline::menus::SetBinding(action,key,name,pad);}
EMSCRIPTEN_KEEPALIVE void rl_binding_capture(int action,const char* code){redline::menus::CaptureBinding(action,code);}
EMSCRIPTEN_KEEPALIVE const int* rl_menu_progress(){return redline::menus::Progress();}
EMSCRIPTEN_KEEPALIVE int rl_menu_restore_progress(const int* data,int count){return redline::menus::RestoreProgress(data,count);}
EMSCRIPTEN_KEEPALIVE int rl_session_kind(){return gReplay?3:gGameInfo?(gGameInfo->maxTime>0?2:gGameInfo->numLaps==-1?1:0):0;}
EMSCRIPTEN_KEEPALIVE void rl_local_record(int frames){gLocalRecord=std::max(0,frames);}
EMSCRIPTEN_KEEPALIVE void rl_menu_apply(){redline::menus::ApplyRaceOptions();}
EMSCRIPTEN_KEEPALIVE float rl_menu_pref(int index){return redline::menus::Preference(index);}
EMSCRIPTEN_KEEPALIVE void rl_menu_set_pref(int index,float value){redline::menus::Preference(index,value);}
EMSCRIPTEN_KEEPALIVE int rl_race_colors(int human,int opponent){if(human<0||human>4||opponent<0||opponent>4)return 0;drivePaint[0]=human;drivePaint[1]=opponent;return 1;}
EMSCRIPTEN_KEEPALIVE int rl_ui_menu_mode(){return gInputEscMode;}
EMSCRIPTEN_KEEPALIVE int rl_ui_key(int key,int down){int action=redline::ui::Key(key,down!=0);drivePaused=gPaused;driveClock.suspend();lastDriveTime=0;return action;}
EMSCRIPTEN_KEEPALIVE int rl_ui_batch_count(){return int(redline::ui::DrawFrame().batches.size());}
EMSCRIPTEN_KEEPALIVE const char* rl_ui_texture(int index){const auto& batches=redline::ui::DrawFrame().batches;return index>=0&&index<int(batches.size())&&batches[index].texture>=0?FileGetName(batches[index].texture):"";}
EMSCRIPTEN_KEEPALIVE int rl_ui_message_count(){return driveRunning||redline::menus::Active()?int(redline::ui::Messages().size()):0;}
EMSCRIPTEN_KEEPALIVE const char* rl_ui_message(int index){const auto& messages=redline::ui::Messages();return index>=0&&index<int(messages.size())?messages[index].c_str():"";}
EMSCRIPTEN_KEEPALIVE int rl_ui_triangles(){return driveRunning||redline::menus::Active()?int(originalUI.triangles):0;}
EMSCRIPTEN_KEEPALIVE int rl_ui_missing(){return int(originalUI.missing);}
EMSCRIPTEN_KEEPALIVE void rl_bind_ui(const char* name,int texture,int w,int h){int ref=FileGetReference(const_cast<char*>(name));if(ref>=0&&texture>=0&&texture<int(textures.size())){originalUI.bindings[ref]=texture;redline::ui::BindTextureSize(ref,w,h);}}
EMSCRIPTEN_KEEPALIVE int rl_particle_count(){return int(PortableParticles().size());}
EMSCRIPTEN_KEEPALIVE void rl_particles_enable(int enabled){PortableParticlesEnable(enabled!=0);}
EMSCRIPTEN_KEEPALIVE const float* rl_hud_state(){
    static float out[9];auto* e=PortableVehicle();if(!e)return nullptr;auto& p=*static_cast<tCarPhysics*>(e->physics);auto* opp=PortableRaceCar(1);
    float v[]={p.car.maxRPM,p.damage/kFatalDamage,MatrixGetZVector(e->dir)->x,MatrixGetZVector(e->dir)->z,opp?opp->pos.x:0.f,opp?opp->pos.z:0.f,float(opp!=nullptr),p.throttle,p.brake};std::copy(v,v+9,out);return out;
}
EMSCRIPTEN_KEEPALIVE const float* rl_audio_state(int actor){
    static float out[17];auto* e=PortableRaceCar(actor);if(!e||!gSurfaceTypes)return nullptr;const auto& p=*static_cast<tCarPhysics*>(e->physics);const auto& c=p.car;
    float rpm=(p.rpm-c.jerkRPM)/(c.maxRPM-c.jerkRPM),slide=0;
    for(int i=0;i<c.numWheels;i++){int s=p.wheels[i].surfaceType;if(s>=0&&s<gSurfaceTypes->numTypes&&gSurfaceTypes->types[s].soundEnable)slide+=p.wheels[i].slipVelo/c.numWheels;}
    int surface=p.wheels[0].surfaceType;if(surface<0||surface>=gSurfaceTypes->numTypes||!gSurfaceTypes->types[surface].soundEnable)slide=0;bool echo=surface>=0&&surface<gSurfaceTypes->numTypes&&gSurfaceTypes->types[surface].soundEcho;
    float v[]={1.5f*(c.zeroRPMSoundGain+rpm*(c.fullRPMSoundGain-c.zeroRPMSoundGain))*(c.zeroThrottleSoundGain+p.throttle*(c.fullThrottleSoundGain-c.zeroThrottleSoundGain)),
        (c.zeroRPMSoundPitch+rpm*(c.fullRPMSoundPitch-c.zeroRPMSoundPitch))*(c.zeroThrottleSoundPitch+p.throttle*(c.fullThrottleSoundPitch-c.zeroThrottleSoundPitch)),
        std::clamp((slide-.9f)/3.1f,0.f,1.f)*2,.85f+.4f*std::clamp((slide-1.2f)/13.8f,0.f,1.f),
        std::min((~e->velo)/60.f,1.f)*2.5f,1.f+.6f*std::min((~e->velo)/100.f,1.f),float(echo),e->pos.x,e->pos.y,e->pos.z,float(actor==0),soundEye.x,soundEye.y,soundEye.z,soundRight.x,soundRight.y,soundRight.z};
    for(int i=0;i<17;i++)out[i]=std::isfinite(v[i])?v[i]:0;return out;
}
EMSCRIPTEN_KEEPALIVE const char* rl_skid_sound(int actor){
    auto* e=PortableRaceCar(actor);if(!e||!gSurfaceTypes)return "";const auto& p=*static_cast<tCarPhysics*>(e->physics);int surface=p.wheels[0].surfaceType;
    if(surface<0||surface>=gSurfaceTypes->numTypes)return "";int ref=gSurfaceTypes->types[surface].skidSound;return ref>=0?FileGetName(ref):"";
}
EMSCRIPTEN_KEEPALIVE int rl_sound_event_count(){return int(PortableSoundEvents().size());}
EMSCRIPTEN_KEEPALIVE const char* rl_sound_event_name(int index){const auto& q=PortableSoundEvents();return index>=0&&index<int(q.size())?FileGetName(q[index].reference):"";}
EMSCRIPTEN_KEEPALIVE int rl_sound_event_actor(int index){const auto& q=PortableSoundEvents();return index>=0&&index<int(q.size())?q[index].actor:0;}
EMSCRIPTEN_KEEPALIVE float rl_sound_event_volume(int index){const auto& q=PortableSoundEvents();return index>=0&&index<int(q.size())?q[index].volume:0;}
EMSCRIPTEN_KEEPALIVE void rl_sound_events_clear(){PortableClearSoundEvents();}
EMSCRIPTEN_KEEPALIVE int rl_record_lap_frames(int lap){return PortableRecordLapFrames(lap);}
EMSCRIPTEN_KEEPALIVE const float* rl_race_state(){
    if(!PortableVehicle())return nullptr;auto r=PortableVehicleRace();
    auto* opponent=PortableRaceCar(1);auto other=PortableVehicleRace(1);
    float v[]={float(r.lap),float(r.target),float(r.completed),float(r.checkPoint),float(r.finished),float(r.disqualified),r.elapsed,r.current,r.last,r.best,float(PortableSolidCount()),float(kNumCheckPoints),
        float(r.players),float(r.position),float(r.winner),float(PortableVehicle()->controlType==kControlTypeAIInput),opponent?(~opponent->velo)*3.6f:0.f,float(other.finished),float(other.lap),float(PortableRoadRecoveryCount()),float(r.reverse)};
    std::copy(v,v+21,raceResult);return raceResult;
}
EMSCRIPTEN_KEEPALIVE void rl_last_draw_map(int index){if(!draws.empty())draws.back().mapObject=index;}
EMSCRIPTEN_KEEPALIVE void rl_last_draw_part(int part){if(!draws.empty()&&part>=-4&&part<kMaxWheels)draws.back().part=part;}
EMSCRIPTEN_KEEPALIVE int rl_open_road_world(){
    try{PortableOpenRoadWorld(trackNames[selectedTrack].c_str(),redline::menus::Environments()[selectedEnvironment].c_str());runtimeError.clear();return PortableRoadSegmentCount();}
    catch(const std::exception& e){runtimeError=e.what();return -1;}
}
EMSCRIPTEN_KEEPALIVE const float* rl_road_probe(float sample){
    try{
        if(!gMapInfo)throw std::runtime_error("Road world not loaded");
        auto* data=PortableRoadData(gMapInfo->road);
        if(!std::isfinite(sample)||sample<0||sample>=data->roadSize-2)throw std::runtime_error("Invalid road probe index");
        int index=int(sample);float part=sample-index;
        tVector3 point=data->road[index].pos+(data->road[index+1].pos-data->road[index].pos)*part+Vector(0,3,0);
        int hit=RoadGetRoadSegment(point,index);
        if(hit<0)throw std::runtime_error("Probe is outside the road contact region");
        index=hit;
        int surface=-1;float bump=0;tVector3 normal{};
        float clearance=RoadGetYValue(point,&index,&normal,&surface,&bump);
        if(!std::isfinite(clearance)||normal.y<.01f)throw std::runtime_error("Probe did not find an upward ground surface");
        float values[]={point.x,point.y-clearance,point.z,normal.x,normal.y,normal.z,clearance,bump,float(surface),float(index)};
        std::copy(values,values+10,probeResult);
        if(probeDraw<draws.size()){
            auto& d=draws[probeDraw];MatrixIdentity(d.model);MatrixTranslate(d.model,values[0],values[1],values[2]);d.scene=100;
        }
        runtimeError.clear();return probeResult;
    }catch(const std::exception& e){runtimeError=e.what();return nullptr;}
}
EMSCRIPTEN_KEEPALIVE int rl_init() {
    EmscriptenWebGLContextAttributes attr;emscripten_webgl_init_context_attributes(&attr);
    attr.majorVersion=2;attr.depth=true;attr.stencil=true;attr.alpha=false;
    auto context=emscripten_webgl_create_context("#canvas",&attr);
    if(context<=0)return 0;emscripten_webgl_make_context_current(context);
    const char* vs=R"(#version 300 es
precision highp float;
layout(location=0) in vec3 position;layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;layout(location=3) in vec2 uv2;
uniform mat4 model,view,projection;uniform mat3 normalMatrix;
out vec3 n;out vec2 texcoord;out vec2 lightcoord;out float depth;
void main(){vec4 p=view*model*vec4(position,1);depth=-p.z;gl_Position=projection*p;
n=normalMatrix*normal;texcoord=uv;lightcoord=uv2;})";
    const char* fs=R"(#version 300 es
precision highp float;
in vec3 n;in vec2 texcoord;in vec2 lightcoord;in float depth;
uniform sampler2D diffuseMap,lightMap;uniform int flags,phase;uniform float fogDensity,solidAlpha;
uniform bool environmentLighting,authoredFog;uniform vec3 sunDirection,ambientLight,sunLight,fogColor;uniform vec2 fogRange;
out vec4 color;
void main(){vec4 c=texture(diffuseMap,texcoord);
if(phase!=3&&(flags&16)!=0&&c.a<=0.5)discard;
// Exact complement between the depth-writing solid core and blended fringe.
if(phase==1&&c.a<solidAlpha)discard;
if(phase==2&&(c.a<=0.0||c.a>=solidAlpha))discard;
vec3 illumination=vec3(1.0);
if((flags&2048)==0){
    vec3 normal=normalize(n);if((flags&1)!=0&&!gl_FrontFacing)normal=-normal;
    illumination=environmentLighting?ambientLight+sunLight*max(dot(normal,sunDirection),0.0):vec3(0.55+0.45*abs(dot(normalize(n),normalize(vec3(.4,.8,.5)))));
}
vec3 rgb=c.rgb*(phase==3?vec3(1):texture(lightMap,lightcoord).rgb)*illumination;

if((flags&16777216)!=0)rgb=vec3(.1,.95,.7);
float fog=authoredFog?clamp((depth-fogRange.x)/(fogRange.y-fogRange.x),0.0,1.0):1.0-exp(-max(depth,0.0)*fogDensity);rgb=mix(rgb,fogColor,fog);
color=vec4(rgb,phase==2?c.a:1.0);})";
    GLuint v=shader(GL_VERTEX_SHADER,vs),f=shader(GL_FRAGMENT_SHADER,fs);if(!v||!f)return 0;
    program=glCreateProgram();glAttachShader(program,v);glAttachShader(program,f);glLinkProgram(program);
    glDeleteShader(v);glDeleteShader(f);GLint ok;glGetProgramiv(program,GL_LINK_STATUS,&ok);if(!ok)return 0;
    glUseProgram(program);
    viewLoc=glGetUniformLocation(program,"view");projLoc=glGetUniformLocation(program,"projection");
    modelLoc=glGetUniformLocation(program,"model");normalLoc=glGetUniformLocation(program,"normalMatrix");
    flagsLoc=glGetUniformLocation(program,"flags");phaseLoc=glGetUniformLocation(program,"phase");fogLoc=glGetUniformLocation(program,"fogDensity");fogColorLoc=glGetUniformLocation(program,"fogColor");fogRangeLoc=glGetUniformLocation(program,"fogRange");authoredFogLoc=glGetUniformLocation(program,"authoredFog");
    environmentLightingLoc=glGetUniformLocation(program,"environmentLighting");sunDirectionLoc=glGetUniformLocation(program,"sunDirection");
    ambientLightLoc=glGetUniformLocation(program,"ambientLight");sunLightLoc=glGetUniformLocation(program,"sunLight");
    glUniform1f(glGetUniformLocation(program,"solidAlpha"),redline::kSolidAlpha);
    glUniform1i(glGetUniformLocation(program,"diffuseMap"),0);glUniform1i(glGetUniformLocation(program,"lightMap"),1);
    glGenTextures(1,&white);glBindTexture(GL_TEXTURE_2D,white);uint8_t pixel[4]={255,255,255,255};
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,pixel);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glEnable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);
    // A solid debug pin marks the position returned by the real contact query.
    const tVector3 points[]={Vector(0,0,0),Vector(0,1.6f,0),Vector(.45f,.8f,0),Vector(0,.8f,.45f),Vector(-.45f,.8f,0),Vector(0,.8f,-.45f)};
    const int triangles[][3]={{1,2,3},{1,3,4},{1,4,5},{1,5,2},{0,3,2},{0,4,3},{0,5,4},{0,2,5}};
    std::vector<float> pin;
    for(auto& face:triangles)for(int i:face){auto p=points[i];float v[]={p.x,p.y,p.z,0,1,0,0,0,0,0};pin.insert(pin.end(),v,v+10);}
    int mesh=rl_mesh(pin.data(),int(pin.size()/10));float transform[]={0,0,0,0,0,0,1,1,1};
    rl_draw(mesh,0,int(pin.size()/10),-1,-1,16777216|2048|1,-2,transform);probeDraw=draws.size()-1;
    emscripten_set_main_loop([](){render();},0,false);return 1;
}
EMSCRIPTEN_KEEPALIVE const double* rl_texture_load_stats(){return textureLoadStats;}
EMSCRIPTEN_KEEPALIVE int rl_texture_asset(int ref,int forceRGBA){
    GLuint id=0;try{
        auto* p=static_cast<const uint8_t*>(FileGetDataPtr(ref));auto levels=redline::CachedTexture(p,size_t(FileGetSize(ref)));
        bool compressed=!forceRGBA&&redline::UniformCompressedTexture(levels)&&emscripten_webgl_enable_extension(emscripten_webgl_get_current_context(),"WEBGL_compressed_texture_s3tc");
        glGenTextures(1,&id);glBindTexture(GL_TEXTURE_2D,id);
        for(const auto& l:levels){if(l.compressed&&compressed){const double started=emscripten_get_now();glCompressedTexImage2D(GL_TEXTURE_2D,l.level,l.internal,l.width,l.height,0,l.bytes,l.pixels);++textureLoadStats[0];textureLoadStats[3]+=emscripten_get_now()-started;textureLoadStats[4]+=l.bytes;}
            else{const double decodeStarted=emscripten_get_now();auto rgba=redline::TextureRGBA(l);textureLoadStats[2]+=emscripten_get_now()-decodeStarted;const double started=emscripten_get_now();glTexImage2D(GL_TEXTURE_2D,l.level,GL_RGBA,l.width,l.height,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());++textureLoadStats[1];textureLoadStats[3]+=emscripten_get_now()-started;textureLoadStats[4]+=rgba.size();}}
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,int(levels.size()-1));glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        if(glGetError()!=GL_NO_ERROR)throw std::runtime_error("Original texture mip upload failed");textures.push_back(id);runtimeError.clear();return int(textures.size()-1);
    }catch(const std::exception& e){if(id)glDeleteTextures(1,&id);runtimeError=e.what();return -1;}
}
EMSCRIPTEN_KEEPALIVE int rl_texture(int w,int h,const uint8_t* pixels) {
    if(w<1||h<1||w>4096||h>4096)return -1;
    GLuint id;glGenTextures(1,&id);glBindTexture(GL_TEXTURE_2D,id);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    glGenerateMipmap(GL_TEXTURE_2D);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    textures.push_back(id);return int(textures.size()-1);
}
EMSCRIPTEN_KEEPALIVE int rl_mesh(const float* vertices,int count) {
    if(count<=0||count>3000000||count%3)return -1;
    Geometry g;g.vertices=count;g.triangleCenters.reserve(count/3);
    for(int i=0;i<count;i+=3){tVector3 c{};for(int j=0;j<3;j++){const float* v=vertices+(i+j)*10;c=c+Vector(v[0],v[1],v[2])*(1.f/3);}
        if(!std::isfinite(c.x)||!std::isfinite(c.y)||!std::isfinite(c.z))return -1;g.triangleCenters.push_back(c);}
    glGenVertexArrays(1,&g.vao);glBindVertexArray(g.vao);
    glGenBuffers(1,&g.vbo);glBindBuffer(GL_ARRAY_BUFFER,g.vbo);
    glBufferData(GL_ARRAY_BUFFER,size_t(count)*40,vertices,GL_STATIC_DRAW);
    const int sizes[]={3,3,2,2},offsets[]={0,12,24,32};
    for(int i=0;i<4;i++){glEnableVertexAttribArray(i);glVertexAttribPointer(i,sizes[i],GL_FLOAT,GL_FALSE,40,reinterpret_cast<void*>(offsets[i]));}
    meshes.push_back(std::move(g));return int(meshes.size()-1);
}
EMSCRIPTEN_KEEPALIVE int rl_draw(int mesh,int first,int count,int tex,int light,int flags,int scene,const float* transform) {
    if(draws.size()>=262144||mesh<0||mesh>=int(meshes.size())||first<0||count<0||first%3||count%3||first>meshes[mesh].vertices-count||
       tex < -1 || light < -1 || tex>=int(textures.size()) || light>=int(textures.size()))return 0;
    for(int i=0;i<9;i++)if(!std::isfinite(transform[i]))return 0;
    Draw d;d.mesh=mesh;d.first=first;d.count=count;d.texture=tex;d.light=light;d.flags=flags;d.scene=scene;
    tMatrix3 rotation;EulerAnglesToMatrix(Vector(transform[3],transform[4],transform[5])*float(kDegreeRadians),rotation);
    MatrixIdentity(d.model);MatrixMult(d.model,rotation,d.model);
    // Scale basis vectors; normals use inverse scale followed by rotation.
    MatrixCopy(rotation,d.normal);
    for(int i=0;i<3;i++) {
        float scale=transform[6+i];if(!std::isfinite(scale)||std::abs(scale)<1e-8)return 0;
        for(int j=0;j<3;j++){d.model[i][j]*=scale;d.normal[i][j]/=scale;}
    }
    MatrixTranslate(d.model,transform[0],transform[1],transform[2]);draws.push_back(d);return 1;
}
EMSCRIPTEN_KEEPALIVE void rl_camera(int scene,float a,float b,float zoom,float x,float y,float z) {
    if(scene==101)originalCamera=false;
    activeScene=scene;yaw=a;pitch=std::clamp(b,-1.45f,1.45f);distance=std::clamp(zoom,.3f,2000.f);target=Vector(x,y,z);
}
EMSCRIPTEN_KEEPALIVE unsigned rl_frames() {return frames;}
EMSCRIPTEN_KEEPALIVE const unsigned* rl_render_stats(){return renderStats;}
EMSCRIPTEN_KEEPALIVE int rl_gl_error(){return glGetError();}
}
