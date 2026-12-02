#ifndef __TEXTURESIMPORT
#define __TEXTURESIMPORT

#ifndef REDLINE_PORTABLE
#include <OpenGL/gl.h>
#endif

typedef struct{
	char url[256];
	tFileRef offlineImage;
} tImageURL;

void *TexturesLoadImportBuffer(tFileRef tex,int *xSize,int *ySize);

#endif