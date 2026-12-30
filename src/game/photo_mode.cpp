#include "game/photo_mode.hpp"

#include "audio/menu_sound.hpp"
#include "base/log.hpp"
#include "game/modes.hpp"
#include "menu/tap_targets.hpp"
#include "menu/text_draw.hpp"
#include "platform/phone.hpp"
#include "render/gpu_photo.hpp"
#include "render/renderer2d.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <system_error>
#include <utility>

namespace txrd2r {

namespace {

constexpr u8 kShutterSound = 5, kBackSound = 6; // system sounds
// The panel, in the 640x448 space
constexpr float kPanelTop = 56, kRowHeight = 22, kPanelWidth = 206, kPanelX = 14, kTitleHeight = 24;
constexpr Rgba kPanelColour{20, 18, 19, 170}, kChosenColour{214, 170, 60, 255};
constexpr u32 kBlack = 0, kWhite = 1; // the text's palettes
// A tick of a stick or key that is all the way
constexpr float kTurnSpeed = 0.028f, kMoveSpeed = 0.012f, kZoomSpeed = 0.022f;
constexpr float kDragTurn = 2.6f;    // radians for a drag as long as the window is high
constexpr int kMessageTicks = 240;
constexpr int kTiltPatience = 20, kTiltEvery = 3; // ticks: until a held button turns on, and from one degree to the next
constexpr int kFirstShown = 8;       // views, before a preview takes the place of the last one
constexpr std::array<u32, 3> kLongSides{kPhone ? 2880u : 3840u, 2560u, 1920u}; // of the photos, the next when there's no room
constexpr int kMostViews = 256;

float push(u8 stick) // -1 to 1, nothing near the middle
{
    constexpr float kDead = 0.2f;
    const float v = std::clamp((static_cast<float>(stick) - 127.5f) / 127.5f, -1.0f, 1.0f), far = std::fabs(v);
    return far < kDead ? 0 : std::copysign((far - kDead) / (1 - kDead), v);
}
float between(u16 buttons, u16 less, u16 more) { return ((buttons & more) ? 1.0f : 0.0f) - ((buttons & less) ? 1.0f : 0.0f); }

Vec3 middle_of(const PhotoScene::Car& car)
{
    Vec3 middle = car.at;
    for (std::size_t i = 0; i < 3; ++i) middle[i] += car.axes[1][i] * car.size[1] * 0.45f;
    return middle;
}

// One that isn't there yet.
std::filesystem::path new_file(const std::filesystem::path& folder)
{
    const std::time_t now = std::time(nullptr);
    char name[64];
    std::strftime(name, sizeof name, "TXR Drift 2 %Y-%m-%d %H.%M.%S", std::localtime(&now));
    std::filesystem::path path = folder / (std::string(name) + ".png");
    std::error_code ec;
    for (int n = 2; std::filesystem::exists(path, ec); ++n) path = folder / (std::string(name) + " (" + std::to_string(n) + ").png");
    return path;
}

bool write_png(const std::filesystem::path& path, u32 width, u32 height, std::vector<u8>& rgba)
{
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    const int w = static_cast<int>(width), h = static_cast<int>(height);
    SDL_Surface* const all = SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_RGBA32, rgba.data(), w * 4);
    SDL_Surface* const plain = all ? SDL_ConvertSurface(all, SDL_PIXELFORMAT_RGB24) : nullptr;
    const bool good = plain && SDL_SavePNG(plain, path.string().c_str());
    if (!good) TXRD2R_LOG_ERROR("photo: %s: %s", path.string().c_str(), SDL_GetError());
    SDL_DestroySurface(plain);
    SDL_DestroySurface(all);
    return good;
}

} // namespace

