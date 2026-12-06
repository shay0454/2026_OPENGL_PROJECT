#pragma once
#include"OpenGLInit.h"
#include"Texture.h"


class TextureLoader {
public:
	int width, height, nrChannels;

	Texture loadImg(std::string fileName);
};
