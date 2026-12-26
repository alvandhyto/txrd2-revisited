// The hidden save editor's window over the Conquest hub (docs/dev/APP.md "Save editor"). An addition of the port.
#pragma once

#include "game/save_edit.hpp"

#include <optional>
#include <string>

namespace txrd2r {

class Renderer2D;
class TextRenderer;
struct KeyBindings;

class SaveEditor {
public:
    void open(const SaveState& save);
    void close() { edit_.reset(); }
    enum class Result { Open, Save, Discard };
    Result handle(MenuCode code); // once a tick, while it is open
    void apply(SaveState& save) const;
    void draw(Renderer2D& r, TextRenderer* text) const;
    std::string help(const KeyBindings* keys) const; // `keys`: named instead of the pad's buttons

private:
    std::optional<SaveEdit> edit_;
    int row_ = 0;
};

} // namespace txrd2r