std::unique_ptr<PhotoMode> PhotoMode::open(const GameContext& ctx, PhotoScene scene)
{
    auto preview = GpuPhoto::create(ctx.renderer.gpu_device());
    if (!preview) return nullptr;
    std::unique_ptr<PhotoMode> mode(new PhotoMode);
    mode->preview_ = std::move(preview);
    mode->scene_ = std::move(scene);
    mode->settings_.cars = mode->scene_.cars;
    mode->folder_ = ctx.photos_folder;
    mode->size_ = ctx.photo_size;
    mode->hands_ = tap_targets() ? Hands::Touch : ctx.pad.keyboard ? Hands::Keys : Hands::Pad;
    const PhotoScene::Car car = mode->scene_.car(0, 0);
    const Vec3 middle = middle_of(car);
    // From the side that has the road, else there are often leaves before the camera
    for (const float side : {0.6f, -0.6f, 0.3f, -0.3f, 0.6f}) {
        mode->camera_.start(middle, car.axes[0], side);
        if (mode->scene_.ground(mode->camera_.eye())) break;
    }
    return mode;
}

PhotoMode::~PhotoMode()
{
    if (writer_.joinable()) writer_.join();
}

TouchUse PhotoMode::touch_use() const { return panel_ ? TouchUse::Photo : TouchUse::PhotoAlone; }

int PhotoMode::views_wanted(const PhotoSettings& s, float focus)
{
    // How large a far light is on the picture, as a share of its height
    const float round = s.lens_radius() / std::max(focus, 0.1f) * 2 * s.focal_mm() / 24;
    return std::min(24 + static_cast<int>(std::lround(1500 * round + 90 * s.open_ticks())), kMostViews);
}

void PhotoMode::say(std::string what)
{
    message_ = std::move(what);
    message_left_ = kMessageTicks;
}

void PhotoMode::aim()
{
    camera_.aim_at(middle_of(scene_.car(settings_.car, 0)));
}

void PhotoMode::handle_settings(const PadState& pad)
{
    PadState menu = pad; // without what moves the camera
    menu.held = static_cast<u16>(pad.held & (kPadUp | kPadDown | kPadLeft | kPadRight) & ~pad.letter_dpad);
    menu.pressed = 0;
    menu.lx = menu.ly = 128;
    const MenuCode code = menu_.next(menu);
    if (!panel_) return;
    const int rows = settings_.rows();
    if (code == MenuCode::Up || code == MenuCode::Down) {
        row_ = (row_ + (code == MenuCode::Down ? 1 : rows - 1)) % rows;
        play_menu_sound(kMenuSoundCursor);
    }
    if (code != MenuCode::Left && code != MenuCode::Right) return;
    const auto row = static_cast<PhotoSettings::Row>(row_);
    const bool stepped = settings_.step(row, code == MenuCode::Right ? 1 : -1);
    play_menu_sound(stepped ? kMenuSoundCursor : kMenuSoundRefused);
    if (!stepped) return;
    if (row == PhotoSettings::kCar) aim();
    changed_ |= row != PhotoSettings::kExposure && row != PhotoSettings::kFilter && row != PhotoSettings::kVignette;
}

bool PhotoMode::handle_camera(const PadState& pad)
{
    const float across = push(pad.rx) + between(pad.letter_dpad, kPadLeft, kPadRight), up = -push(pad.ry) + between(pad.letter_dpad, kPadDown, kPadUp);
    const float right = push(pad.lx) + between(pad.letter_move, kPadLeft, kPadRight), high = -push(pad.ly) + between(pad.letter_move, kPadDown, kPadUp);
    const float closer = between(pad.held, kPadL2, kPadR2);
    const ViewDrag& d = pad.view;
    // A stick moves the camera, a drag what it sees.
    const float turn = across * kTurnSpeed - d.turn_x * kDragTurn, rise = up * kTurnSpeed + d.turn_y * kDragTurn;
    const float go_right = right * kMoveSpeed - d.move_x, go_up = high * kMoveSpeed + d.move_y, nearer = closer * kZoomSpeed + d.closer;
    bool moved = turn != 0 || rise != 0 || go_right != 0 || go_up != 0 || nearer != 0;
    camera_.turn(turn, rise);
    camera_.move(go_right, go_up);
    camera_.closer(nearer);

    const int way = (pad.down(kPadR1) ? 1 : 0) - (pad.down(kPadL1) ? 1 : 0);
    tilting_ = way ? tilting_ + 1 : 0;
    if (way && (tilting_ == 1 || (tilting_ > kTiltPatience && tilting_ % kTiltEvery == 0))) moved |= settings_.step(PhotoSettings::kTilt, way);
    return moved || way != 0;
}

