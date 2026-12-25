#include "game/extras.hpp"

#include <fstream>
#include <iterator>
#include <sstream>

namespace txrd2r {

Extras Extras::from_text(const std::string& text)
{
    Extras out;
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);) {
        std::istringstream words(line);
        std::string name, equals, value;
        words >> name >> equals >> value;
        if (equals != "=") continue;
        if (name == "units") out.metric = value == "metric";
        else if (name == "fps_counter") out.fps = value == "on";
        else if (name == "friend") out.friend_address = value;
        else if (!out.touch.read(name, value)) out.graphics.read(name, value);
    }
    return out;
}

std::string Extras::to_text() const
{
    return std::string("# txrd2r's own settings\nunits = ") + (metric ? "metric" : "imperial") + "\nfps_counter = " + (fps ? "on" : "off") + "\n" + graphics.to_text() + touch.to_text() + (friend_address.empty() ? "" : "friend = " + friend_address + "\n");
}

Extras Extras::load(const std::string& path)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) return {};
    return from_text({std::istreambuf_iterator<char>(f), {}});
}

bool Extras::save(const std::string& path) const
{
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    f << to_text();
    f.flush();
    return static_cast<bool>(f);
}

} // namespace txrd2r
