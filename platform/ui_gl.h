#pragma once
// Narrow capture adapter for original 2D UI files only. Not a game-wide GL emulator.
#include "gl_types.h"
#include "ui_draw.h"
#define GL_TRIANGLES 0x0004
#define GL_TRIANGLE_STRIP 0x0005
#define GL_TEXTURE_2D 0x0de1
#define GL_DEPTH_TEST 0x0b71
#define GL_LIGHTING 0x0b50
#define GL_BLEND 0x0be2
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_CLAMP 0x2900
#define GL_CLAMP_TO_EDGE 0x812f
#define GL_REPEAT 0x2901
#define GL_TEXTURE_WIDTH 0x1000
#define GL_TEXTURE_HEIGHT 0x1001
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_LINEAR 0x2601
#define GL_LINEAR_MIPMAP_LINEAR 0x2703
#define GL_SRC_ALPHA 0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_CONSTANT_ALPHA 0x8003
#define GL_ONE_MINUS_CONSTANT_ALPHA 0x8004
#define GL_DEPTH_BUFFER_BIT 0x00000100
#define GL_LIGHTING_BIT 0x00000040
#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_TEXTURE_BIT 0x00040000
#define GL_CURRENT_BIT 0x00000001
#define GL_FALSE false
#define glPushMatrix redline::ui::PushMatrix
#define glPopMatrix redline::ui::PopMatrix
#define glLoadIdentity redline::ui::LoadIdentity
#define glTranslatef redline::ui::Translate
#define glScalef redline::ui::Scale
#define glPushAttrib redline::ui::PushAttrib
#define glPopAttrib redline::ui::PopAttrib
#define glEnable redline::ui::Enable
#define glDisable redline::ui::Disable
#define glDepthMask redline::ui::DepthMask
#define glColor4f redline::ui::Color
#define glTexCoord2d redline::ui::Texcoord
#define glBegin redline::ui::Begin
#define glEnd redline::ui::End
#define glVertex2f redline::ui::Vertex2
#define glVertex3f redline::ui::Vertex3
#define glTexParameteri redline::ui::TexParameter
#define glGetTexLevelParameteriv redline::ui::TexLevel
#define glBlendFunc redline::ui::BlendFunc
#define glBlendColor redline::ui::BlendColor

#define glClear redline::ui::Clear
#define glColor3f redline::ui::Color3
#define glColor3fv redline::ui::Color3v