bool PhotoMode::frame(const GameContext& ctx)
{
    const PadState& pad = ctx.pad;
    message_left_ = std::max(message_left_ - 1, 0);
    if (const Writing now = writing_.load(); now == Writing::Done || now == Writing::Failed) {
        writer_.join();
        writing_ = Writing::No;
        TXRD2R_LOG_INFO("photo: %s %s", now == Writing::Done ? "saved" : "couldn't save", file_.string().c_str());
        if (now == Writing::Failed) {
            say("THE PHOTO COULDN'T BE SAVED");
        } else {
            say("SAVED IN " + (file_.parent_path().parent_path().filename() / file_.parent_path().filename()).generic_string());
#if defined(SDL_PLATFORM_IOS)
            phone_add_photo(file_);
            to_library_ = true;
#endif
        }
    }
#if defined(SDL_PLATFORM_IOS)
    if (to_library_ && phone_photo_answer() != PhonePhoto::Waiting) {
        to_library_ = false;
        say(phone_photo_answer() == PhonePhoto::Added ? "SAVED IN YOUR PHOTOS" : "SAVED IN THE FILES APP: TXR DRIFT 2, PHOTOS");
    }
#endif
    const bool dragged = pad.view.turn_x != 0 || pad.view.turn_y != 0 || pad.view.move_x != 0 || pad.view.move_y != 0;
    const bool sticks = push(pad.lx) != 0 || push(pad.ly) != 0 || push(pad.rx) != 0 || push(pad.ry) != 0;
    if (pad.gamepad != 0 || sticks) hands_ = Hands::Pad;
    else if (pad.key_pressed != 0) hands_ = Hands::Keys;
    else if (tap_targets() && (dragged || pad.held != 0)) hands_ = Hands::Touch;

    if (photo_) { // it stays as it is until the photo is taken
        moving_ = false;
        if (pad.just_pressed(kPadTriangle)) {
            photo_.reset();
            changed_ = true;
            play_system_sound(kBackSound);
        }
        return true;
    }
    if (pad.just_pressed(kPadCross | kPadCircle)) { // before START, which Enter is too
        if (writing_ == Writing::No) asked_ = true;
        play_system_sound(kShutterSound);
    } else if (pad.just_pressed(kPadTriangle | kPadStart)) {
        play_system_sound(kBackSound);
        return false;
    } else if (pad.just_pressed(kPadSquare)) {
        panel_ = !panel_;
        play_menu_sound(kMenuSoundCursor);
    }
    handle_settings(pad);
    moving_ = handle_camera(pad);
    changed_ |= moving_;
    if (TapTargets* const taps = tap_targets(); taps && panel_) {
        std::vector<TapPlace> places;
        for (int i = 0; i < settings_.rows(); ++i) {
            const float y = kPanelTop + kTitleHeight + kRowHeight * static_cast<float>(i);
            places.push_back({kPanelX, y, kPanelX + kPanelWidth, y + kRowHeight});
        }
        taps->offer(this, row_, std::move(places), false, false, kPadRight);
    }
    return true;
}

CourseCamera PhotoMode::camera() const { return camera_.camera(settings_, screen_aspect_, scene_.ground(camera_.eye()).value_or(scene_.car(0, 0).at[1])); }

float PhotoMode::focus() const
{
    if (const float set = settings_.focus_distance(); set > 0) return set;
    const PhotoScene::Car car = scene_.car(settings_.car, 0);
    return focus_on(camera(), car.at, car.axes, car.size);
}

void PhotoMode::add_view(GpuPhoto& to, u32 width, u32 height)
{
    const PhotoView v = photo_view(to.views());
    const float ago = v.ago * settings_.open_ticks(), radius = settings_.lens_radius();
    CourseCamera c = camera();
    if (settings_.panning && ago > 0) {
        const Vec3 then = scene_.car(settings_.car, ago).at, now = scene_.car(settings_.car, 0).at;
        for (std::size_t i = 0; i < 3; ++i) c.eye[i] += then[i] - now[i];
    }
    c = through_lens(c, v.lens_x * radius, v.lens_y * radius, focus(), {2 * v.pixel_x / static_cast<float>(width), 2 * v.pixel_y / static_cast<float>(height)});
    to.add(scene_.draw(c, ago, to.views() == 0 || settings_.open_ticks() > 0, width, height));
}

