// The one place the code of miniaudio, a header-only library from Conan, is
// compiled (mixer.cpp uses it).
// miniaudio enables its Vorbis backend when stb_vorbis declarations are
// visible first. Compile that decoder once too, from the Conan stb package.
#define STB_VORBIS_HEADER_ONLY
#include <stb_vorbis.c>
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio_api.h"
#undef STB_VORBIS_HEADER_ONLY
#include <stb_vorbis.c>
