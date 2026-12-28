#pragma once
#include "brain/Brain.h"

namespace dog {
struct Coat { const wchar_t* name; float tint[4]; };
struct Breed { const wchar_t* name; const wchar_t* file; const wchar_t* about; Traits traits; MotionStyle motion; Coat coats[3]; float pitch; };
constexpr int kBreeds = 3;
const Breed& GetBreed(int i);
const Breed& BreedOf(const std::wstring& path);   // by asset file name
}