void PhotoMode::take(Renderer2D& r)
{
    if (std::exchange(asked_, false)) {
        photo_ = GpuPhoto::create(r.gpu_device());
        const float aspect = settings_.aspect(screen_aspect_);
        bool room = false;
        for (const u32 side : kLongSides) {
            const float longer = size_ > 0 ? static_cast<float>(size_) : static_cast<float>(side);
            photo_width_ = static_cast<u32>(std::lround(aspect >= 1 ? longer : longer * aspect));
            photo_height_ = static_cast<u32>(std::lround(aspect >= 1 ? longer / aspect : longer));
            if (!photo_ || !photo_->begin(photo_width_, photo_height_)) continue;
            add_view(*photo_, photo_width_, photo_height_); // needs more room yet
            if ((room = photo_->views() == 1)) break;
        }
        if (!room) {
            photo_.reset();
            say("THE GRAPHICS CARD HAS NO ROOM FOR A PHOTO");
            changed_ = true;
        }
    }
    if (!photo_) return;
    constexpr int kEachTime = kPhone ? 2 : 4;
    const int wanted = views_wanted(settings_, focus());
    for (int i = 0; i < kEachTime && photo_->views() < wanted; ++i) {
        const int before = photo_->views();
        add_view(*photo_, photo_width_, photo_height_);
        if (photo_->views() == before) { // the device is in trouble
            photo_.reset();
            say("THE PHOTO COULDN'T BE TAKEN");
            changed_ = true;
            return;
        }
    }
    if (photo_->views() >= wanted) develop();
}

void PhotoMode::develop()
{
    std::vector<u8> pixels;
    if (photo_->finish({settings_.colours(), settings_.gain(), settings_.contrast(), 0.25f * static_cast<float>(settings_.vignette)})) pixels = photo_->pixels();
    photo_.reset();
    if (pixels.empty()) return say("THE PHOTO COULDN'T BE TAKEN");
    file_ = new_file(folder_);
    writing_ = Writing::Busy;
    writer_ = std::thread([this, path = file_, w = photo_width_, h = photo_height_, rgba = std::move(pixels)]() mutable {
        writing_ = write_png(path, w, h, rgba) ? Writing::Done : Writing::Failed;
    });
}

void PhotoMode::draw(Renderer2D& r, TextRenderer& text)
{
    r.put(Renderer2D::Place::Middle);
    const float all = kScreenWidth * r.times_wide();
    screen_aspect_ = 4.0f / 3 * r.times_wide();
    take(r);

    // The largest place of the photo's shape
    const float aspect = settings_.aspect(screen_aspect_);
    float across = kScreenWidth * aspect / (4.0f / 3), down = kScreenHeight;
    if (across > all) {
        down *= all / across;
        across = all;
    }
    const auto [w, h] = r.picture_size(across, down);
    if (!photo_ && w > 0 && h > 0) { // the race is drawn one size at a time
        if (w != width_ || h != height_) {
            width_ = w;
            height_ = h;
            changed_ = true;
        }
        if (std::exchange(changed_, false)) preview_->begin(w, h);
        const int wanted = views_wanted(settings_, focus()), have = preview_->views();
        const int more = moving_ ? (have == 0 ? 1 : 0) : std::min(have < kFirstShown ? 4 : 2, wanted - have);
        for (int i = 0; i < more; ++i) add_view(*preview_, w, h);
    }
    const bool ready = moving_ || !preview_->last() || preview_->views() >= kFirstShown;
    const PhotoLook look{settings_.colours(), settings_.gain(), settings_.contrast(), 0.25f * static_cast<float>(settings_.vignette)};
    if (SDL_GPUTexture* t = ready ? preview_->finish(look) : preview_->last())
        if (const Texture* tex = r.wrap_gpu_texture("photo", t, width_, height_))
            r.draw_scaled(*tex, (kScreenWidth - across) / 2, (kScreenHeight - down) / 2, across, down);
    if (panel_ && !photo_) draw_panel(r, text);
    if (photo_) {
        const float share = static_cast<float>(photo_->views()) / static_cast<float>(views_wanted(settings_, focus()));
        r.fill(220, 404, 200, 6, kPanelColour);
        r.fill(220, 404, 200 * std::min(share, 1.0f), 6, kChosenColour);
        draw_line(text, "TAKING THE PHOTO", 380);
    } else if (writing_ == Writing::Busy) {
        draw_line(text, "SAVING", 380);
    } else if (message_left_ > 0) {
        draw_line(text, message_, 380);
    }
}

