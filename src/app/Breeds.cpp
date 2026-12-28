#include "app/Breeds.h"

namespace dog {
const Breed& GetBreed(int i) {
    static const Breed all[kBreeds] = {
        {L"Golden Retriever", L"golden.dog", L"Friendly, affectionate, and devoted to fetch",
         {.playful = 1.2f, .cuddly = 1.4f, .vocal = .8f, .energetic = 1, .curious = 1, .independent = .7f, .fetches = .95f, .spins = .1f, .dances = 0, .hops = .3f, .tilts = .8f, .shakes = 1, .daydreams = .1f, .bringsToys = 1.8f, .walk = .55f, .trot = 1.45f, .run = 3.2f},
         {.legScale = 1, .cadence = 1, .bounce = 1, .wagWidth = 1.15f, .hipSway = 1}, {{L"Classic gold", {1, 1, 1, 0}}, {L"Pale cream", {1.32f, 1.52f, 1.95f, 1}}, {L"Deep red", {.80f, .58f, .42f, 1}}}, 1},
        {L"Bichon Frise", L"bichon.dog", L"Bright, bouncy, and always watching you",
         {.playful = 1.4f, .cuddly = 1.5f, .vocal = 1, .energetic = 1.4f, .curious = .9f, .independent = .5f, .fetches = .75f, .spins = 1.6f, .dances = 1.5f, .hops = 1.4f, .tilts = 1.3f, .shakes = 2, .daydreams = .2f, .bringsToys = 1, .walk = .38f, .trot = .95f, .run = 2.1f},
         {.legScale = .50f, .cadence = 1.12f, .bounce = 1.5f, .tailCarriage = 1.5f, .tailCurl = .5f, .wagWidth = .9f, .hipSway = .7f}, {{L"Snow white", {1, 1, 1, 0}}, {L"Warm ivory", {1.02f, .90f, .72f, 2}}, {L"Apricot", {1.0f, .70f, .44f, 2}}}, 1.45f},
        {L"Pembroke Welsh Corgi", L"corgi.dog", L"Cheeky, curious, and sure it is in charge",
         {.playful = 1.3f, .cuddly = .9f, .vocal = 1.9f, .energetic = 1.2f, .curious = 1.6f, .independent = 1.6f, .fetches = .65f, .spins = .5f, .dances = .1f, .hops = 1.7f, .tilts = 2.2f, .shakes = .8f, .daydreams = 2, .bringsToys = .7f, .walk = .42f, .trot = 1.10f, .run = 2.5f},
         {.legScale = .42f, .cadence = 1.05f, .bounce = 1.2f, .wagWidth = 1.2f, .hipSway = 2.1f}, {{L"Red and white", {1, 1, 1, 0}}, {L"Fawn", {1.35f, 1.45f, 1.55f, 1}}, {L"Dark sable", {.52f, .42f, .36f, 1}}}, 1.2f}};
    return all[std::clamp(i, 0, kBreeds - 1)];
}
const Breed& BreedOf(const std::wstring& path) { for (int i = 0; i < kBreeds; ++i) if (path.find(GetBreed(i).file) != std::wstring::npos) return GetBreed(i); return GetBreed(0); }
}
