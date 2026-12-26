// How the port draws the game: the settings of GAME OPTION's GRAPHICS page (docs/dev/APP.md "Graphics settings"). None of them
// is the original's. To begin with everything is drawn as the game draws it, at the window's own resolution.
#pragma once

#include <array>
#include <span>
#include <string>

namespace txrd2r {

struct Graphics {
    enum Row { kQuality, kScreen, kAspect, kFrameRate, kResolution, kSmoothing, kFilter, kDistance, kReflections, kShadows, kSmoke, kRows };
    enum Quality { kLow, kStandard, kHigh, kUltra, kCustom }; // the last can't be chosen: it stands for any other mixture

    bool full_screen = false;
    bool wide = false;     // the whole window, else a 4:3 picture in it
    int frame_rate = 60;   // 60: a picture for each tick, as the game; 120: as many as the screen shows, with some between the ticks
    int resolution = 100;  // of the 3D pictures, percent of the window's, both ways
    int samples = 4;       // of each pixel, for smooth edges; as many as the graphics card has
    int filter = 0;        // of pictures on surfaces: 0 as the game, 1 with smaller copies, more: that many samples along a slope
    int distance = 100;    // how far a course is drawn and its fog reaches, percent of the game's
    int reflection = 128;  // the size of what a car reflects, pixels; the game's is 128
    int shadow = 1;        // of cars on the road: 0 the game's own models, 1 of the car's shape, 2 finer
    int smoke = 100;       // of sliding tyres, percent of the game's

    bool operator==(const Graphics&) const = default;

    static std::span<const int> choices(Row row);  // what a row can be set to; for QUALITY without kCustom
    int value(Row row) const;
    void set(Row row, int value);                  // what the row doesn't offer changes nothing
    // The next choice in that direction, round at the ends. `most_samples`: of the graphics card.
    void step(Row row, int by, int most_samples = 8);
    static const char* name(Row row);
    static const char* help(Row row);
    static std::string text(Row row, int value);

    // As lines of the port's settings file, and back: true if the line was one of these. QUALITY is read too, but not written.
    std::string to_text() const;
    bool read(const std::string& name, const std::string& value);
};

} // namespace txrd2r