void PhotoMode::draw_line(TextRenderer& text, const std::string& line, float y)
{
    TextBox box;
    box.x0 = 20, box.x1 = 620, box.y0 = static_cast<i32>(y), box.y1 = box.y0 + 20;
    box.align = 0x12; // in the middle
    box.squeeze = true;
    for (const auto& [off, palette] : {std::pair{1, kBlack}, {0, kWhite}}) { // over any picture
        TextBox b = box;
        b.x0 += off, b.x1 += off, b.y0 += off, b.y1 += off;
        b.palette = palette;
        text.draw(b, ascii_to_glyphs(line));
    }
}

void PhotoMode::draw_panel(Renderer2D& r, TextRenderer& text)
{
    // By the window's left side; a touch screen has its buttons there.
    const float x = tap_targets() ? kPanelX : kPanelX - r.margin();
    const int rows = settings_.rows();
    r.fill(x, kPanelTop, kPanelWidth, kTitleHeight + kRowHeight * static_cast<float>(rows) + 4, kPanelColour);
    const auto put = [&](const std::string& s, float y, u32 align, u32 palette) {
        TextBox box;
        box.x0 = static_cast<i32>(std::lround(x)) + 8, box.x1 = box.x0 + static_cast<i32>(kPanelWidth) - 16;
        box.y0 = static_cast<i32>(y), box.y1 = box.y0 + static_cast<i32>(kRowHeight);
        box.align = align;
        box.palette = palette;
        text.draw(box, ascii_to_glyphs(s));
    };
    put("PHOTO MODE", kPanelTop + 2, 0x11, 3);
    for (int i = 0; i < rows; ++i) {
        const auto row = static_cast<PhotoSettings::Row>(i);
        const float y = kPanelTop + kTitleHeight + kRowHeight * static_cast<float>(i);
        const bool chosen = i == row_;
        if (chosen) r.fill(x + 3, y, kPanelWidth - 6, kRowHeight - 1, kChosenColour);
        put(PhotoSettings::name(row), y + 3, 0x11, chosen ? kBlack : kWhite);
        put(settings_.text(row), y + 3, 0x14, chosen ? kBlack : kWhite);
    }
    // What the middle of the picture is
    for (const float side : {-1.0f, 1.0f})
        for (const float edge : {-1.0f, 1.0f}) {
            r.fill(320 + side * 16 - (side > 0 ? 6 : 0), 224 + edge * 12, 6, 1, {255, 255, 255, 170});
            r.fill(320 + side * 16, 224 + edge * 12 - (edge > 0 ? 6 : 0), 1, 6, {255, 255, 255, 170});
        }
    if (message_left_ > 0 || writing_ == Writing::Busy) return;
    constexpr std::array<std::array<const char*, 2>, 3> kHelp{{
        {"ENTER: TAKE PHOTO   F: HIDE PANEL   ESC: BACK   ARROWS: SETTINGS", "W A S D OR MOUSE: TURN   I J K L: MOVE   1 3: DISTANCE   Q E: TILT"},
        {"CROSS: TAKE PHOTO   SQUARE: HIDE PANEL   TRIANGLE: BACK", "RIGHT STICK: TURN   LEFT STICK: MOVE   L2 R2: DISTANCE   L1 R1: TILT"},
        {"DRAG TO TURN AROUND THE CAR", "TWO FINGERS TO MOVE AND TO COME CLOSER"},
    }};
    const auto& help = kHelp[static_cast<std::size_t>(hands_)];
    draw_line(text, help[0], 400);
    draw_line(text, help[1], 418);
}

} // namespace txrd2r
