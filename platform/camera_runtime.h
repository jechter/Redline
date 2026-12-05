#pragma once
#include "entities.h"
void PortableCameraStartReplay();void PortableCameraClearInput();void PortableCameraReset();void PortableCameraTick();
const tGameEntity* PortableCamera();
int PortableCameraInterfaceKey(int key);
float PortableCameraRandom(float min,float max);
