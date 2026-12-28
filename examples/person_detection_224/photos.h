#ifndef PERSON_DETECTION_224_PHOTOS_H_
#define PERSON_DETECTION_224_PHOTOS_H_

#include <cstdint>

// The first kPersonPhotoCount photos show at least one person.
constexpr const char* kPhotoNames[] = {
    "scaffold",
    "builder",
    "cyclist",
    "skier",
    "fisherman",
    "hikers",
    "fruit seller",
    "cook",
    "bass player",
    "reader",
    "lighthouse",
    "seats",
    "cat",
    "dog",
    "sheep",
    "pots",
    "car",
    "bicycle",
    "pomegranate",
    "barn",
};
constexpr int kPhotoCount = sizeof(kPhotoNames) / sizeof(kPhotoNames[0]);
constexpr int kPersonPhotoCount = 10;

// 224x224 luma, then 112x112 blue and red color difference.
constexpr int kSize = 224;
constexpr int kPhotoBytes = kSize * kSize * 3 / 2;

extern "C" const uint8_t g_photos[];

inline uint8_t clamp(int value) {
  return value < 0 ? 0 : value > 255 ? 255 : value;
}

// Photos are stored as YCbCr with half-resolution color to fit in flash.
inline void WriteInput(const uint8_t* photo, uint8_t* rgb) {
  const uint8_t* luma = photo;
  const uint8_t* blue = luma + kSize * kSize;
  const uint8_t* red = blue + kSize * kSize / 4;
  for (int row = 0; row < kSize; ++row) {
    for (int col = 0; col < kSize; ++col) {
      const int color = row / 2 * (kSize / 2) + col / 2;
      const int y = *luma++;
      const int cb = blue[color] - 128;
      const int cr = red[color] - 128;
      *rgb++ = clamp(y + ((359 * cr) >> 8));
      *rgb++ = clamp(y - ((88 * cb + 183 * cr) >> 8));
      *rgb++ = clamp(y + ((454 * cb) >> 8));
    }
  }
}

#endif  // PERSON_DETECTION_224_PHOTOS_H_
