#include "ui_draw.h"
#include "ui_gl.h"
#include "vehicle_runtime.h"
#include "runtime_assets.h"
#include "screen.h"
#include "text.h"
#include "rendercar.h"
#include "textures.h"
#include "gameframe.h"
#include "gameinitexit.h"
#include "random.h"
#include "controls.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <algorithm>
using namespace redline;
static bool message(const char* needle){for(const auto& text:ui::Messages())if(text.find(needle)!=std::string::npos)return true;return false;}
int main(int argc,char** argv){
    ui::BeginFrame(800,600,0);glTranslatef(0,0,-1);glPushMatrix();glScalef(.5,.5,0);glPushAttrib(GL_CURRENT_BIT);glColor4f(.1,.2,.3,.4);
    glBegin(GL_TRIANGLE_STRIP);glVertex2f(-1,-1);glVertex2f(1,-1);glVertex2f(-1,1);glVertex2f(1,1);glEnd();glPopAttrib();glPopMatrix();
    const auto& f=ui::DrawFrame();assert(f.vertices.size()==6&&f.batches.size()==1);assert(std::abs(f.vertices[0].x+.5f/std::tan(kNormalFOVY/2)/(4.f/3))<1e-5);assert(f.vertices[0].a==.4f&&f.vertices[0].w==1);
    glBegin(GL_TRIANGLES);glVertex2f(0,0);glVertex2f(.1,0);glVertex2f(0,.1);glEnd();assert(ui::DrawFrame().vertices.back().a==1);
    if(argc>1){
        std::ifstream in(argv[1],std::ios::binary);assert(in.good());std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),{});PortableMountAssets(bytes.data(),bytes.size());gFileErrorReporting=false;
        for(const char* car:{"500gt.car","mini.car","diablo.car"}){
            PortableStartVehicle(car);ui::Reset();auto* e=PortableVehicle();auto& p=*static_cast<tCarPhysics*>(e->physics);p.lapCount=1;p.lapTimes[0]=375;gFrameCount=150;
            const auto pos=e->pos,velo=e->velo;float rpm=p.rpm;RandomSeed(33);int expected=RandomInt(0,100000);RandomSeed(33);
            ui::BeginFrame(800,600,.1);ui::Render();assert(message("3"));assert(ui::DrawFrame().vertices.size()>50);
            int tacho=FileGetReference(const_cast<char*>(p.car.maxRPM<=7000?"tacho7k.tif":"tacho10k.tif"));assert(std::any_of(ui::DrawFrame().batches.begin(),ui::DrawFrame().batches.end(),[&](const auto& b){return b.texture==tacho;}));
            gFrameCount=450;ui::BeginFrame(800,600,.2);ui::Render();assert(message("This Lap:")&&message("Lap: 1/3")&&message("Position: 1/1"));
            gPaused=true;for(int i=0;i<10;i++){ui::BeginFrame(800,600,.3+i*.1);ui::Render();}assert(message("Game Paused")&&message("to Continue"));
            assert(e->pos.x==pos.x&&e->pos.y==pos.y&&e->pos.z==pos.z&&e->velo.x==velo.x&&e->velo.y==velo.y&&e->velo.z==velo.z&&p.rpm==rpm);assert(RandomInt(0,100000)==expected);
            gPaused=false;assert(ui::Key(kInterfaceKeyEsc,true)==0&&gInputEscMode==kInputEscModeNormal);ui::Key(kInterfaceKeyEsc,false);
            ui::Key(kInterfaceKeyDown,true);ui::Key(kInterfaceKeyDown,false);assert(gInputEscSelection==0);
            assert(ui::Key(kInterfaceKeyReturn,true)==0&&!gPaused&&gInputEscMode==kInputEscModeNone);ui::Key(kInterfaceKeyReturn,false);
            gPaused=false;p.lapCount=4;p.finishTime=1000;p.lapTimes[1]=575;p.lapTimes[2]=775;p.lapTimes[3]=1000;gFrameCount=1001;
            for(int i=0;i<10;i++){ui::BeginFrame(800,600,1.3+i*.1);ui::Render();}assert(message("Best Laps:")&&message("Best Drivers:")&&message("1st Place!")&&message("Hit esc to exit."));
            ui::Reset();ui::BeginFrame(800,600,2.4);TextPrintfToBufferFormatedColored(Vector(0,0),.03,kTextAlignLeft,1,1,1,1,"A\255#r\255B\255whitedot.pct\255C");TextPrintBuffer(1,true);assert(ui::DrawFrame().vertices.size()==24);
            ui::BeginFrame(800,600,2.5);TextClearBufferFading();std::string longText(4000,'A');TextPrintfToBufferFormated(Vector(0,0),.03,kTextAlignLeft,"%s",longText.c_str());TextPrintBuffer(1,true);assert(ui::Messages()[0].size()==511);
            for(const auto& v:ui::DrawFrame().vertices)assert(std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.w));
        }
        PortableStopVehicle();PortableUnmountAssets();
    }
    std::puts("PASS: original UI matrices/strip conversion, glyphs/icons, stock gauge choice, countdown/race/pause/results text and read-only physics/RNG");
}
